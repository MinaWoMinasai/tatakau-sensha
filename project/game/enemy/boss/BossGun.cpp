#include "game/enemy/boss/BossGun.h"
#include "AttackController.h"
#include "Calculation.h"
#include <algorithm>

namespace boss {
namespace {
constexpr int kRingMinBullets = 8;
constexpr float kFullCircleDeg = 360.0f;
constexpr float kSniperSpeedScale = 1.7f;
constexpr float kAlternatingSpreadScale = 0.35f;
constexpr float kAlternatingMinSpreadDeg = 8.0f;
constexpr float kAlternatingTurnDeg = 18.0f;
constexpr float kMinCooldown = 0.05f;
} // namespace

AttackConfig AttackConfig::Clamped() const
{
    AttackConfig result = *this;
    result.bulletSpeed = (std::max)(0.01f, bulletSpeed);
    result.bulletCount = (std::max)(1, bulletCount);
    result.spreadAngleDeg = pattern == Pattern::Ring ? kFullCircleDeg : (std::clamp)(spreadAngleDeg, 0.0f, 180.0f);
    result.cooldown = (std::max)(kMinCooldown, cooldown);
    result.bulletHp = (std::max)(0.0f, bulletHp);
    result.bulletPenetration = (std::max)(0.0f, bulletPenetration);
    return result;
}

void Gun::SetConfig(const AttackConfig& config)
{
    config_ = config.Clamped();
}

void Gun::Reset()
{
    timer_ = config_.cooldown;
    alternatingIndex_ = 0;
}

bool Gun::Advance(bool targetVisible, float deltaTime)
{
    if (!targetVisible) {
        if (timer_ < config_.cooldown) {
            timer_ += deltaTime;
        }
        return false;
    }
    timer_ -= deltaTime;
    if (timer_ > 0.0f) {
        return false;
    }
    timer_ = config_.cooldown;
    return true;
}

void Gun::Fire(AttackController& attack, const myEngine::Vector3& origin, const myEngine::Vector3& direction)
{
    AttackParam param{};
    param.bulletSpeed = config_.bulletSpeed;
    param.bulletCount = config_.bulletCount;
    param.spreadAngleDeg = config_.spreadAngleDeg;
    param.randomSpread = config_.randomSpread;
    param.reflect = false;
    param.penetrate = false;
    param.cooldown = config_.cooldown;
    param.damage = config_.damage;
    param.bulletHp = config_.bulletHp;
    param.bulletPenetration = config_.bulletPenetration;

    myEngine::Vector3 aim = direction;
    switch (config_.pattern) {
    case AttackConfig::Pattern::Ring:
        param.bulletCount = (std::max)(kRingMinBullets, config_.bulletCount);
        param.spreadAngleDeg = kFullCircleDeg;
        param.randomSpread = false;
        break;
    case AttackConfig::Pattern::Sniper:
        param.bulletCount = 1;
        param.bulletSpeed = config_.bulletSpeed * kSniperSpeedScale;
        param.spreadAngleDeg = 0.0f;
        param.randomSpread = false;
        break;
    case AttackConfig::Pattern::Alternating:
        param.spreadAngleDeg = (std::max)(kAlternatingMinSpreadDeg, config_.spreadAngleDeg * kAlternatingSpreadScale);
        param.randomSpread = false;
        aim = myEngine::RotateXY(aim, (alternatingIndex_ % 2 == 0) ? -kAlternatingTurnDeg : kAlternatingTurnDeg);
        ++alternatingIndex_;
        break;
    case AttackConfig::Pattern::Spread:
    default:
        break;
    }
    attack.Fire(origin, aim, param, BulletOwner::kEnemy);
}
} // namespace boss
