#include "game/run/autotest/SurvivorSectorShots.h"
#include "game/run/session/SurvivorCinematic.h"
#include "game/run/session/SurvivorHealPickups.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorHeroSelect.h"
#include "game/run/session/SurvivorLevelUp.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunHud.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTuning.h"
#include "game/session/GameplaySystems.h"
#include "game/ui/session/SurvivorHintBanner.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace gameplay {

namespace {
// 画面を保存する区画の時刻（秒）。
constexpr std::array<int, 3> kTimedShots{30, 125, 183};
constexpr float kTimelineDelay = 1.5f;
constexpr float kHintDelay = 0.8f;
constexpr float kHealPickupDelay = 0.6f;
constexpr float kBurstDelay = 0.12f;
// 副武器が2つ以上動いている画面を撮る（始めから持つときも、拠点の画面を撮らない）。
constexpr float kSubWeaponSeconds = 15.0f;
constexpr int kSubWeaponCount = 2;
// 自機の上の数字を撮る、出てからの秒の幅。
constexpr float kNumberFrom = 0.06f, kNumberTo = 0.25f;
/// @brief 新しい敵を撮る、自機までの距離。
constexpr float kEliteDistance = 13.0f;
// 調整パネルを開いている区画の秒と、その中で撮る秒。
constexpr float kPanelFrom = 8.0f, kPanelShot = 8.5f, kPanelTo = 9.0f;
constexpr int kRivalShotCount = 3;
} // namespace

bool SurvivorSectorShots::CaptureTimeline()
{
    // 時間割の出来事：起きた少し後に保存する（timeline_1.png から順に）。
    if (run_.spawner.GetStats().timelineEvents > timelineSeen_) {
        timelineSeen_ = run_.spawner.GetStats().timelineEvents;
        timelineCaptureAt_ = run_.state.elapsed + kTimelineDelay;
    }
    if (timelineCaptureAt_ < 0.0f || run_.state.elapsed < timelineCaptureAt_ || !shots_.CanTake()) {
        return false;
    }
    timelineCaptureAt_ = -1.0f;
    shots_.Take("timeline_" + std::to_string(timelineSeen_));
    return true;
}

bool SurvivorSectorShots::CapturePlayerNumbers()
{
    using Kind = SurvivorPlayerNumbers::Kind;
    static constexpr std::array<std::pair<Kind, const char*>, 3> kNumbers{
        {{Kind::Hurt, "number_hurt"}, {Kind::Heal, "number_heal"}, {Kind::Revive, "number_revive"}}};
    if (!run_.config.hud.hurtNumbers) {
        return false;
    }
    return std::any_of(kNumbers.begin(), kNumbers.end(), [this](const auto& number) {
        const float age = run_.hud.PlayerNumbers().GetNewestAge(number.first);
        return age >= kNumberFrom && age <= kNumberTo && shots_.TakeOnce(number.second);
    });
}

bool SurvivorSectorShots::CaptureFirstScenes()
{
    // レベルアップの瞬間の輪。
    if (run_.levelUp.IsWaiting() && run_.levelUp.GetBurstAge() >= kBurstDelay) {
        shots_.TakeOnce("hero_levelup_burst");
    }
    if (CaptureTimeline() || CapturePlayerNumbers()) {
        return true;
    }
    const auto& heals = run_.heals.GetPickups();
    if (!heals.empty() && heals.front().age >= kHealPickupDelay && shots_.TakeOnce("heal_pickup")) {
        return true;
    }
    return !run_.heroSelect.IsOpen() && run_.state.elapsed >= kSubWeaponSeconds && run_.hero.CountOwnedSubWeapons() >= kSubWeaponCount &&
           shots_.TakeOnce("hero_subweapons");
}

void SurvivorSectorShots::CaptureTuningPanel()
{
    if (run_.state.stage != 0) {
        return;
    }
    const bool show = run_.state.elapsed >= kPanelFrom && run_.state.elapsed < kPanelTo;
    run_.tuning.ShowWithoutPause(show);
    if (show && run_.state.elapsed >= kPanelShot) {
        shots_.TakeOnce("tuning");
    }
}

void SurvivorSectorShots::CaptureScenes()
{
    const auto& hero = run_.hero;
    // 必殺技を、効いている途中で1回。
    if (hero.UltimateActive() && hero.UltimateBehavior().SecondsLeft() < hero.Ultimate().duration * 0.6f) {
        shots_.TakeOnce("hero_barrage");
    }
    CaptureElites();
    CaptureHint();
    CaptureCinematic();
    CaptureWarnings();
    CaptureRival();
    if (nextTimed_ < kTimedShots.size() && run_.state.elapsed >= static_cast<float>(kTimedShots[nextTimed_])) {
        shots_.Take("sector_" + std::to_string(kTimedShots[nextTimed_]));
        ++nextTimed_;
    }
}

void SurvivorSectorShots::CaptureElites()
{
    using Role = ExpEnemy::SurvivorRole;
    static constexpr std::array<const char*, 5> kNames{"", "elite_healer", "elite_warper", "elite_layer", "elite_mine"};
    if (!run_.spawner.ElitesActive() || !shots_.CanTake()) {
        return;
    }
    // それぞれが自機の近くにいる画面を撮る（ワープする敵は、消えている途中）。
    const myEngine::Vector3 self = run_.world.resources.player_->GetWorldPosition();
    for (const ExpEnemy* enemy : run_.world.resources.enemyManager_->GetEnemyPtrs()) {
        const size_t role = enemy ? static_cast<size_t>(enemy->GetSurvivorRole()) : 0;
        if (role == 0 || enemy->IsDead()) {
            continue;
        }
        const myEngine::Vector3 offset = enemy->GetWorldPosition() - self;
        const bool warper = enemy->GetSurvivorRole() == Role::Warper;
        const float dissolve = enemy->GetWarpDissolve();
        if (std::hypot(offset.x, offset.y) > kEliteDistance || (warper && (dissolve <= 0.3f || dissolve >= 0.9f)) ||
            !shots_.TakeOnce(kNames[role])) {
            continue;
        }
        if (warper) {
            warperOffset_ = {offset.x, offset.y, dissolve};
        }
        break;
    }
}

void SurvivorSectorShots::CaptureHint()
{
    if (run_.hints.Showing() >= 0 && run_.hints.Age() >= kHintDelay) {
        shots_.TakeOnce("hint_" + std::to_string(run_.hints.Showing()));
    }
}

void SurvivorSectorShots::CaptureCinematic()
{
    using Mode = SurvivorCinematic::Mode;

    struct Moment {
        Mode mode;
        float at;
        const char* name;
    };

    static constexpr std::array<Moment, 3> kMoments{
        {{Mode::RivalIntro, 1.6f, "rival_intro"}, {Mode::RivalDefeat, 0.9f, "rival_defeat"}, {Mode::PlayerDown, 1.0f, "player_down"}}};
    for (const Moment& moment : kMoments) {
        if (run_.cinematic.GetMode() == moment.mode && run_.cinematic.GetTime() >= moment.at) {
            shots_.TakeOnce(moment.name);
        }
    }
}

void SurvivorSectorShots::CaptureWarnings()
{
    // 群れと輪のそれぞれ最初の予告を、湧く0.5秒前に保存する。包囲の輪は、最初の輪の1秒後。
    for (const SurvivorSpawner::PendingWave& wave : run_.spawner.GetPendingWaves()) {
        if (run_.state.elapsed >= wave.at - 0.5f) {
            shots_.TakeOnce(wave.ring ? "ring_warning" : "swarm_warning");
        }
    }
    if (run_.spawner.GetStats().rings == 1 && run_.state.elapsed >= run_.spawner.GetNextRingAt() - run_.config.threat.ringInterval + 1.0f) {
        shots_.TakeOnce("ring");
    }
}

void SurvivorSectorShots::CaptureRival()
{
    if (!run_.rival.IsActive()) {
        return;
    }
    if (run_.state.elapsed >= run_.rival.GetSpawnedAt() + 10.0f) {
        shots_.TakeOnce("rival");
    }
    // 宿敵の弾が3発以上飛んでいる画面・突進の予告の線（予告の半ば）・撃って1.2秒たった誘導弾。
    const auto bullets = run_.world.resources.bulletManager_->GetBulletPtrs();
    const auto rivalShots = std::count_if(bullets.begin(), bullets.end(), [](const Bullet* bullet) {
        return bullet && !bullet->IsDead() && bullet->IsBossBullet();
    });
    if (rivalShots >= kRivalShotCount) {
        shots_.TakeOnce("rival_shots");
    }
    const auto status = run_.world.resources.enemy_->GetRivalCombatStatus();
    if (status.enabled && status.phase == RivalBossCombat::Phase::DashWarning && status.progress >= 0.5f) {
        shots_.TakeOnce("rival_dash");
    }
    if (std::any_of(bullets.begin(), bullets.end(), [](const Bullet* bullet) {
            return bullet && !bullet->IsDead() && bullet->IsHoming() && bullet->GetVisualAge() >= 1.2f;
        })) {
        shots_.TakeOnce("rival_homing");
    }
}

} // namespace gameplay
