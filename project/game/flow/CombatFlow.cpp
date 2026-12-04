#include "game/flow/CombatFlow.h"
#include "game/session/GameplaySystems.h"
#include "game/weapon/CombatTypes.h"
#include "RuntimeProfiler.h"
#include "StartupTrace.h"
#include "GameStartMode.h"
#include "game/ui/TankCombatNeonGeometry.h"
#include "game/effects/TankSpecialNeonGeometry.h"
#include "CollisionConfig.h"
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

#include "game/session/GameplayHelpers.h"

namespace gameplay {

using namespace detail;

void CombatFlow::UpdateGameplayEventEffects(float, bool)
{
    if (!world_.resources.player_ || !world_.resources.enemy_) {
        return;
    }

    // HPは各攻撃/衝突で適用済み。前回からの純減分を演出と累積表示へ使い、ここではHPを減らさない。
    const int playerHp = world_.resources.player_->GetHp();
    if (world_.combat.previousPlayerHp_ >= 0 && playerHp < world_.combat.previousPlayerHp_) {
        const int damage = world_.combat.previousPlayerHp_ - playerHp;
        world_.combat.damageTaken_ += damage;
        const myEngine::Vector3 hitDelta = world_.resources.player_->GetWorldPosition() - world_.resources.enemy_->GetWorldPosition();
        myEngine::Vector2 hitDirection{hitDelta.x, hitDelta.y};
        const float length = std::sqrt(hitDirection.x * hitDirection.x + hitDirection.y * hitDirection.y);
        if (length > 0.0001f) {
            hitDirection.x /= length;
            hitDirection.y /= length;
        }
        world_.combat.screenEffectDirector_.TriggerPlayerDamage(hitDirection);
        world_.resources.input_->Vibrate(0.55f, 0.75f, 0.18f);
        world_.presentation.cameraShakeDuration_ = world_.combat.screenEffectDirector_.GetConfig().cameraShakeDuration;
        world_.presentation.cameraShakeTimer_ = world_.presentation.cameraShakeDuration_;
        world_.presentation.cameraShakePower_ =
            (std::max)(world_.presentation.cameraShakePower_,
                       world_.combat.screenEffectDirector_.GetConfig().cameraShakeStrength * world_.presentation.runNeonLook_.hurtShake);
        // 無限の場（計画書 p9 の H3）では、文字の代わりに自機の上の赤い数字で出す。
        if (world_.presentation.runNeonLook_.hurtText) {
            SetEventCallout("ダメージ", 0.42f);
        }
    }
    world_.combat.previousPlayerHp_ = playerHp;

    const float hpRatio = world_.resources.player_->GetMaxHp() > 0
                              ? static_cast<float>(playerHp) / static_cast<float>(world_.resources.player_->GetMaxHp())
                              : 0.0f;
    world_.combat.screenEffectDirector_.SetLowHpRatio(hpRatio);

    const bool dashing = world_.resources.player_->IsDashing();
    if (dashing && !world_.combat.previousDashing_) {
        world_.combat.screenEffectDirector_.TriggerDash(
            world_.gameplayQueries->WorldToScreenUv(world_.resources.player_->GetWorldPosition()));
    }
    world_.combat.previousDashing_ = dashing;

    if (world_.resources.player_->ConsumeEvolutionConfirmed()) {
        world_.combat.screenEffectDirector_.TriggerUpgradeConfirmed(
            world_.gameplayQueries->WorldToScreenUv(world_.resources.player_->GetWorldPosition()));
        SetEventCallout("EVOLUTION COMPLETE", 0.75f);
    }
    if (world_.resources.player_->ConsumeEvolutionCancelled()) {
        SetEventCallout("EVOLUTION CANCELLED", 0.45f);
    }


    world_.combat.previousBossHp_ = world_.resources.enemy_->GetHp();
    // 育つ戦車の試作の宿敵は、倒しても結果画面へ移らず、出口を開いて区画を続ける。
    if (world_.gameplayQueries->IsRunRivalActive() && world_.resources.enemy_->IsDead() && !world_.combat.bossDefeatHandled_ && !world_.resources.player_->IsDead()) {
        world_.combat.bossDefeatHandled_ = true;
        world_.survivorRunController->OnRivalDefeated();
    }
    const auto outcome = SelectCombatDeathOutcome(
        {world_.resources.player_->IsDead(), world_.combat.playerDeathHandled_, world_.gameplayQueries->IsRunRivalActive(),
         world_.resources.enemy_->IsDead(), world_.combat.bossDefeatHandled_});
    if (outcome == CombatDeathOutcome::PlayerDeath) {
        BeginGameOver();
    } else if (outcome == CombatDeathOutcome::BossDefeat) {
        BeginBossDefeatSequence();
    }
}

void CombatFlow::BeginBossDefeatSequence()
{
    // 撃破演出の状態へ移り、次回Updateの戦闘分岐を止める。敵や弾の実体をここでは削除しない。
    world_.combat.bossDefeatHandled_ = true;
    // 最終ボスは、結果画面の前に段階的なフィナーレ（寄り、連続爆発、締めのタイトル）を再生する。
    const bool staged = world_.resources.neonDepthCameraScoped_;
    world_.combat.combatFlow_.BeginBossDefeat(world_.combat.screenEffectDirector_.GetConfig().dissolveSpeed,
                                              world_.combat.screenEffectDirector_.GetConfig().bossDefeatImpactDelay, staged ? 4.6f : 0.0f);
    if (world_.combat.flowBannerText_) {
        world_.combat.flowBannerText_->SetText("ボス撃破");
    }
    const myEngine::Vector2 center = world_.gameplayQueries->WorldToScreenUv(world_.resources.enemy_->GetWorldPosition());
    world_.combat.screenEffectDirector_.TriggerBossDefeat(center);
    world_.resources.input_->Vibrate(0.9f, 0.6f, 0.7f);
    world_.presentation.cameraShakeDuration_ = world_.combat.screenEffectDirector_.GetConfig().cameraShakeDuration * 4.5f;
    world_.presentation.cameraShakeTimer_ = world_.presentation.cameraShakeDuration_;
    world_.presentation.cameraShakePower_ = world_.combat.screenEffectDirector_.GetConfig().cameraShakeStrength * 2.75f;
    if (!staged) {
        SetEventCallout("ボス撃破", 1.35f);
    }
}

void CombatFlow::BeginGameOver()
{
    if (world_.resources.enemy_ && world_.resources.enemy_->IsNeonDepthEncounterEnabled()) {
        world_.resources.enemy_->AbortNeonDepthEncounter();
    }
    world_.depthEncounter->RestoreNeonDepthCamera();
    // 死亡済みの自機に対する進行・結果状態を設定する。戦闘の消去ではなく、以後の更新を止める入口。
    world_.combat.playerDeathHandled_ = true;
    world_.combat.combatFlow_.BeginGameOver(world_.combat.screenEffectDirector_.GetConfig().gameOverDuration);
    if (world_.combat.flowBannerText_) {
        world_.combat.flowBannerText_->SetText("撃破された");
    }
    world_.combat.screenEffectDirector_.TriggerGameOver();
    world_.combatEffects->TriggerDeathPostPulse(world_.resources.player_->GetWorldPosition(), 1.10f);
    world_.presentation.cameraShakeDuration_ = 0.42f;
    world_.presentation.cameraShakeTimer_ = world_.presentation.cameraShakeDuration_;
    world_.presentation.cameraShakePower_ = 0.75f;
    SetEventCallout("戦闘不能", 0.85f);
    UpdateResultText();
}

void CombatFlow::UpdateGameFlow(float baseDeltaTime)
{
    const auto events =
        world_.combat.combatFlow_.Update(baseDeltaTime, false);
    if (events.bossImpact) {
        world_.combatEffects->TriggerDeathPostPulse(world_.resources.enemy_->GetWorldPosition(), 1.55f);
    }
    if (events.bossResultReady && (!world_.resources.enemy_->IsNeonDepthEncounterEnabled() || !world_.resources.neonBossVisual_ ||
                                   world_.resources.neonBossVisual_->IsFinished())) {
        EnterResultState(true);
    }
    if (events.gameOverTextReady) {
        UpdateResultText();
    }
    if (events.waitForPresentation) {
        return;
    }

    if (world_.demo.titleDemo_) {
        return;
    }
    if (world_.combat.combatFlow_.GetState() != GameFlowState::StageClear &&
        world_.combat.combatFlow_.GetState() != GameFlowState::GameOver) {
        return;
    }
    // 1台だけの版は、結果の画面が入力を受ける（計画書 p11 の R4）。
    if (world_.survivorRunController->UsesResultScreen()) {
        return;
    }

    const bool up =
        world_.resources.input_->IsTrigger(world_.resources.input_->GetKey()[DIK_W], world_.resources.input_->GetPreKey()[DIK_W]) ||
        world_.resources.input_->IsTrigger(world_.resources.input_->GetKey()[DIK_UP], world_.resources.input_->GetPreKey()[DIK_UP]);
    const bool down =
        world_.resources.input_->IsTrigger(world_.resources.input_->GetKey()[DIK_S], world_.resources.input_->GetPreKey()[DIK_S]) ||
        world_.resources.input_->IsTrigger(world_.resources.input_->GetKey()[DIK_DOWN], world_.resources.input_->GetPreKey()[DIK_DOWN]);
    if (up || down) {
        world_.combat.resultSelection_ = 1 - world_.combat.resultSelection_;
        UpdateResultText();
    }

    const bool confirm =
        world_.resources.input_->IsTrigger(world_.resources.input_->GetKey()[DIK_RETURN],
                                           world_.resources.input_->GetPreKey()[DIK_RETURN]) ||
        world_.resources.input_->IsTrigger(world_.resources.input_->GetKey()[DIK_SPACE], world_.resources.input_->GetPreKey()[DIK_SPACE]) ||
        world_.resources.input_->IsTrigger(world_.resources.input_->GetMouseState().rgbButtons[0],
                                           world_.resources.input_->GetPreMouseState().rgbButtons[0]);
    if (confirm) {
        ConfirmResultSelection();
    }
}

void CombatFlow::EnterResultState(bool stageClear)
{
    world_.combat.combatFlow_.EnterResult(stageClear);
    if (world_.combat.flowBannerText_) {
        world_.combat.flowBannerText_->SetText(stageClear ? "区画クリア" : "撃破された");
    }
    world_.combat.resultSelection_ = 0;
    UpdateResultText();
}

void CombatFlow::ConfirmResultSelection()
{
    if (world_.combat.phase_ != Phase::kMain) {
        return;
    }
    if (world_.combat.resultSelection_ == 0) {
        world_.combat.nextSceneName_ = "TANK_SURVIVOR";
    } else {
        world_.combat.nextSceneName_ = "TITLE";
    }
    world_.combat.fade_->Start(Fade::Status::FadeOut, 0.65f);
    world_.combat.phase_ = Phase::kFadeOut;
}

void CombatFlow::UpdateResultText()
{
    // 育つ戦車の試作は、自分の結果画面（生き延びた時間・レベル・形態・部品）を出す。
    world_.survivorRunController->RefreshResult(world_.combat.resultSelection_);
}

void CombatFlow::SetEventCallout(const std::string& text, float duration)
{
    if (world_.combat.eventCalloutText_) {
        world_.combat.eventCalloutText_->SetText(text);
        auto style = world_.combat.eventCalloutText_->GetStyle();
        style.color =
            (text == "ダメージ" || text == "戦闘不能") ? myEngine::Vector4{1, 0.23f, 0.16f, 1} : myEngine::Vector4{0.68f, 1, 0.88f, 1};
        world_.combat.eventCalloutText_->SetStyle(style);
    }
    world_.combat.eventCalloutTimer_ = (std::max)(0.0f, duration);
}
} // namespace gameplay
