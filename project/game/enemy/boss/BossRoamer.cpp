#include "game/enemy/boss/BossRoamer.h"
#include "BulletManager.h"
#include "Calculation.h"
#include "EnemyManager.h"
#include "FixedTimestep.h"
#include "Player.h"
#include "game/enemy/boss/BossGrowth.h"
#include "game/enemy/boss/BossNavigator.h"
#include <algorithm>
#include <cmath>

namespace boss {
namespace {
// 速さは60FPS基準の1フレームあたり、距離はワールド単位。
constexpr float kFreeSpeed = 0.06f;
constexpr float kPathSpeed = 0.10f;
constexpr float kPathWeight = 1.7f;
constexpr float kMoveBlend = 0.22f;
constexpr float kWanderScale = 0.25f;
constexpr float kWanderSeconds = 3.0f;
constexpr float kEvadeScale = 0.35f;
constexpr float kEvadePower = 0.2f;
constexpr float kEvadeRadius = 10.0f;
constexpr float kPathNoise = 0.22f;
constexpr float kFreeNoise = 0.12f;
constexpr float kHesitationChance = 0.18f;
constexpr float kHesitationSpeedScale = 0.35f;
constexpr float kPathResponse = 0.10f;
constexpr float kFreeResponse = 0.16f;

// 気分の切り替え。
constexpr float kBulletDangerDistance = 8.0f;
constexpr float kWanderDistance = 25.0f;
constexpr float kAttackDistance = 10.0f;

/// @brief 寄る・避ける・さまようの強さ。
struct Mood {
    float attack;
    float evade;
    float wander;
};
constexpr Mood kAttackMood{1.0f, 0.9f, 0.1f};
constexpr Mood kWanderMood{0.3f, 1.2f, 0.5f};
constexpr Mood kEvadeMood{0.1f, 3.0f, 0.3f};

/// @brief 弾が近ければ避け、そうでなければ自機との距離で選ぶ。
const Mood& ChooseMood(const Roamer::Context& context)
{
    // 敵弾属性だけを除く。接近速度や死亡は検査しない。
    for (const Bullet* bullet : context.bullets.GetBulletPtrs()) {
        if (bullet->GetCollisionAttribute() != kCollisionAttributeEnemyBullet &&
            myEngine::Length(bullet->GetWorldPosition() - context.position) < kBulletDangerDistance) {
            return kEvadeMood;
        }
    }
    const float distance = myEngine::Length(context.player.GetWorldPosition() - context.position);
    return distance > kWanderDistance ? kWanderMood : distance > kAttackDistance ? kAttackMood : kEvadeMood;
}

/// @brief 近くの弾から離れる向き。近いほど強い。
myEngine::Vector3 EvadeBullets(const Roamer::Context& context)
{
    myEngine::Vector3 evade(0, 0, 0);
    for (const Bullet* bullet : context.bullets.GetBulletPtrs()) {
        if (bullet->GetCollisionAttribute() == kCollisionAttributeEnemyBullet) {
            continue;
        }
        myEngine::Vector3 toBullet = bullet->GetWorldPosition() - context.position;
        const float distance = myEngine::Length(toBullet);
        if (distance < kEvadeRadius) {
            toBullet *= -1.0f;
            evade += myEngine::Normalize(toBullet) * ((kEvadeRadius - distance) / kEvadeRadius) * kEvadePower;
        }
    }
    return evade;
}

myEngine::Vector3 RandomDirection()
{
    return myEngine::Rand(myEngine::Vector3(-0.2f, -0.2f, 0.0f), myEngine::Vector3(0.2f, 0.2f, 0.5f));
}

/// @brief ラジアン角を-π～πの範囲へ折り返す。両端はそのまま含む。
float NormalizeAngle(float angle)
{
    while (angle > myEngine::kPi) {
        angle -= myEngine::kTwoPi;
    }
    while (angle < -myEngine::kPi) {
        angle += myEngine::kTwoPi;
    }
    return angle;
}

/// @brief toTarget の向きへ回す。180度の旋回に halfTurnSeconds 秒かかる速さまで。
float TurnToward(float rotation, const myEngine::Vector3& toTarget, float halfTurnSeconds, float deltaTime)
{
    if (myEngine::Length(toTarget) < 0.001f) {
        return rotation;
    }
    const float difference = NormalizeAngle(std::atan2(toTarget.y, toTarget.x) - rotation);
    const float maxStep = myEngine::kPi * (deltaTime / halfTurnSeconds);
    return NormalizeAngle(rotation + (std::clamp)(difference, -maxStep, maxStep));
}
} // namespace

void Roamer::Update(const Context& context, myEngine::Vector3& velocity, float& rotation, float deltaTime)
{
    const Mood& mood = ChooseMood(context);
    target_ = ChooseTarget(context);
    myEngine::Vector3 toTarget = target_ - context.position;
    toTarget.z = 0.0f;
    const std::optional<myEngine::Vector3> path = context.navigator.FindPathDirection(context.position, target_);
    myEngine::Vector3 approach{};
    if (path) {
        approach = *path * kPathWeight;
        wander_ = {};
    } else {
        approach = myEngine::Length(toTarget) > 0.001f ? myEngine::Normalize(toTarget) * mood.attack : myEngine::Vector3{};
        wanderTimer_ -= deltaTime;
        if (wanderTimer_ <= 0.0f) {
            wander_ = RandomDirection() * mood.wander * kWanderScale;
            wanderTimer_ = kWanderSeconds;
        }
    }
    myEngine::Vector3 direction = approach + EvadeBullets(context) * mood.evade * kEvadeScale + wander_;
    direction = myEngine::Length(direction) > 0.0001f ? myEngine::Normalize(direction) : myEngine::Vector3{};
    direction.z = 0.0f;
    direction = Steer(direction, path.has_value(), deltaTime);
    rotation = TurnToward(rotation, toTarget, context.growth.aimTurnHalfSeconds, deltaTime);
    const myEngine::Vector3 targetVelocity = direction * (path ? kPathSpeed : kFreeSpeed);
    velocity += (targetVelocity - velocity) * kMoveBlend * (deltaTime * myEngine::kFixedStepsPerSecond);
}

myEngine::Vector3 Roamer::ChooseTarget(const Context& context)
{
    const myEngine::Vector3 playerPosition = context.player.GetWorldPosition();
    if (!context.growth.CanHunt() || !context.prey) {
        hunting_ = false;
        return playerPosition;
    }
    // 自機が離れたら獲物を追い始め、近づかれたら自機へ戻る。
    const float playerDistance = myEngine::Length(playerPosition - context.position);
    if (hunting_) {
        hunting_ = playerDistance > context.growth.levelingExitPlayerDistance;
    } else {
        hunting_ = playerDistance >= context.growth.levelingEnterPlayerDistance;
    }
    if (!hunting_) {
        return playerPosition;
    }
    const ExpEnemy* prey = context.prey->FindNearestEnemy(context.position, context.growth.levelingSearchRadius);
    if (!prey) {
        hunting_ = false;
        return playerPosition;
    }
    return prey->GetWorldPosition();
}

myEngine::Vector3 Roamer::Steer(const myEngine::Vector3& desired, bool usingPath, float deltaTime)
{
    if (myEngine::Length(desired) < 0.001f) {
        return desired;
    }
    noiseTimer_ -= deltaTime;
    if (noiseTimer_ <= 0.0f) {
        const myEngine::Vector3 side = {-desired.y, desired.x, 0.0f};
        const float strength = usingPath ? kPathNoise : kFreeNoise;
        noise_ = side * myEngine::Rand(-strength, strength);
        noiseTimer_ = myEngine::Rand(0.25f, 0.75f);
    }
    hesitationCooldown_ -= deltaTime;
    if (hesitationCooldown_ <= 0.0f && usingPath && myEngine::Rand(0.0f, 1.0f) < kHesitationChance) {
        hesitationTimer_ = myEngine::Rand(0.08f, 0.18f);
        hesitationCooldown_ = myEngine::Rand(1.2f, 2.6f);
    }
    const myEngine::Vector3 target = myEngine::NormalizeOr(desired + noise_, desired + noise_, 0.001f);
    const float response = usingPath ? kPathResponse : kFreeResponse;
    steering_ += (target - steering_) * response * (deltaTime * myEngine::kFixedStepsPerSecond);
    steering_ = myEngine::NormalizeOr(steering_, target, 0.001f);
    if (hesitationTimer_ > 0.0f) {
        hesitationTimer_ -= deltaTime;
        return steering_ * kHesitationSpeedScale;
    }
    return steering_;
}
} // namespace boss
