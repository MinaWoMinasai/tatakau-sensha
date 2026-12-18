#include "game/enemy/boss/RivalPilot.h"
#include "AttackController.h"
#include "BulletManager.h"
#include "Calculation.h"
#include "FixedTimestep.h"
#include "Player.h"
#include "game/enemy/boss/BossNavigator.h"
#include "game/weapon/CombatTypes.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace boss {
namespace {
using Phase = RivalBossCombat::Phase;
using Pattern = RivalBossCombat::Pattern;

// 移動。速さは60FPS基準の1フレームあたり、距離はワールド単位。
constexpr float kFightDistance = 18.0f;
constexpr float kReloadDistance = 23.0f;
constexpr float kDistanceRange = 9.0f; // 好みの距離からこれだけ離れると、まっすぐ寄る／下がる
constexpr float kSpeed = 0.15f;
constexpr float kPhaseTwoSpeed = 0.18f;
constexpr float kReloadSpeed = 0.035f;
constexpr float kStrafe = 0.90f;
constexpr float kReloadStrafe = 0.20f;
constexpr float kMoveResponse = 2.5f;
constexpr float kStopResponse = 3.5f;
constexpr float kLookAhead = 3.0f;
constexpr float kRepathSeconds = 0.25f;

// 突進。
constexpr float kCloseDistance = 14.0f;
constexpr float kCloseRadial = -0.55f;
constexpr float kFarRadial = 0.35f;
constexpr float kMinDashDistance = 0.05f;

// 照準と弾。
constexpr float kAimLeadFrames = 12.0f;
constexpr float kThreatMargin = 0.5f;
constexpr float kBulletSpeed = 0.32f;
constexpr float kFanSpeedScale = 0.90f;
constexpr uint32_t kBulletDamage = 9;
constexpr float kBulletPenetration = 3.0f;
constexpr float kMuzzleDistance = 1.9f;
constexpr float kHomingSpacingDeg = 40.0f;
constexpr int kMaxHomingCount = 6;
} // namespace

void RivalPilot::Reset()
{
    combat_.Reset();
    dashDirection_ = {0.0f, 1.0f, 0.0f};
    pathDirection_ = {};
    pathTimer_ = dashDistance_ = 0.0f;
    strafeSign_ = 1.0f;
}

void RivalPilot::FinishDash()
{
    combat_.FinishDash();
    dashDistance_ = 0.0f;
}

RivalPilot::Status RivalPilot::GetStatus() const
{
    Status status{};
    status.phase2 = combat_.IsPhaseTwo();
    status.phase = combat_.GetPhase();
    status.pattern = combat_.GetPattern();
    status.progress = combat_.GetProgress();
    status.ammo = combat_.GetAmmo();
    status.capacity = combat_.GetCapacity();
    status.shotsFired = combat_.GetShotsFired();
    status.dashCount = combat_.GetDashCount();
    status.reloadCount = combat_.GetReloadCount();
    const float angle = combat_.GetAimAngle();
    status.direction = {std::cos(angle), std::sin(angle), 0.0f};
    status.dashDirection = dashDirection_;
    status.dashDistance = dashDistance_;
    return status;
}

bool RivalPilot::Update(const Context& context, myEngine::Vector3& velocity, float& rotation, float deltaTime)
{
    Sight sight{context.player.GetWorldPosition() - context.position, 0.0f};
    sight.toward.z = 0.0f;
    sight.distance = myEngine::Length(sight.toward);
    sight.toward = sight.distance > 0.001f ? sight.toward / sight.distance : myEngine::Vector3{1.0f, 0.0f, 0.0f};
    // Player速度は60FPS基準なので、数フレーム先を照準目標にする。
    // 追尾中は照準を更新し、固定後の角度はRivalBossCombatが保持する。
    const myEngine::Vector3 aim = context.player.GetWorldPosition() + context.player.GetMove() * kAimLeadFrames - context.position;
    const Phase previousPhase = combat_.GetPhase();
    const bool threat = previousPhase == Phase::Reposition && IsThreatened(context);
    const bool visible = context.navigator.CanSee(context.position, context.player.GetWorldPosition());
    const RivalBossCombat::Shot shot = combat_.Step(deltaTime, visible, std::atan2(aim.y, aim.x), context.hpRatio, threat);
    const Phase phase = combat_.GetPhase();
    if (phase == Phase::DashWarning && previousPhase != phase) {
        ChooseDash(context, sight.toward);
    }
    if (phase == Phase::Reposition && previousPhase == Phase::Reload) {
        strafeSign_ = combat_.GetStrafeSign();
    }
    if (phase == Phase::Dash) {
        velocity = DashVelocity(deltaTime);
    } else if (phase == Phase::Reposition || phase == Phase::Tracking || phase == Phase::Reload) {
        velocity += (DesiredVelocity(context, sight, deltaTime) - velocity) * (1.0f - std::exp(-kMoveResponse * deltaTime));
    } else {
        // 照準固定・連射・突進予告中は速度を減衰させる。
        // 予告の起点は現在位置を使う一方、固定済みの照準角は行動状態が保持する。
        velocity = velocity * std::exp(-kStopResponse * deltaTime);
    }
    const bool aiming = phase == Phase::Locked || phase == Phase::Volley || phase == Phase::Tracking;
    rotation = aiming ? combat_.GetAimAngle() : std::atan2(sight.toward.y, sight.toward.x);
    if (shot.fire) {
        Fire(context, shot);
    }
    return shot.fire;
}

bool RivalPilot::IsThreatened(const Context& context) const
{
    const std::vector<Bullet*> bullets = context.bullets.GetBulletPtrs();
    return std::any_of(bullets.begin(), bullets.end(), [&](const Bullet* bullet) {
        if (!bullet || bullet->IsDead() || bullet->GetCollisionAttribute() != kCollisionAttributePlayerBullet) {
            return false;
        }
        const myEngine::Vector3 relative = bullet->GetWorldPosition() - context.position;
        const myEngine::Vector3 speed = bullet->GetMove();
        return RivalBossCombat::IsIncomingThreat(relative.x, relative.y, speed.x, speed.y,
                                                 context.bodyRadius + bullet->GetRadius() + kThreatMargin);
    });
}

void RivalPilot::ChooseDash(const Context& context, const myEngine::Vector3& toward)
{
    const myEngine::Vector3 side{-toward.y * strafeSign_, toward.x * strafeSign_, 0.0f};
    const bool close = myEngine::Length(context.player.GetWorldPosition() - context.position) < kCloseDistance;
    const myEngine::Vector3 radial = toward * (close ? kCloseRadial : kFarRadial);
    const std::array<myEngine::Vector3, 6> candidates{
        myEngine::Normalize(side + radial), myEngine::Normalize(-side + radial), side, -side, -toward, toward};
    dashDirection_ = candidates.front();
    dashDistance_ = 0.0f;
    // 中央と機体幅の左右の線分で通行を確認し、距離を縮めながら突進先を探す。
    // 通る候補がなければ距離0のままとし、突進に入った時点で終了する。
    for (const float scale : {1.0f, 0.70f, 0.40f}) {
        for (const myEngine::Vector3& candidate : candidates) {
            const float distance = combat_.GetDashDistance() * scale;
            if (context.navigator.HasClearRoute(context.position, context.position + candidate * distance)) {
                dashDirection_ = candidate;
                dashDistance_ = distance;
                return;
            }
        }
    }
}

myEngine::Vector3 RivalPilot::DashVelocity(float deltaTime)
{
    if (dashDistance_ <= kMinDashDistance) {
        combat_.FinishDash();
        return {};
    }
    const float frames = (std::max)(0.001f, deltaTime * myEngine::kFixedStepsPerSecond);
    const float speed = (std::min)(combat_.GetDashSpeed(), dashDistance_ / frames);
    dashDistance_ = (std::max)(0.0f, dashDistance_ - speed * frames);
    return dashDirection_ * speed;
}

myEngine::Vector3 RivalPilot::DesiredVelocity(const Context& context, const Sight& sight, float deltaTime)
{
    const bool reloading = combat_.GetPhase() == Phase::Reload;
    const myEngine::Vector3 side{-sight.toward.y * strafeSign_, sight.toward.x * strafeSign_, 0.0f};
    const float desiredDistance = reloading ? kReloadDistance : kFightDistance;
    const float radial = (std::clamp)((sight.distance - desiredDistance) / kDistanceRange, -kStrafe, 1.0f);
    const myEngine::Vector3 desired = myEngine::Normalize(side * (reloading ? kReloadStrafe : kStrafe) + sight.toward * radial);
    const float speed = reloading ? kReloadSpeed : (combat_.IsPhaseTwo() ? kPhaseTwoSpeed : kSpeed);
    return AvoidWalls(context, desired, sight.toward, deltaTime) * speed;
}

myEngine::Vector3 RivalPilot::AvoidWalls(const Context& context, const myEngine::Vector3& desired, const myEngine::Vector3& toward,
                                         float deltaTime)
{
    pathTimer_ -= deltaTime;
    const myEngine::Vector3& position = context.position;
    const myEngine::Vector3 playerPosition = context.player.GetWorldPosition();
    auto isClear = [&](const myEngine::Vector3& direction) {
        return context.navigator.HasClearRoute(position, position + direction * kLookAhead);
    };
    if (!context.navigator.HasClearRoute(position, playerPosition)) {
        if (pathTimer_ <= 0.0f) {
            pathDirection_ = context.navigator.FindPathDirection(position, playerPosition).value_or(myEngine::Vector3{});
            pathTimer_ = kRepathSeconds;
        }
        if (myEngine::Length(pathDirection_) > 0.001f) {
            return pathDirection_;
        }
    }
    if (isClear(desired)) {
        return desired;
    }
    const myEngine::Vector3 along = toward * myEngine::Dot(desired, toward);
    const myEngine::Vector3 mirrored = along - (desired - along);
    if (isClear(mirrored)) {
        strafeSign_ *= -1.0f;
        return mirrored;
    }
    if (isClear(-toward)) {
        return -toward;
    }
    return isClear(toward) ? toward : myEngine::Vector3{};
}

void RivalPilot::Fire(const Context& context, const RivalBossCombat::Shot& shot) const
{
    AttackParam param{};
    param.bulletCount = 1;
    param.randomSpread = false;
    param.bulletSpeed = kBulletSpeed * (shot.pattern == Pattern::FanBurst ? kFanSpeedScale : 1.0f) * bulletShape_.speedScale;
    param.damage = kBulletDamage;
    param.bossBullet = true;
    param.bulletRadius = bulletShape_.radius;
    // 宿敵の弾には専用の最低耐久度を適用する。ふつうの射撃の弾設定とは別経路。
    param.bulletHp = (std::max)(tankspecial::kBossEnemyBulletHp, context.bulletHp);
    param.bulletPenetration = kBulletPenetration;
    param.reflect = param.penetrate = param.canClaimRunResource = false;
    const myEngine::Vector3 base{std::cos(shot.angle), std::sin(shot.angle), 0.0f};
    auto fire = [&](float offsetDeg) {
        const myEngine::Vector3 direction = myEngine::RotateXY(base, offsetDeg);
        context.attack.FireFromMuzzle(context.position + direction * kMuzzleDistance, direction, param, BulletOwner::kEnemy);
    };
    // 誘導弾：遅く、ゆっくり曲がって自機を追い、決めた秒で消える。扇に広げて撃つ。
    if (shot.pattern == Pattern::Homing) {
        const RivalBossCombat::Tuning& tuning = combat_.GetTuning();
        param.bulletSpeed *= tuning.homingSpeed;
        param.homingTarget = &context.player;
        param.homingTurnDeg = tuning.homingTurn;
        param.bulletLifetime = tuning.homingSeconds;
        const int count = (std::clamp)(tuning.homingCount, 1, kMaxHomingCount);
        for (int i = 0; i < count; ++i) {
            fire((static_cast<float>(i) - static_cast<float>(count - 1) * 0.5f) * kHomingSpacingDeg);
        }
        return;
    }
    for (int i = 0; i < RivalBossCombat::ProjectileCount(shot.pattern); ++i) {
        fire(RivalBossCombat::ProjectileOffset(shot.pattern, i, shot.round, combat_.GetCapacity()));
    }
}
} // namespace boss
