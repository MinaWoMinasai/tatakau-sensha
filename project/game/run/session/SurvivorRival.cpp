#include "game/run/session/SurvivorRival.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/run/session/SurvivorCinematic.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

// 宿敵を出す・攻撃の調整と警告の線・倒れたときに止める。

namespace gameplay {

using namespace survivorrun;

namespace {
constexpr float kRivalModelScale = 1.5f;
constexpr float kRivalDefeatPulse = 1.55f;
constexpr float kNoticeSeconds = 1.4f;
} // namespace

void SurvivorRival::Spawn()
{
    // 出口の候補のうち、自機から最も遠いところに出す。
    const myEngine::Vector3 player = world_.resources.player_->GetWorldPosition();
    float best = -1.0f;
    myEngine::Vector3 position = kRivalPlaces.front();
    for (const auto& candidate : kRivalPlaces) {
        const float distance = myEngine::Length(candidate - player);
        if (distance > best) {
            best = distance;
            position = candidate;
        }
    }
    spawned_ = true;
    spawnedAt_ = state_.elapsed;
    auto& rival = *world_.resources.enemy_;
    active_ = true;
    rival.ResetRunEncounter(position, (std::max)(1, config_.rival.hp));
    rival.EnableRival(true);
    auto progress = rival.GetEnemyProgressConfig();
    progress.levelingModeEnabled = false;
    rival.SetEnemyProgressConfig(progress);
    world_.combatFlow->WaitForBossDefeat();
    world_.screenEffects.TriggerBossEntry();
    // 試作では、立体の宿敵の頭を常に画面の上へ向け、少し大きく置く（照準へ頭を向けると横に寝て見えるため）。
    world_.bossPresentation->SetUpright(true, kRivalModelScale);
    // 登場の演出：ゲームを止め、カメラを宿敵へ寄せる（SurvivorCinematic）。
    cinematic_.StartRivalIntro();
}

void SurvivorRival::Defeat()
{
    if (!IsActive()) {
        return;
    }
    // 倒れた宿敵は、スローとカメラの寄りで撃破の演出を見せてから、欠片と宝箱を落として出口を開く（SurvivorRunController::FinishRivalDefeat）。
    // 遭遇戦はすぐに止める。倒れたまま有効にしておくと、立体の宿敵の資源が描画の途中で解放されて落ちるため。
    auto& rival = *world_.resources.enemy_;
    const myEngine::Vector3 position = rival.GetWorldPosition();
    rival.SetRunEncounterEnabled(false);
    active_ = false;
    defeated_ = true;
    defeatedAt_ = state_.elapsed;
    cinematic_.StartRivalDefeat(position);
    world_.combatEffects->TriggerDeathPostPulse(position, kRivalDefeatPulse);
    world_.cameraShake.Start(0.5f, 0.9f);
    world_.gameplayHud->ShowCallout("宿敵を撃破", kNoticeSeconds);
}

void SurvivorRival::UpdateAttacks(float dt)
{
    Enemy* boss = world_.resources.enemy_.get();
    if (!boss) {
        return;
    }
    const auto& rival = config_.rival;
    RivalBossCombat::Tuning tuning{};
    tuning.homingCount = rival.homingCount;
    tuning.homingSpeed = rival.homingSpeed;
    tuning.homingTurn = rival.homingTurn;
    tuning.homingSeconds = rival.homingSeconds;
    tuning.dashWarningSeconds = rival.dashWarning;
    boss->SetRivalTuning(tuning);
    if (dt <= 0.0f || !IsActive()) {
        return;
    }
    const auto status = boss->GetRivalCombatStatus();
    if (!status.enabled || status.phase != RivalBossCombat::Phase::Dash || status.dashDistance <= 0.05f) {
        return;
    }
    // 突進している間：カメラを弱くゆらし続ける（ユーザー設定のゆれの倍率は、カメラの側で掛かる）。
    if (rival.dashShake > 0.0f) {
        world_.cameraShake.Extend(rival.dashShake);
    }
    // ボスの後ろに火花を出す。
    const myEngine::Vector3 back = boss->GetWorldPosition() - status.dashDirection * boss->GetRadius();
    world_.resources.particles->EmitNeonImpactEffect(back, status.dashDirection * -1.0f, {2.4f, 0.5f, 0.2f, 1.0f}, 3);
}

void SurvivorRival::QueueDashWarning(myEngine::NeonGridRenderer& renderer) const
{
    const Enemy* boss = world_.resources.enemy_.get();
    if (!boss || config_.rival.dashWarning <= 0.0f || !IsActive()) {
        return;
    }
    const auto status = boss->GetRivalCombatStatus();
    if (!status.enabled || status.phase != RivalBossCombat::Phase::DashWarning || status.dashDistance <= 0.05f) {
        return;
    }
    // 突進の道筋：ボスの幅の両側の線と、止まる所の横の線。点滅し、突進が近いほど速く明るくする。
    const myEngine::Vector3 direction = status.dashDirection;
    const myEngine::Vector3 side = myEngine::Vector3{-direction.y, direction.x, 0.0f} * boss->GetRadius();
    myEngine::Vector3 origin = boss->GetWorldPosition();
    origin.z = -0.3f;
    const myEngine::Vector3 end = origin + direction * (status.dashDistance + boss->GetRadius());
    const float blink = 0.5f + 0.5f * std::sin(state_.elapsed * (12.0f + 18.0f * status.progress));
    const myEngine::Vector4 color{2.2f, 0.18f, 0.16f, 0.4f + 0.6f * blink};
    const float width = config_.rival.dashLine;
    renderer.QueueLine(origin + side, end + side, width, color);
    renderer.QueueLine(origin - side, end - side, width, color);
    renderer.QueueLine(end - side, end + side, width * 1.4f, color);
    renderer.QueueLine(origin, end, width * 0.6f, {color.x, color.y, color.z, color.w * 0.5f});
}

void SurvivorRival::Reset()
{
    spawned_ = defeated_ = false;
    spawnedAt_ = defeatedAt_ = -1.0f;
}

} // namespace gameplay
