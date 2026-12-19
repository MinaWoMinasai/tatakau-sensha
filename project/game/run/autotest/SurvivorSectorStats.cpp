#include "game/run/autotest/SurvivorSectorStats.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorPickups.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

namespace gameplay {

namespace {
constexpr float kSampleSeconds = 10.0f;
/// @brief 敵の数の最大を見始める区画の秒。
constexpr float kCrowdedSeconds = 120.0f;
// 控える速さの数の上限と、押し飛ばし・部屋を移ったときの飛びとして数えない速さ。
constexpr size_t kMaxPlayerSpeeds = 100000;
constexpr size_t kMaxShapeSpeeds = 200000;
constexpr float kMaxPlayerSpeed = 100.0f;
constexpr float kMaxShapeSpeed = 60.0f;
constexpr float kMinGoalDistance = 2.0f;

/// @brief 速さの分布（真ん中・9割・一番速い）。
nlohmann::json Describe(std::vector<float> values)
{
    if (values.empty()) {
        return nullptr;
    }
    std::sort(values.begin(), values.end());
    return {
        {"median", values[values.size() / 2]}, {"p90", values[values.size() * 9 / 10]}, {"max", values.back()}, {"samples", values.size()}};
}

/// @brief 形の番号（四角・三角・五角）。ほかの敵なら負。
int ShapeIndex(ExpEnemyType type)
{
    return type == ExpEnemyType::Square ? 0 : type == ExpEnemyType::Triangle ? 1 : type == ExpEnemyType::Pentagon ? 2 : -1;
}
} // namespace

SurvivorSectorStats::SurvivorSectorStats(SurvivorRunParts& run) : run_(run), fps_(run.options.drawnFrames) {}

void SurvivorSectorStats::Update(float dt, float time, float goalDistance)
{
    if (dt > 0.0f) {
        MeasurePlayer(dt, time, goalDistance);
        MeasureShapes(dt);
    }
    lastPosition_ = run_.world.resources.player_->GetWorldPosition();
    CountHomingTurns();
    KeepBulletStats();
    maxHeat_ = (std::max)(maxHeat_, run_.world.resources.player_->GetWeapons().GetHeat().GetHeat());
    maxChasers_ = (std::max)(maxChasers_, run_.spawner.CountChasers());
    Sample(time);
}

void SurvivorSectorStats::MeasurePlayer(float dt, float time, float goalDistance)
{
    // 動こうとしている間（目標が遠い）だけ測る。
    const myEngine::Vector3 position = run_.world.resources.player_->GetWorldPosition();
    const float speed = std::hypot(position.x - lastPosition_.x, position.y - lastPosition_.y) / dt;
    if (time <= 1.0f || goalDistance <= kMinGoalDistance || speed >= kMaxPlayerSpeed) {
        return;
    }
    moveDistance_ += speed * dt;
    moveSeconds_ += dt;
    if (playerSpeeds_.size() < kMaxPlayerSpeeds) {
        playerSpeeds_.push_back(speed);
    }
}

void SurvivorSectorStats::MeasureShapes(float dt)
{
    std::unordered_map<uint64_t, myEngine::Vector3> seen;
    for (const ExpEnemy* enemy : run_.world.resources.enemyManager_->GetEnemyPtrs()) {
        if (!enemy || enemy->IsDead() || enemy->IsRunResource()) {
            continue;
        }
        const int shape = ShapeIndex(enemy->GetType());
        const myEngine::Vector3 at = enemy->GetWorldPosition();
        if (const auto last = enemyLast_.find(enemy->GetCollisionId()); shape >= 0 && last != enemyLast_.end()) {
            const float speed = std::hypot(at.x - last->second.x, at.y - last->second.y) / dt;
            std::vector<float>& speeds = shapeSpeeds_[static_cast<size_t>(shape)];
            if (speed < kMaxShapeSpeed && speeds.size() < kMaxShapeSpeeds) {
                speeds.push_back(speed);
            }
        }
        seen[enemy->GetCollisionId()] = at;
    }
    enemyLast_ = std::move(seen);
}

void SurvivorSectorStats::CountHomingTurns()
{
    const survivor::WeaponDefinition* weapon = run_.hero.ActiveWeapon();
    if (!weapon || weapon->homingPower <= 0.0f) {
        homingDirections_.clear();
        return;
    }
    for (const Bullet* bullet : run_.world.resources.bulletManager_->GetBulletPtrs()) {
        if (!bullet || bullet->IsDead() || bullet->GetOwner() != kPlayer || myEngine::Length(bullet->GetMove()) < 0.001f) {
            continue;
        }
        const myEngine::Vector3 direction = myEngine::Normalize(bullet->GetMove());
        const auto [entry, added] = homingDirections_.try_emplace(bullet->GetCollisionId(), direction);
        if (!added && myEngine::Length(entry->second - direction) > 0.002f) {
            ++homingTurns_;
        }
        entry->second = direction;
    }
}

void SurvivorSectorStats::KeepBulletStats()
{
    const auto& stats = run_.world.resources.bulletManager_->GetShooterStats();
    const auto keep = [](uint64_t& kept, uint64_t now) {
        kept = (std::max)(kept, now);
    };
    keep(chainHits_, stats.chainHits);
    keep(burstTriggers_, stats.burstTriggers);
    keep(burstRepeats_, stats.burstRepeats);
}

void SurvivorSectorStats::Sample(float time)
{
    const SurvivorSpawner::AliveCounts alive = run_.spawner.CountAlive();
    if (run_.state.elapsed >= kCrowdedSeconds) {
        maxAliveAfterTwoMinutes_ = (std::max)(maxAliveAfterTwoMinutes_, alive.total);
    }
    if (time < nextSample_) {
        return;
    }
    nextSample_ += kSampleSeconds;
    const auto& player = *run_.world.resources.player_;
    samples_.push_back({{"t", static_cast<int>(run_.state.elapsed)},
                        {"shapes", alive.shapes},
                        {"tanks", alive.tanks},
                        {"big", alive.bigPentagons},
                        {"total", alive.total},
                        {"fps", std::round(fps_.Take() * 10.0) / 10.0},
                        {"hp", player.GetHp()},
                        {"level", run_.state.level},
                        {"collected", run_.state.expCollected},
                        {"dropped", run_.state.expDropped},
                        {"shards", run_.pickups.GetCount()},
                        {"shots", player.GetWeapons().GetPrimaryAttackCount() - sampleShots_},
                        {"heat", player.GetWeapons().GetHeat().GetHeat()},
                        {"burst", burstTriggers_},
                        {"repeat", burstRepeats_},
                        {"overheats", player.GetWeapons().GetHeat().GetOverheatCount()},
                        {"threat", run_.spawner.GetThreatStage()},
                        {"rivalHp", run_.rival.IsActive() ? run_.world.resources.enemy_->GetHp() : -1}});
    sampleShots_ = player.GetWeapons().GetPrimaryAttackCount();
}

void SurvivorSectorStats::AddTo(nlohmann::json& root) const
{
    root["homingTurns"] = homingTurns_;
    root["maxAliveAfterTwoMinutes"] = maxAliveAfterTwoMinutes_;
    root["maxHeat"] = maxHeat_;
    root["maxChasers"] = maxChasers_;
    root["chainHits"] = chainHits_;
    root["samples"] = samples_;
    root["hero"]["walkSpeed"] = moveDistance_ / (std::max)(0.001f, moveSeconds_);
    root["hero"]["speeds"] = {{"player", Describe(playerSpeeds_)},
                              {"square", Describe(shapeSpeeds_[0])},
                              {"triangle", Describe(shapeSpeeds_[1])},
                              {"pentagon", Describe(shapeSpeeds_[2])}};
}

} // namespace gameplay
