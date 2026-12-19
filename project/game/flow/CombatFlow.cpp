#include "game/flow/CombatFlow.h"
#include "game/session/GameplaySystems.h"
#include "game/weapon/CombatTypes.h"
#include "RuntimeProfiler.h"
#include "StartupTrace.h"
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

void CombatFlow::UpdateGameplayEventEffects()
{
    if (!world_.resources.player_ || !world_.resources.enemy_) {
        return;
    }

    // HPは各攻撃/衝突で適用済み。前回からの純減分を演出と累積表示へ使い、ここではHPを減らさない。
    const int playerHp = world_.resources.player_->GetHp();
    if (previousPlayerHp_ >= 0 && playerHp < previousPlayerHp_) {
        const int damage = previousPlayerHp_ - playerHp;
        damageTaken_ += damage;
        const myEngine::Vector3 hitDelta = world_.resources.player_->GetWorldPosition() - world_.resources.enemy_->GetWorldPosition();
        myEngine::Vector2 hitDirection{hitDelta.x, hitDelta.y};
        const float length = std::sqrt(hitDirection.x * hitDirection.x + hitDirection.y * hitDirection.y);
        if (length > 0.0001f) {
            hitDirection.x /= length;
            hitDirection.y /= length;
        }
        world_.screenEffects.TriggerPlayerDamage(hitDirection);
        world_.resources.input_->Vibrate(0.55f, 0.75f, 0.18f);
        world_.cameraShake.StartAtLeast(world_.screenEffects.GetConfig().cameraShakeDuration,
                                        world_.screenEffects.GetConfig().cameraShakeStrength * world_.runLook->hurtShake);
        // 無限の場（計画書 p9 の H3）では、文字の代わりに自機の上の赤い数字で出す。
        if (world_.runLook->hurtText) {
            world_.gameplayHud->ShowCallout("ダメージ", 0.42f);
        }
    }
    previousPlayerHp_ = playerHp;

    const float hpRatio = world_.resources.player_->GetMaxHp() > 0
                              ? static_cast<float>(playerHp) / static_cast<float>(world_.resources.player_->GetMaxHp())
                              : 0.0f;
    world_.screenEffects.SetLowHpRatio(hpRatio);

    const bool dashing = world_.resources.player_->IsDashing();
    if (dashing && !previousDashing_) {
        world_.screenEffects.TriggerDash(world_.gameplayQueries->WorldToScreenUv(world_.resources.player_->GetWorldPosition()));
    }
    previousDashing_ = dashing;

    // 育つ戦車の試作の宿敵は、倒しても結果画面へ移らず、出口を開いて区画を続ける。
    if (world_.gameplayQueries->IsRunRivalActive() && world_.resources.enemy_->IsDead() && !bossDefeatHandled_ &&
        !world_.resources.player_->IsDead()) {
        bossDefeatHandled_ = true;
        world_.survivorRunController->OnRivalDefeated();
    }
    const auto outcome =
        SelectCombatDeathOutcome({world_.resources.player_->IsDead(), playerDeathHandled_, world_.gameplayQueries->IsRunRivalActive(),
                                  world_.resources.enemy_->IsDead(), bossDefeatHandled_});
    if (outcome == CombatDeathOutcome::PlayerDeath) {
        BeginGameOver();
    } else if (outcome == CombatDeathOutcome::BossDefeat) {
        BeginBossDefeatSequence();
    }
}

void CombatFlow::BeginBossDefeatSequence()
{
    // 撃破演出の状態へ移り、次回Updateの戦闘分岐を止める。敵や弾の実体をここでは削除しない。
    bossDefeatHandled_ = true;
    combatFlow_.BeginBossDefeat(world_.screenEffects.GetConfig().dissolveSpeed, world_.screenEffects.GetConfig().bossDefeatImpactDelay,
                                0.0f);
    world_.gameplayHud->SetFlowBanner("ボス撃破");
    const myEngine::Vector2 center = world_.gameplayQueries->WorldToScreenUv(world_.resources.enemy_->GetWorldPosition());
    world_.screenEffects.TriggerBossDefeat(center);
    world_.resources.input_->Vibrate(0.9f, 0.6f, 0.7f);
    world_.cameraShake.Start(world_.screenEffects.GetConfig().cameraShakeDuration * 4.5f,
                             world_.screenEffects.GetConfig().cameraShakeStrength * 2.75f);
    world_.gameplayHud->ShowCallout("ボス撃破", 1.35f);
}

void CombatFlow::BeginGameOver()
{
    // 死亡済みの自機に対する進行・結果状態を設定する。戦闘の消去ではなく、以後の更新を止める入口。
    playerDeathHandled_ = true;
    combatFlow_.BeginGameOver(world_.screenEffects.GetConfig().gameOverDuration);
    world_.gameplayHud->SetFlowBanner("撃破された");
    world_.screenEffects.TriggerGameOver();
    world_.combatEffects->TriggerDeathPostPulse(world_.resources.player_->GetWorldPosition(), 1.10f);
    world_.cameraShake.Start(0.42f, 0.75f);
    world_.gameplayHud->ShowCallout("戦闘不能", 0.85f);
    UpdateResultText();
}

void CombatFlow::UpdateGameFlow(float baseDeltaTime)
{
    const auto events = combatFlow_.Update(baseDeltaTime, false);
    if (events.bossImpact) {
        world_.combatEffects->TriggerDeathPostPulse(world_.resources.enemy_->GetWorldPosition(), 1.55f);
    }
    if (events.bossResultReady) {
        EnterResultState(true);
    }
    if (events.gameOverTextReady) {
        UpdateResultText();
    }
    if (events.waitForPresentation) {
        return;
    }

    if (world_.titleDemoController->IsTitleDemo()) {
        return;
    }
    if (combatFlow_.GetState() != GameFlowState::StageClear && combatFlow_.GetState() != GameFlowState::GameOver) {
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
        resultSelection_ = 1 - resultSelection_;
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
    combatFlow_.EnterResult(stageClear);
    world_.gameplayHud->SetFlowBanner(stageClear ? "区画クリア" : "撃破された");
    resultSelection_ = 0;
    UpdateResultText();
}

void CombatFlow::ConfirmResultSelection()
{
    if (phase_ != Phase::kMain) {
        return;
    }
    if (resultSelection_ == 0) {
        nextSceneName_ = "TANK_SURVIVOR";
    } else {
        nextSceneName_ = "TITLE";
    }
    fade_->Start(Fade::Status::FadeOut, 0.65f);
    phase_ = Phase::kFadeOut;
}

void CombatFlow::UpdateResultText()
{
    // 育つ戦車の試作は、自分の結果画面（生き延びた時間・レベル・形態・部品）を出す。
    world_.survivorRunController->RefreshResult(resultSelection_);
}

void CombatFlow::UpdateFade()
{
    switch (phase_) {
    case Phase::kFadeIn:
        fade_->Update();

        if (fade_->IsFinished()) {
            phase_ = Phase::kMain;
        }
        break;
    case Phase::kMain:
        break;
    case Phase::kFadeOut:
        fade_->Update();
        if (fade_->IsFinished()) {
            finished_ = true;
        }
        break;
    }
}

void CombatFlow::StartFadeIn()
{
    fade_ = std::make_unique<Fade>();
    fade_->Initialize();
    fade_->Start(Fade::Status::FadeIn, 1.0f);
}

void CombatFlow::DrawFade()
{
    fade_->Draw();
}

void CombatFlow::WatchPlayerHpFrom(int hp)
{
    previousPlayerHp_ = hp;
}

float CombatFlow::GetBossDefeatProgress() const
{
    const float duration = combatFlow_.GetBossDefeatDuration();
    return duration > 0.0f ? (std::clamp)(1.0f - combatFlow_.GetTimer() / duration, 0.0f, 1.0f) : 1.0f;
}

bool CombatFlow::IsResultShown() const
{
    const GameFlowState state = combatFlow_.GetState();
    return state == GameFlowState::StageClear || (state == GameFlowState::GameOver && combatFlow_.GetTimer() <= 0.0f);
}

} // namespace gameplay
