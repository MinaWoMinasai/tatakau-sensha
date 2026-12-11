#include "game/run/session/SurvivorSpawner.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

// 敵の湧き方：図形・群れ・包囲の輪・敵戦車・大五角と、脅威の段階、湧く位置の探し方。時間割の出来事は SurvivorSpawnTimeline.cpp。

namespace gameplay {

using namespace survivorrun;

namespace {
// 1回の更新で湧かせる数の上限と、湧かせる場所を探す回数。
constexpr int kMaxSpawnsPerUpdate = 12;
constexpr int kEdgeAttempts = 16;
constexpr int kRingAttempts = 16;
constexpr int kRoomAttempts = 8;
// 画面の縁からこれだけ外へ出して湧かせる（足す長さはばらける）。
constexpr float kEdgeOutRange = 2.0f;
constexpr float kMinSpawnInterval = 0.05f;
constexpr float kChaseAccelerationScale = 1.5f; // 最高速度に対する加速度
constexpr float kFirstRingDelay = 3.0f;

// 自機の速さのならし。区画の移りや押し返しの跳び（1秒にこの距離以上）は無視する。
constexpr float kJumpSpeed = 30.0f;
constexpr float kVelocityBlend = 4.0f;

// 知らせの文字を出す秒。
constexpr float kThreatNoticeSeconds = 1.2f;
constexpr float kRingNoticeSeconds = 0.8f;

/// @brief 湧いた向き（Stats::sectors の並び）。
enum Sector : size_t {
    kForward,
    kSide,
    kBack,
    kAnywhere
};
} // namespace

SurvivorSpawner::SurvivorSpawner(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state, const SurvivorRival& rival,
                                 std::mt19937& random, Events events)
    : world_(world), config_(config), state_(state), rival_(rival), random_(random), events_(std::move(events)),
      elites_(
          world, random,
          [this] {
              return FindSpawnPosition();
          },
          [this](const char* prefab, const myEngine::Vector3& at) {
              return SpawnShape(prefab, at, false);
          })
{
}

void SurvivorSpawner::StartStage()
{
    threatStage_ = 1;
    spawnBudget_ = 0.0f;
    ResetGrowth();
    nextSwarm_ = config_.swarm.from;
    nextTank_ = config_.tanks.from;
    nextBigPentagon_ = config_.bigPentagon.from;
    nextHeavy_ = 0.0f;
    nextRing_ = 0.0f;
    pendingWaves_.clear();
    timelineNext_ = 0;
    ringWarning_.at = -1.0f;
    midBosses_.clear();
    hasLastPlayerPosition_ = false;
    playerVelocity_ = {};
    elites_.Reset(config_.elites);
}

void SurvivorSpawner::ResetGrowth()
{
    growthTimer_ = 0.0f;
    growthRemainder_ = 0.0f;
    growthPending_ = 0;
    surges_.clear();
}

void SurvivorSpawner::DelaySpecials(float at)
{
    nextSwarm_ = nextTank_ = nextBigPentagon_ = at;
}

SurvivorSpawner::AliveCounts SurvivorSpawner::CountAlive() const
{
    AliveCounts counts;
    for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (!enemy || enemy->IsDead()) {
            continue;
        }
        ++counts.total;
        if (enemy->GetType() == ExpEnemyType::Shooter || enemy->IsCombatRole()) {
            ++counts.tanks;
        } else if (enemy->GetType() == ExpEnemyType::Pentagon && enemy->GetRadius() > 1.0f) {
            ++counts.bigPentagons;
        } else {
            ++counts.shapes;
        }
    }
    return counts;
}

int SurvivorSpawner::CountChasers() const
{
    int count = 0;
    for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (enemy && !enemy->IsDead() && enemy->GetChase().IsActive()) {
            ++count;
        }
    }
    return count;
}

void SurvivorSpawner::Update(float dt)
{
    spawnBudget_ = (std::min)(spawnBudget_ + config_.maxSpawnsPerSecond * dt, config_.maxSpawnsPerSecond);
    const AliveCounts alive = CountAlive();
    WarnSwarm();
    ReleasePendingWaves();
    SpawnHeavySquares();
    SpawnTank(alive.tanks);
    SpawnBigPentagon(alive.bigPentagons);
    SpawnShapes(dt, alive.shapes);
}

void SurvivorSpawner::WarnSwarm()
{
    // 三角の群れ：輪の1点から、まとまって自機へ寄ってくる。群れは予算と別に湧かせる。
    // 脅威の段階が上がるほど、群れは大きく、間隔は短くなる。湧く lead 秒前に場所を決めて予告し、時刻が来たら湧かせる。
    if (config_.swarmCount <= 0 || state_.elapsed < nextSwarm_ - config_.telegraph.lead) {
        return;
    }
    const int extraStages = threatStage_ - 1;
    const float at = nextSwarm_;
    nextSwarm_ += config_.swarm.interval * std::pow(config_.threat.swarmIntervalScalePerStage, static_cast<float>(extraStages));
    if (const auto center = FindSpawnPosition()) {
        pendingWaves_.push_back({at, *center, config_.swarmCount + config_.threat.swarmCountPerStage * extraStages, false});
        events_.warned(SurvivorHintBanner::Hint::Swarm);
    }
}

void SurvivorSpawner::ReleasePendingWaves()
{
    for (size_t i = 0; i < pendingWaves_.size();) {
        const PendingWave wave = pendingWaves_[i];
        if (state_.elapsed < wave.at) {
            ++i;
            continue;
        }
        pendingWaves_.erase(pendingWaves_.begin() + static_cast<std::ptrdiff_t>(i));
        const int waveCount = (std::max)(1, static_cast<int>(std::lround(static_cast<float>(wave.count) * config_.stages.swarmScale)));
        const int count = (std::min)(waveCount, config_.telegraph.maxChasers - CountChasers());
        if (count <= 0) {
            ++stats_.wavesSkipped;
            continue;
        }
        if (wave.ring) {
            SpawnRing(count);
            continue;
        }
        std::uniform_real_distribution<float> offset(-config_.swarmSpread, config_.swarmSpread);
        for (int n = 0; n < count; ++n) {
            myEngine::Vector3 position = wave.center + myEngine::Vector3{offset(random_), offset(random_), 0.0f};
            position = ClampToSpawnArea(position);
            if (!world_.resources.stage_->IsCollisionWithAnyBlock(position, kSpawnClearance) && SpawnShape("Triangle", position, true) &&
                ElitesActive() && std::uniform_real_distribution<float>(0.0f, 1.0f)(random_) < config_.elites.erraticRatio) {
                elites_.MakeErratic(config_.elites, *LastSpawned());
            }
        }
        ++stats_.swarms;
    }
}

void SurvivorSpawner::SpawnHeavySquares()
{
    // 重い四角：大きく硬く、ゆっくり迫る。脅威の段階が fromStage に達してから、一定の間隔で湧く。
    const auto& heavy = config_.heavySquare;
    if (heavy.count <= 0 || threatStage_ < heavy.fromStage || state_.elapsed < nextHeavy_) {
        return;
    }
    nextHeavy_ = state_.elapsed + heavy.interval;
    const int room = config_.telegraph.maxChasers - CountChasers();
    for (int i = 0; i < (std::min)(heavy.count, room); ++i) {
        const auto position = FindSpawnPosition();
        if (!position || !SpawnShape("Square", *position, false)) {
            continue;
        }
        ExpEnemy* enemy = LastSpawned();
        enemy->SetSizeScale(heavy.scale);
        enemy->SetHp(static_cast<int>(std::lround(static_cast<float>(enemy->GetMaxHp()) * heavy.hpScale)));
        enemy->GetChase().Set(heavy.acceleration * EnemySpeedScale(), heavy.maxSpeed * EnemySpeedScale());
        ++stats_.heavySquares;
    }
}

void SurvivorSpawner::SpawnTank(int aliveTanks)
{
    // 敵戦車：一定の間隔で、同時に maxAlive 体まで。種類は順番に回す。
    if (config_.tankTypes.empty() || state_.elapsed < nextTank_ || spawnBudget_ < 1.0f) {
        return;
    }
    nextTank_ = state_.elapsed + config_.tanks.interval;
    if (aliveTanks >= config_.tanks.maxAlive + config_.threat.tankMaxAlivePerStage * (threatStage_ - 1)) {
        return;
    }
    const auto position = FindSpawnPosition();
    if (position && world_.resources.enemyManager_->SpawnLevelEnemy(*position, config_.tankTypes[nextTankType_ % config_.tankTypes.size()])) {
        ScaleLastSpawnHp();
        ++nextTankType_;
        spawnBudget_ -= 1.0f;
    }
}

void SurvivorSpawner::SpawnBigPentagon(int aliveBigPentagons)
{
    // 大五角：五角を大きく硬くしたもの。
    if (state_.elapsed < nextBigPentagon_ || spawnBudget_ < 1.0f) {
        return;
    }
    nextBigPentagon_ = state_.elapsed + config_.bigPentagon.interval;
    if (aliveBigPentagons >= config_.bigPentagon.maxAlive) {
        return;
    }
    const auto position = FindSpawnPosition();
    const int hp = static_cast<int>(std::lround(static_cast<float>(config_.bigPentagonHp) * EnemyHpScale()));
    if (position && world_.resources.enemyManager_->SpawnLevelEnemy(*position, "Pentagon", hp)) {
        ExpEnemy* enemy = LastSpawned();
        enemy->SetSizeScale(config_.bigPentagonScale);
        enemy->SetExpValue(static_cast<uint32_t>(config_.bigPentagonExp));
        spawnBudget_ -= 1.0f;
    }
}

int SurvivorSpawner::AdvanceGrowth(float dt, int aliveShapes)
{
    // 間隔ごとに数を足していき、生存数の上限までの分だけ湧かせる（予算は使わず、1回の更新で湧かせる数には上限がある）。
    const auto point = CurrentGrowth();
    growthTimer_ -= dt;
    while (growthTimer_ <= 0.0f) {
        growthTimer_ += (std::max)(kMinSpawnInterval, point.interval);
        growthRemainder_ += point.count;
        const int add = static_cast<int>(growthRemainder_);
        growthRemainder_ -= static_cast<float>(add);
        growthPending_ += add;
    }
    const int cap = static_cast<int>(std::lround(point.maxAlive));
    growthPending_ = (std::min)(growthPending_, (std::max)(0, cap));
    stats_.growthAliveMax = (std::max)(stats_.growthAliveMax, aliveShapes);
    return (std::min)({growthPending_, (std::max)(0, cap - aliveShapes), kMaxSpawnsPerUpdate});
}

void SurvivorSpawner::SpawnShapes(float dt, int aliveShapes)
{
    const bool growth = config_.growth.enabled;
    int missing = growth ? AdvanceGrowth(dt, aliveShapes) : static_cast<int>(config_.ShapeTarget(state_.elapsed)) - aliveShapes;
    const auto& weights = config_.ShapeWeightsAt(state_.elapsed);
    std::discrete_distribution<int> pick(weights.begin(), weights.end());
    const auto& lunge = config_.lungePentagon;
    std::uniform_real_distribution<float> chance(0.0f, 1.0f);
    std::uniform_real_distribution<float> phase(0.0f, (std::max)(0.1f, lunge.interval));
    int chasers = CountChasers();
    while (missing > 0 && (growth || spawnBudget_ >= 1.0f)) {
        const auto position = FindSpawnPosition();
        if (!position) {
            break;
        }
        const size_t kind = static_cast<size_t>(pick(random_));
        const bool spawned = SpawnShape(kShapePrefabs[kind], *position, false);
        // 寄ってくる図形（設定の shapes.chase）：形ごとの速さで自機へ寄る。
        if (spawned && config_.shapeChase[kind].second > 0.0f) {
            LastSpawned()->GetChase().Set(config_.shapeChase[kind].first * EnemySpeedScale(),
                                          config_.shapeChase[kind].second * EnemySpeedScale());
        }
        if (spawned && growth) {
            --growthPending_;
            ++stats_.growthSpawned;
        }
        if (spawned && kind == kPentagonShape && threatStage_ >= lunge.fromStage && chasers < config_.telegraph.maxChasers && chance(random_) < lunge.chance) {
            // 突進する五角：ゆっくり寄り、周期ごとに溜めてから速く迫る。周期は個体ごとにずらす。
            ExpEnemy* enemy = LastSpawned();
            enemy->GetChase().Set(lunge.acceleration, lunge.maxSpeed);
            enemy->GetChase().SetLunge(lunge.interval, lunge.windup, lunge.duration, lunge.lungeSpeed, phase(random_));
            ++chasers;
            ++stats_.lungePentagons;
        }
        if (!growth) {
            spawnBudget_ -= 1.0f;
        }
        --missing;
    }
}

survivor::SpawnConfig::SpawnGrowth::Point SurvivorSpawner::CurrentGrowth() const
{
    auto point = config_.growth.At(state_.elapsed);
    for (const Surge& surge : surges_) {
        if (surge.until <= 0.0f || state_.elapsed < surge.until) {
            point.interval *= (std::max)(kMinSpawnInterval, surge.intervalScale);
            point.count *= (std::max)(0.0f, surge.countScale);
            point.maxAlive += static_cast<float>(surge.maxAliveAdd);
        }
    }
    // 宿敵が出ている間は、湧きを減らす（止めはしない）。
    if (rival_.IsActive()) {
        point.count *= config_.rival.spawnCountScale;
        point.maxAlive *= config_.rival.spawnMaxScale;
    }
    return point;
}

void SurvivorSpawner::UpdateElites(float dt)
{
    elites_.UpdateRings(dt);
    if (ElitesActive()) {
        elites_.Update(config_.elites, dt, state_.elapsed);
    }
}

bool SurvivorSpawner::ElitesActive() const
{
    return state_.stage + 1 >= config_.elites.fromStage;
}

ExpEnemy* SurvivorSpawner::LastSpawned() const
{
    return world_.resources.enemyManager_->GetEnemyPtrs().back();
}

ExpEnemy* SurvivorSpawner::SpawnChaser(const std::string& prefab, const myEngine::Vector3& position, float speed)
{
    if (!IsInsideSpawnArea(position.x, position.y) || world_.resources.stage_->IsCollisionWithAnyBlock(position, kSpawnClearance) ||
        !SpawnShape(prefab.c_str(), position, false)) {
        return nullptr;
    }
    ExpEnemy* enemy = LastSpawned();
    enemy->GetChase().Set(speed * kChaseAccelerationScale * EnemySpeedScale(), speed * EnemySpeedScale());
    return enemy;
}

bool SurvivorSpawner::CanSpawnAt(const myEngine::Vector3& position) const
{
    const myEngine::Vector3 camera = world_.resources.camera->GetTranslate();
    const auto [halfWidth, halfHeight] = HalfSpawnView();
    const bool offScreen = std::abs(position.x - camera.x) > halfWidth || std::abs(position.y - camera.y) > halfHeight;
    return offScreen && !world_.resources.stage_->IsCollisionWithAnyBlock(position, kSpawnClearance);
}

std::optional<myEngine::Vector3> SurvivorSpawner::FindSpawnPosition()
{
    if (config_.ringScreenEdge) {
        if (const auto position = FindEdgePosition()) {
            return position;
        }
    }
    // 自機の周りの輪から探す。壁際で輪が部屋の外に出るときは、画面の外でありさえすればよい。
    const myEngine::Vector3 player = world_.resources.player_->GetWorldPosition();
    std::uniform_real_distribution<float> angle(0.0f, myEngine::kTwoPi);
    std::uniform_real_distribution<float> distance(config_.ringMinDistance, config_.ringMaxDistance);
    std::uniform_real_distribution<float> anyX(kSpawnMinX, kSpawnMaxX), anyY(kSpawnMinY, kSpawnMaxY);
    for (int attempt = 0; attempt < kRingAttempts + kRoomAttempts; ++attempt) {
        myEngine::Vector3 position{};
        if (attempt < kRingAttempts) {
            const float a = angle(random_), d = distance(random_);
            position = {player.x + std::cos(a) * d, player.y + std::sin(a) * d, 0.0f};
            position = ClampToSpawnArea(position);
        } else {
            position = {anyX(random_), anyY(random_), 0.0f};
        }
        if (CanSpawnAt(position)) {
            return position;
        }
    }
    return std::nullopt;
}

std::optional<myEngine::Vector3> SurvivorSpawner::FindEdgePosition()
{
    const myEngine::Vector3 camera = world_.resources.camera->GetTranslate();
    const auto [halfWidth, halfHeight] = HalfSpawnView();
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    // 進む向きで振り分ける：前（±45度）・横（左右の±45〜135度）・後ろ。止まっているときや割合0は、縁のどこからでも。
    const float weightSum = config_.spawnForward + config_.spawnSide + config_.spawnBack;
    if (weightSum > 0.0f && myEngine::Length(playerVelocity_) > kMinMoveSpeed) {
        const float heading = std::atan2(playerVelocity_.y, playerVelocity_.x);
        for (int attempt = 0; attempt < kEdgeAttempts; ++attempt) {
            const float pick = unit(random_) * weightSum;
            Sector sector = kBack;
            float offset = myEngine::kPi + (unit(random_) - 0.5f) * myEngine::kHalfPi;
            if (pick < config_.spawnForward) {
                sector = kForward;
                offset = (unit(random_) - 0.5f) * myEngine::kHalfPi;
            } else if (pick < config_.spawnForward + config_.spawnSide) {
                sector = kSide;
                offset = (unit(random_) < 0.5f ? 1.0f : -1.0f) * (myEngine::kHalfPi * 0.5f + unit(random_) * myEngine::kHalfPi);
            }
            const float a = heading + offset;
            const float dx = std::cos(a), dy = std::sin(a);
            // カメラの中心から、その向きに画面の縁まで伸ばし、少し外へ出す。
            const float toEdge = (std::min)(std::abs(dx) > 0.0001f ? halfWidth / std::abs(dx) : 1.0e6f,
                                            std::abs(dy) > 0.0001f ? halfHeight / std::abs(dy) : 1.0e6f);
            const float out = toEdge + kEdgeOut + unit(random_) * kEdgeOutRange;
            const myEngine::Vector3 position = ClampToSpawnArea({camera.x + dx * out, camera.y + dy * out, 0.0f});
            if (CanSpawnAt(position)) {
                ++stats_.sectors[sector];
                return position;
            }
        }
    }
    ++stats_.sectors[kAnywhere];
    // 上下左右の縁を、縁の長さに比例して選び、縁に沿ってばらける。
    for (int attempt = 0; attempt < kEdgeAttempts; ++attempt) {
        const float along = unit(random_) * (halfWidth + halfHeight) * 2.0f;
        const float sideOut = kEdgeOut + unit(random_) * kEdgeOutRange;
        myEngine::Vector3 position{};
        if (along < halfWidth * 2.0f) {
            const float y = unit(random_) < 0.5f ? -(halfHeight + sideOut) : halfHeight + sideOut;
            position = {camera.x - halfWidth + along, camera.y + y, 0.0f};
        } else {
            const float x = unit(random_) < 0.5f ? -(halfWidth + sideOut) : halfWidth + sideOut;
            position = {camera.x + x, camera.y - halfHeight + (along - halfWidth * 2.0f), 0.0f};
        }
        position = ClampToSpawnArea(position);
        if (CanSpawnAt(position)) {
            return position;
        }
    }
    return std::nullopt;
}

bool SurvivorSpawner::SpawnShape(const char* prefab, const myEngine::Vector3& position, bool chase)
{
    if (!world_.resources.enemyManager_->SpawnLevelEnemy(position, prefab)) {
        return false;
    }
    ScaleLastSpawnHp();
    if (chase) {
        // 段階が上がるほど速く寄る。加速度は最高速度と同じ割合で上げる。
        const float maxSpeed = config_.swarmMaxSpeed + config_.threat.swarmSpeedPerStage * static_cast<float>(threatStage_ - 1);
        const float acceleration = config_.swarmMaxSpeed > 0.0f ? config_.swarmAcceleration * maxSpeed / config_.swarmMaxSpeed : 0.0f;
        LastSpawned()->GetChase().Set(acceleration * EnemySpeedScale(), maxSpeed * EnemySpeedScale());
    }
    return true;
}

float SurvivorSpawner::EnemyHpScale() const
{
    // ステージごとの倍率（足りなければ最後の値）と、経過分ごとに指数で上がる倍率も掛ける。
    const auto& scales = config_.waves.enemyHp;
    const float stage = scales.empty() ? 1.0f : scales[(std::min)(static_cast<size_t>((std::max)(0, state_.stage)), scales.size() - 1)];
    return (std::max)(0.1f, (1.0f + config_.threat.enemyHpPerStage * static_cast<float>(threatStage_ - 1)) * stage *
                                config_.growth.HpScale(state_.elapsed));
}

float SurvivorSpawner::EnemySpeedScale() const
{
    return config_.growth.SpeedScale(state_.elapsed);
}

void SurvivorSpawner::ScaleLastSpawnHp()
{
    const float scale = EnemyHpScale();
    if (scale == 1.0f || world_.resources.enemyManager_->GetEnemyPtrs().empty()) {
        return;
    }
    ExpEnemy* enemy = LastSpawned();
    enemy->SetHp(static_cast<int>(std::lround(static_cast<float>(enemy->GetMaxHp()) * scale)));
}

void SurvivorSpawner::UpdateThreat()
{
    // ステージごとに、脅威の段階を上乗せする（足りなければ最後の値）。
    const auto& offsets = config_.waves.threatOffset;
    const int offset = offsets.empty() ? 0 : offsets[(std::min)(static_cast<size_t>((std::max)(0, state_.stage)), offsets.size() - 1)];
    const int stage = (std::clamp)(config_.ThreatStage(state_.elapsed) + offset, 1, (std::max)(1, config_.threat.maxStage));
    if (stage != threatStage_) {
        threatStage_ = stage;
        std::string text = "脅威 Lv" + std::to_string(stage);
        if (stage == config_.threat.ringFromStage) {
            text += "　─　包囲が来る";
            nextRing_ = state_.elapsed + kFirstRingDelay;
        }
        world_.gameplayHud->ShowCallout(text, kThreatNoticeSeconds);
    }
    // 包囲の輪も lead 秒前に予告する（輪の中心は、湧く時刻の自機の位置）。
    if (config_.threat.ringCount > 0 && threatStage_ >= config_.threat.ringFromStage && state_.elapsed >= nextRing_ - config_.telegraph.lead) {
        pendingWaves_.push_back({nextRing_, {}, config_.threat.ringCount, true});
        events_.warned(SurvivorHintBanner::Hint::Ring);
        nextRing_ += config_.threat.ringInterval;
    }
}

void SurvivorSpawner::SpawnRing(int count)
{
    // 輪の上の点のうち、部屋の中で壁と柱に重ならないところにだけ置く。一部が欠けても、残りで囲む。
    const myEngine::Vector3 center = world_.resources.player_->GetWorldPosition();
    std::uniform_real_distribution<float> turn(0.0f, myEngine::kTwoPi);
    const float start = turn(random_);
    int placed = 0;
    for (int i = 0; i < count; ++i) {
        const float angle = start + myEngine::kTwoPi * static_cast<float>(i) / static_cast<float>(count);
        const myEngine::Vector3 position{center.x + std::cos(angle) * config_.threat.ringRadius,
                                         center.y + std::sin(angle) * config_.threat.ringRadius, 0.0f};
        if (IsInsideSpawnArea(position.x, position.y) && !world_.resources.stage_->IsCollisionWithAnyBlock(position, kSpawnClearance) &&
            SpawnShape("Triangle", position, true)) {
            ++placed;
        }
    }
    if (placed > 0) {
        ++stats_.rings;
        world_.gameplayHud->ShowCallout("包囲", kRingNoticeSeconds);
    }
}

void SurvivorSpawner::UpdateMoveDirection(float dt)
{
    const myEngine::Vector3 position = world_.resources.player_->GetWorldPosition();
    if (hasLastPlayerPosition_) {
        const myEngine::Vector3 step{(position.x - lastPlayerPosition_.x) / dt, (position.y - lastPlayerPosition_.y) / dt, 0.0f};
        // 区画の移りや押し返しの跳びは無視する。0.25秒ほどでならす。
        if (myEngine::Length(step) < kJumpSpeed) {
            const float blend = 1.0f - std::exp(-dt * kVelocityBlend);
            playerVelocity_ = playerVelocity_ + (step - playerVelocity_) * blend;
        }
    }
    lastPlayerPosition_ = position;
    hasLastPlayerPosition_ = true;
}

} // namespace gameplay
