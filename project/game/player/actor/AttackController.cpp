#include "game/weapon/CombatTypes.h"
#include "AttackController.h"
#include "Calculation.h"
#include <algorithm>
#include <cmath>

namespace {
/// @brief 中心から撃つときに、弾を前へずらす距離。自機とボスは体の外から出し、その他は中心から出す。
float SpawnForwardOffset(BulletOwner owner)
{
    constexpr float kPlayerOffset = 1.5f;
    constexpr float kEnemyOffset = 3.0f;
    return owner == BulletOwner::kPlayer ? kPlayerOffset : owner == BulletOwner::kEnemy ? kEnemyOffset : 0.0f;
}
} // namespace

void AttackController::Fire(const myEngine::Vector3& origin, const myEngine::Vector3& baseDir, const AttackParam& param, BulletOwner owner)
{
    FireInternal(origin, baseDir, param, owner, false);
}

void AttackController::FireFromMuzzle(const myEngine::Vector3& muzzlePosition, const myEngine::Vector3& baseDir, const AttackParam& param,
                                      BulletOwner owner)
{
    FireInternal(muzzlePosition, baseDir, param, owner, true);
}

void AttackController::FireInternal(const myEngine::Vector3& origin, const myEngine::Vector3& baseDir, const AttackParam& param,
                                    BulletOwner owner, bool originIsMuzzle)
{
    assert(bulletManager_);
    // 正規化できない方向や非有限の弾速では弾を作らない。管理先の設定は呼び出し側の前提。
    const float directionLength = myEngine::Length(baseDir);
    if (!std::isfinite(directionLength) || directionLength <= 0.0001f || !std::isfinite(param.bulletSpeed)) {
        return;
    }
    myEngine::Vector3 dirNorm = baseDir / directionLength;

    float halfSpread = param.spreadAngleDeg * 0.5f;

    for (int i = 0; i < param.bulletCount; ++i) {
        // 拡散角は度。均等配置では両端を含め、1発だけなら中心方向、ランダムなら範囲内から選ぶ。
        float angleOffset;
        if (param.randomSpread) {
            angleOffset = myEngine::Rand(-halfSpread, halfSpread);
        } else {
            angleOffset = (param.bulletCount <= 1) ? 0.0f : -halfSpread + (param.spreadAngleDeg / (param.bulletCount - 1)) * i;
        }

        myEngine::Vector3 velocity = param.bulletSpeed * myEngine::RotateXY(dirNorm, angleOffset);

        auto bullet = std::make_unique<Bullet>();

        // 銃口指定はその座標を使う。旧中心指定では所有者別にbaseDirで前へずらす（位置補正は正規化前の方向）。
        const myEngine::Vector3 bulletOrigin = originIsMuzzle ? origin : origin + baseDir * SpawnForwardOffset(owner);

        // 耐久度・貫通力の指定が正でなければ、ダメージから最低1の値を補う。
        bullet->Initialize(bulletOrigin, velocity, param.damage, owner, param.reflect,
                           param.bulletHp > 0.0f ? param.bulletHp : static_cast<float>((std::max)(1u, param.damage)),
                           param.bulletPenetration > 0.0f ? param.bulletPenetration : static_cast<float>((std::max)(1u, param.damage)));

        bullet->SetCanClaimRunResource(param.canClaimRunResource);
        bullet->MarkBossBullet(param.bossBullet);
        if (param.bulletRadius > 0.0f) {
            bullet->SetHitRadius(param.bulletRadius);
        }
        if (param.homingTarget || param.bulletLifetime > 0.0f) {
            bullet->ConfigureHoming(param.homingTarget, param.homingTurnDeg, param.bulletLifetime);
        }
        bullet->ConfigureGrowth(param.maxWallBounces, param.actorPierceCount, param.impactSplitCount, param.impactSplitDamageScale);
        // 射撃強化は自機弾だけに設定する。敵側の基本生成条件は維持する。
        if (owner == kPlayer) {
            bullet->ConfigureShooterAbilities(param.shooterChain, param.shooterMark, param.shooterBoomerang, param.shooterKillBurst,
                                              param.shooterChainPower, param.shooterMarkPower, param.shooterBoomerangPower,
                                              param.shooterKillBurstPower);
            bullet->ConfigureVisualScale(param.bulletVisualScale, param.bulletTrailScale);
            bullet->SetColorOverride({param.bulletColor[0], param.bulletColor[1], param.bulletColor[2], param.bulletColor[3]});
        }
        // 所有権を渡す。ラン弾の上限でAddが拒否すると弾は破棄され、登録の成否はここへ返らない。
        bulletManager_->Add(std::move(bullet));
    }
}
