#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <array>
#include <cmath>

// 敵の湧き方のうち、時間割（設定の timeline）の出来事：壁・切れ目のある輪・大群・中ボス。

namespace gameplay {

using namespace survivorrun;

namespace {
constexpr int kGapAttempts = 12;
constexpr float kMidBossAccelerationScale = 1.5f; // 最高速度に対する加速度
constexpr float kNoticeSeconds = 1.4f;

/// @brief 宿敵が出ている間は止める出来事か。
bool IsQuietedByRival(const std::string& kind)
{
    return kind == "wall" || kind == "ring" || kind == "surge";
}
} // namespace

void SurvivorSpawner::SyncTimeline()
{
    timelineNext_ = static_cast<size_t>(
        std::count_if(config_.timeline.begin(), config_.timeline.end(), [this](const TimelineEvent& event) { return event.at <= state_.elapsed; }));
}

void SurvivorSpawner::SkipTimeline()
{
    timelineNext_ = config_.timeline.size();
}

bool SurvivorSpawner::IsMidBoss(uint64_t id) const
{
    return std::any_of(midBosses_.begin(), midBosses_.end(), [id](const auto& boss) { return boss.first == id; });
}

void SurvivorSpawner::UpdateTimeline()
{
    // 宿敵が出ている間は、壁・包囲・大群を出さない（湧きを減らす設定のとき）。
    const bool quiet = rival_.IsActive() && (config_.rival.spawnCountScale < 1.0f || config_.rival.spawnMaxScale < 1.0f);
    // 切れ目のある輪は、warn 秒前に切れ目の向きを決めて知らせる。
    for (size_t i = timelineNext_; i < config_.timeline.size() && ringWarning_.at < 0.0f && !quiet; ++i) {
        const TimelineEvent& event = config_.timeline[i];
        if (event.kind == "ring" && event.gap > 0.0f && event.warn > 0.0f && state_.elapsed < event.at && state_.elapsed >= event.at - event.warn) {
            ringWarning_ = {event.at, event.warn, PickRingGap(event.radius), event.gap, event.radius};
        }
    }
    while (timelineNext_ < config_.timeline.size() && state_.elapsed >= config_.timeline[timelineNext_].at) {
        const TimelineEvent& event = config_.timeline[timelineNext_++];
        if (!quiet || !IsQuietedByRival(event.kind)) {
            RunTimelineEvent(event);
        }
    }
    // 中ボスが倒れたら（いなくなったら）、ごほうびを渡してもらう。
    for (auto it = midBosses_.begin(); it != midBosses_.end();) {
        const auto& enemies = world_.resources.enemyManager_->GetEnemyPtrs();
        const bool alive = std::any_of(enemies.begin(), enemies.end(), [&](const ExpEnemy* enemy) {
            return enemy && !enemy->IsDead() && enemy->GetCollisionId() == it->first;
        });
        if (alive) {
            ++it;
            continue;
        }
        ++stats_.midBossKills;
        world_.gameplayHud->ShowCallout("中ボスを倒した", kNoticeSeconds);
        events_.midBossDefeated(it->second);
        it = midBosses_.erase(it);
    }
}

void SurvivorSpawner::RunTimelineEvent(const TimelineEvent& event)
{
    struct Entry {
        const char* kind;
        void (SurvivorSpawner::*run)(const TimelineEvent&);
    };
    static constexpr std::array<Entry, 4> kEntries{{{"wall", &SurvivorSpawner::SpawnWall},
                                                    {"ring", &SurvivorSpawner::SpawnTimelineRing},
                                                    {"surge", &SurvivorSpawner::StartSurge},
                                                    {"midBoss", &SurvivorSpawner::SpawnMidBoss}}};
    ++stats_.timelineEvents;
    for (const Entry& entry : kEntries) {
        if (event.kind == entry.kind) {
            (this->*entry.run)(event);
        }
    }
    if (!event.text.empty()) {
        world_.gameplayHud->ShowCallout(event.text, kNoticeSeconds);
    }
}

void SurvivorSpawner::SpawnWall(const TimelineEvent& event)
{
    // 画面のすぐ外の両側に、縁に沿って等間隔に並べる。両側から挟むように寄ってくるので、どちらかを破って抜ける。
    const myEngine::Vector3 camera = world_.resources.camera->GetTranslate();
    const auto [halfWidth, halfHeight] = HalfSpawnView();
    const bool vertical = event.side == "topBottom";
    const int count = (std::max)(1, event.count);
    for (const float sign : {-1.0f, 1.0f}) {
        for (int i = 0; i < count; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(count) * 2.0f - 1.0f;
            const myEngine::Vector3 position =
                vertical ? myEngine::Vector3{camera.x + t * halfWidth, camera.y + sign * (halfHeight + kEdgeOut), 0.0f}
                         : myEngine::Vector3{camera.x + sign * (halfWidth + kEdgeOut), camera.y + t * halfHeight, 0.0f};
            SpawnChaser(event.shape, position, event.speed);
        }
    }
}

void SurvivorSpawner::SpawnTimelineRing(const TimelineEvent& event)
{
    // 自機のまわりに等間隔に並べ、いっせいに寄らせる。
    const myEngine::Vector3 player = world_.resources.player_->GetWorldPosition();
    const int count = (std::max)(1, event.count);
    std::uniform_real_distribution<float> turn(0.0f, myEngine::kTwoPi);
    const float start = turn(random_);
    const bool gap = event.gap > 0.0f;
    const float gapAngle = !gap ? 0.0f : ringWarning_.at >= 0.0f ? ringWarning_.angle : PickRingGap(event.radius);
    ringWarning_.at = -1.0f;
    for (int i = 0; i < count; ++i) {
        const float angle = start + myEngine::kTwoPi * static_cast<float>(i) / static_cast<float>(count);
        if (gap && std::abs(std::remainder(angle - gapAngle, myEngine::kTwoPi)) <= myEngine::ToRadians(event.gap * 0.5f)) {
            continue;
        }
        SpawnChaser(event.shape, {player.x + std::cos(angle) * event.radius, player.y + std::sin(angle) * event.radius, 0.0f}, event.speed);
    }
}

void SurvivorSpawner::StartSurge(const TimelineEvent& event)
{
    surges_.push_back({event.duration > 0.0f ? state_.elapsed + event.duration : 0.0f, event.intervalScale, event.countScale, event.maxAliveAdd});
    ++stats_.surges;
    std::erase_if(surges_, [this](const Surge& surge) { return surge.until > 0.0f && state_.elapsed >= surge.until; });
}

void SurvivorSpawner::SpawnMidBoss(const TimelineEvent& event)
{
    // 画面のすぐ外から、大きく硬い1体。
    const auto position = FindSpawnPosition();
    const int hp = static_cast<int>(std::lround(static_cast<float>((std::max)(1, event.hp)) * EnemyHpScale()));
    if (!position || !world_.resources.enemyManager_->SpawnLevelEnemy(*position, event.shape, hp)) {
        return;
    }
    ExpEnemy* enemy = LastSpawned();
    enemy->SetSizeScale(event.scale);
    enemy->SetPlayerChase(event.speed * kMidBossAccelerationScale * EnemySpeedScale(), event.speed * EnemySpeedScale());
    if (event.exp > 0) {
        enemy->SetExpValue(static_cast<uint32_t>(event.exp));
    }
    midBosses_.push_back({enemy->GetCollisionId(), event.rewards});
    world_.screenEffects.TriggerBossEntry();
}

float SurvivorSpawner::PickRingGap(float radius)
{
    const myEngine::Vector3 self = world_.resources.player_->GetWorldPosition();
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    const bool moving = myEngine::Length(playerVelocity_) > kMinMoveSpeed;
    const float heading = std::atan2(playerVelocity_.y, playerVelocity_.x);
    float angle = 0.0f;
    for (int attempt = 0; attempt < kGapAttempts; ++attempt) {
        // 進む向きの左右60度を除いた、残りの240度から選ぶ。止まっているときは、どこでもよい。
        angle = moving ? heading + myEngine::kTwoPi * (1.0f / 6.0f + unit(random_) * 2.0f / 3.0f) : unit(random_) * myEngine::kTwoPi;
        if (IsInsideSpawnArea(self.x + std::cos(angle) * radius, self.y + std::sin(angle) * radius)) {
            break;
        }
    }
    return angle;
}

} // namespace gameplay
