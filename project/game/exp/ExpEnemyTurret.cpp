#include "game/exp/ExpEnemyTurret.h"
#include "AttackController.h"
#include "Calculation.h"
#include "Enemy.h"
#include "Player.h"
#include "game/exp/ExpEnemyTerrain.h"
#include <algorithm>

namespace expenemy {
namespace {
constexpr float kWarningSeconds = 0.30f;
constexpr float kMuzzleFlashSeconds = 0.08f;
constexpr float kSpreadDeg = 3.0f;
constexpr float kMuzzleDistance = 1.4f;

struct Target {
    bool found = false;
    myEngine::Vector3 position{};
    BulletOwner bulletOwner = BulletOwner::kEnemy;
};

/// @brief 生存自機を候補にし、ボスへ敵対する場合は距離がさらに短い有効ボスを選ぶ。
Target PickTarget(const Turret::Context& context, const myEngine::Vector3& origin)
{
    Target target;
    float nearest = context.balance.shooterDetectionRadius;
    if (context.player && !context.player->IsDead()) {
        const float distance = myEngine::Length(context.player->GetWorldPosition() - origin);
        if (distance <= nearest) {
            target = {true, context.player->GetWorldPosition(), BulletOwner::kEnemy};
            nearest = distance;
        }
    }
    if (context.boss && context.boss->IsRunEncounterEnabled() && !context.boss->IsDead() &&
        myEngine::Length(context.boss->GetWorldPosition() - origin) < nearest) {
        target = {true, context.boss->GetWorldPosition(), BulletOwner::kExpEnemyHostile};
    }
    return target;
}
} // namespace

bool Turret::Update(const Context& context, const myEngine::Vector3& origin, myEngine::Vector3& aimDirection, float deltaTime)
{
    muzzleFlashTimer_ = (std::max)(0.0f, muzzleFlashTimer_ - deltaTime);
    const Target target = PickTarget(context, origin);
    const bool visible = target.found && HasLineOfSight(context.stage, origin, target.position);
    if (target.found) {
        const myEngine::Vector3 desired = myEngine::Normalize(target.position - origin);
        aimDirection += (desired - aimDirection) * (std::clamp)(context.balance.shooterTurnSpeed * deltaTime, 0.0f, 1.0f);
        if (myEngine::Length(aimDirection) > 0.001f) {
            aimDirection = myEngine::Normalize(aimDirection);
        }
    }

    // 視認中だけ射撃待ちを進める。視認を失ったら予告表示を消し、待ち時間を最低でも予告の長さへ戻す。
    if (!visible) {
        hadVisibleTarget_ = false;
        warningRatio_ = 0.0f;
        cooldown_ = (std::max)(cooldown_, kWarningSeconds);
        return target.found;
    }
    if (!hadVisibleTarget_ && cooldown_ <= 0.0f) {
        cooldown_ = kWarningSeconds;
    }
    hadVisibleTarget_ = true;
    cooldown_ -= deltaTime;
    if (cooldown_ > 0.0f) {
        warningRatio_ = cooldown_ <= kWarningSeconds ? (std::clamp)(1.0f - cooldown_ / kWarningSeconds, 0.0f, 1.0f) : 0.0f;
        return true;
    }
    AttackParam param{};
    param.bulletSpeed = context.balance.shooterBulletSpeed;
    param.bulletCount = 1;
    param.spreadAngleDeg = kSpreadDeg;
    param.randomSpread = true;
    param.damage = context.authored.BulletDamageOr(context.balance.shooterBulletDamage);
    param.canClaimRunResource = false;
    context.attack.FireFromMuzzle(origin + aimDirection * kMuzzleDistance, aimDirection, param, target.bulletOwner);
    cooldown_ = context.balance.shooterFireInterval * context.authored.fireIntervalScale;
    warningRatio_ = 0.0f;
    muzzleFlashTimer_ = kMuzzleFlashSeconds;
    return true;
}

float Turret::GetWarningRatio() const
{
    return (std::clamp)(warningRatio_, 0.0f, 1.0f);
}

float Turret::GetMuzzleFlashRatio() const
{
    return (std::clamp)(muzzleFlashTimer_ / kMuzzleFlashSeconds, 0.0f, 1.0f);
}
} // namespace expenemy
