#include "game/run/autotest/SurvivorEvadingBot.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include "game/run/session/SurvivorHealPickups.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorPickups.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

namespace gameplay {

using namespace survivorrun;

namespace {
constexpr float kThinkSeconds = 0.2f;
constexpr float kAimErrorRadians = 0.07f;
constexpr float kAimTurnPerSecond = 9.0f;
constexpr int kDirections = 16;
// 先読み：始めの向き × 途中で曲がる向き（-60度・まっすぐ・+60度）の道を、この刻みで進めてくらべる。
constexpr float kStepSeconds = 0.2f;
constexpr int kSteps = 12, kTurnStep = 4;
constexpr float kTurnAngle = myEngine::kPi / 3.0f;
// 部屋の端に近いと、逃げ場が減るので避ける。
constexpr float kWallMargin = 15.0f;
constexpr float kWallWeight = 1.6f;
// 敵との間がこれより近い所だけを見る。触れるのは、拾える物より強く嫌う。
constexpr float kDangerGap = 4.0f;
constexpr float kTouchGap = 0.15f;
constexpr float kTouchCost = 12.0f;
constexpr float kShardRange = 11.0f;
constexpr float kShardStrength = 1.2f;
constexpr float kMaxShardGain = 3.5f;
constexpr float kHealRange = 16.0f;
/// @brief HP がこの割合を切ったら回復を拾いに行く。
constexpr float kHealRatio = 0.85f;
/// @brief 画面の端から、これだけ外までを「見えている」とする。
constexpr float kViewMargin = 0.5f;
constexpr float kCloseDistance = 10.0f;
/// @brief 近くに図形がいない（これより遠い）なら、宿敵を狙う。
constexpr float kRivalAimDistance = 4.0f;

/// @brief 2乗ではなく、触れそうな近さだけを強く嫌う。
float Danger(float gap)
{
    const float close = 1.0f / (0.45f + (std::max)(0.0f, gap));
    return close * close;
}
} // namespace

void SurvivorEvadingBot::Drive(float dt)
{
    auto& player = *world_.resources.player_;
    const myEngine::Vector3 self = player.GetWorldPosition();
    think_ -= dt;
    if (think_ <= 0.0f) {
        think_ += kThinkSeconds;
        move_ = nextMove_;
        wantedAim_ = nextAim_;
        Think(self);
    }
    // 照準は、決めた向きへ少しずつ回す。
    const float turn = std::remainder(wantedAim_ - aim_, 2.0f * myEngine::kPi);
    aim_ += (std::clamp)(turn, -kAimTurnPerSecond * dt, kAimTurnPerSecond * dt);
    player.GetControls().SetDemoInput(true, move_, self + myEngine::Vector3{std::cos(aim_) * 8.0f, std::sin(aim_) * 8.0f, 0.0f}, true,
                                      false);
}

bool SurvivorEvadingBot::IsVisible(const myEngine::Vector3& at) const
{
    const myEngine::Vector3 camera = world_.resources.camera->GetTranslate();
    const float halfHeight = arenacamera::HalfViewHeight();
    return std::abs(at.x - camera.x) <= halfHeight * arenacamera::kAspect + kViewMargin &&
           std::abs(at.y - camera.y) <= halfHeight + kViewMargin;
}

float SurvivorEvadingBot::AimAt(const myEngine::Vector3& self, const myEngine::Vector3& at)
{
    return std::atan2(at.y - self.y, at.x - self.x) + std::normal_distribution<float>(0.0f, kAimErrorRadians)(random_);
}

void SurvivorEvadingBot::LookAtEnemies(const myEngine::Vector3& self, View& view)
{
    // 画面に見えている敵だけを見る。速さは、前に見たときからの動きで測る。
    std::unordered_map<uint64_t, myEngine::Vector2> positions;
    for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (!enemy || enemy->IsDead() || enemy->IsRunResource()) {
            continue;
        }
        const myEngine::Vector3 at = enemy->GetWorldPosition();
        positions[enemy->GetCollisionId()] = {at.x, at.y};
        if (!IsVisible(at)) {
            continue;
        }
        Seen item{at.x, at.y, 0.0f, 0.0f, enemy->GetRadius()};
        if (const auto last = positions_.find(enemy->GetCollisionId()); last != positions_.end()) {
            item.vx = (at.x - last->second.x) / kThinkSeconds;
            item.vy = (at.y - last->second.y) / kThinkSeconds;
        }
        view.seen.push_back(item);
        const float distance = std::hypot(at.x - self.x, at.y - self.y) - item.radius;
        view.close += distance < kCloseDistance ? 1 : 0;
        // 近い敵を狙う。進む道をふさぐ敵は、少し近いと見る。
        const float along = ((at.x - self.x) * nextMove_.x + (at.y - self.y) * nextMove_.y) / (std::max)(0.5f, distance + item.radius);
        const float threat = distance * (1.0f - 0.3f * (std::max)(0.0f, along));
        if (threat < view.bestThreat) {
            view.bestThreat = threat;
            nextAim_ = AimAt(self, at);
        }
    }
    positions_ = std::move(positions);
}

void SurvivorEvadingBot::LookAtRival(const myEngine::Vector3& self, View& view)
{
    const auto& rival = world_.resources.enemy_;
    if (!rival_.IsActive() || !rival || rival->IsDead()) {
        rivalSeen_ = false;
        return;
    }
    const myEngine::Vector3 at = rival->GetWorldPosition();
    Seen item{at.x, at.y, 0.0f, 0.0f, rival->GetRadius()};
    if (rivalSeen_) {
        item.vx = (at.x - rivalLast_.x) / kThinkSeconds;
        item.vy = (at.y - rivalLast_.y) / kThinkSeconds;
    }
    rivalLast_ = {at.x, at.y};
    rivalSeen_ = true;
    if (IsVisible(at)) {
        view.seen.push_back(item);
        if (view.bestThreat > kRivalAimDistance || aimAtRival_) {
            nextAim_ = AimAt(self, at);
        }
    }
    for (const Bullet* bullet : world_.resources.bulletManager_->GetBulletPtrs()) {
        if (!bullet || bullet->IsDead() || bullet->GetOwner() != kEnemy || !IsVisible(bullet->GetWorldPosition())) {
            continue;
        }
        const myEngine::Vector3 place = bullet->GetWorldPosition();
        const myEngine::Vector3 velocity = bullet->GetMove() * myEngine::kFixedStepsPerSecond;
        view.seen.push_back({place.x, place.y, velocity.x, velocity.y, bullet->GetRadius(), true});
    }
}

void SurvivorEvadingBot::LookAtPickups(const myEngine::Vector3& self, View& view) const
{
    const auto& player = *world_.resources.player_;
    view.hpRatio = static_cast<float>(player.GetHp()) / static_cast<float>((std::max)(1, player.GetMaxHp()));
    for (const myEngine::Vector3& shard : pickups_.GetPositions()) {
        if (std::hypot(shard.x - self.x, shard.y - self.y) < kShardRange) {
            view.shards.push_back(shard);
        }
    }
    if (myEngine::Vector3 heal{}; view.hpRatio < kHealRatio && heals_.FindNearest(self, kHealRange, heal)) {
        view.heal = heal;
    }
}

float SurvivorEvadingBot::PickupGain(const myEngine::Vector3& self, const View& view, float x, float y) const
{
    // 近くの欠片ほど拾いに行く。回復は、HP が減っているほど強く。
    const float reach = config_.heroes.walkSpeed * kStepSeconds * kSteps;
    const auto pull = [&](const myEngine::Vector3& goal, float range, float strength) {
        const float now = std::hypot(goal.x - self.x, goal.y - self.y);
        const float next = std::hypot(goal.x - x, goal.y - y);
        return (now - next) / reach * strength * (1.0f - now / range);
    };
    float gain = 0.0f;
    for (const myEngine::Vector3& shard : view.shards) {
        gain += pull(shard, kShardRange, kShardStrength);
    }
    gain = (std::min)(kMaxShardGain, gain);
    return view.heal ? gain + pull(*view.heal, kHealRange, 8.0f + 10.0f * (1.0f - view.hpRatio)) : gain;
}

float SurvivorEvadingBot::PathCost(const myEngine::Vector3& self, const View& view, const myEngine::Vector2& direction, float turn) const
{
    const float radius = world_.resources.player_->GetRadius();
    const float speed = config_.heroes.walkSpeed;
    std::vector<Seen> moved = view.seen;
    float x = self.x, y = self.y, total = 0.0f;
    for (int step = 0; step < kSteps; ++step) {
        // 初めの1刻みは、前に決めた向きのまま進む（人の遅れ）。
        myEngine::Vector2 d = step == 0 ? nextMove_ : direction;
        if (step >= kTurnStep) {
            d = {direction.x * std::cos(turn) - direction.y * std::sin(turn), direction.x * std::sin(turn) + direction.y * std::cos(turn)};
        }
        x = (std::clamp)(x + d.x * speed * kStepSeconds, kSpawnMinX, kSpawnMaxX);
        y = (std::clamp)(y + d.y * speed * kStepSeconds, kSpawnMinY, kSpawnMaxY);
        const float weight = 1.0f - 0.06f * static_cast<float>(step);
        for (Seen& e : moved) {
            // 寄ってくる敵は、道の上の自機を追ってくると考える。
            const float dx = x - e.x, dy = y - e.y;
            const float distance = (std::max)(0.01f, std::hypot(dx, dy));
            const float v = std::hypot(e.vx, e.vy);
            const bool chasing = !e.straight && e.vx * dx + e.vy * dy > 0.4f * v * distance;
            e.x += (chasing ? dx / distance * v : e.vx) * kStepSeconds;
            e.y += (chasing ? dy / distance * v : e.vy) * kStepSeconds;
            if (const float gap = distance - e.radius - radius; gap < kDangerGap) {
                total += weight * (Danger(gap) + (gap < kTouchGap ? kTouchCost : 0.0f));
            }
        }
        // 縦と横を別に足す（隅は、行き止まりなので、いちばん嫌う）。
        for (const float wall : {(std::min)(x - kSpawnMinX, kSpawnMaxX - x), (std::min)(y - kSpawnMinY, kSpawnMaxY - y)}) {
            const float in = (std::max)(0.0f, kWallMargin - wall) / kWallMargin;
            total += kWallWeight * in * in;
        }
    }
    total -= PickupGain(self, view, x, y);
    // 急な切り返しを、少しだけ嫌う。
    return total + 0.4f * (1.0f - (direction.x * nextMove_.x + direction.y * nextMove_.y));
}

myEngine::Vector2 SurvivorEvadingBot::ChooseMove(const myEngine::Vector3& self, const View& view) const
{
    myEngine::Vector2 bestMove{};
    float best = PathCost(self, view, bestMove, 0.0f) + 0.5f;
    for (int i = 0; i < kDirections; ++i) {
        const float angle = 2.0f * myEngine::kPi * static_cast<float>(i) / kDirections;
        const myEngine::Vector2 direction{std::cos(angle), std::sin(angle)};
        for (const float turn : {0.0f, -kTurnAngle, kTurnAngle}) {
            if (const float value = PathCost(self, view, direction, turn); value < best) {
                best = value;
                bestMove = direction;
            }
        }
    }
    return bestMove;
}

void SurvivorEvadingBot::Think(const myEngine::Vector3& self)
{
    View view;
    LookAtEnemies(self, view);
    LookAtRival(self, view);
    LookAtPickups(self, view);
    nextMove_ = ChooseMove(self, view);
    // Q：満タンで、近くに敵が8体以上いるか、HP が半分を切って囲まれかけているときに使う。
    if (hero_.IsUltimateFull() && (view.close >= 8 || (view.hpRatio < 0.5f && view.close >= 4))) {
        options_.ultimatePress = true;
    }
}

} // namespace gameplay
