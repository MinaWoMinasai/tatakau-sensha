#include "game/exp/role/GunRole.h"
#include "AttackController.h"
#include "Calculation.h"
#include "ExpEnemy.h"
#include "ExpEnemyTypes.h"
#include "Stage.h"
#include "game/exp/ExpEnemyTerrain.h"
#include "game/exp/role/ExpEnemyRolePainter.h"
#include <algorithm>
#include <cmath>

namespace expenemy {
namespace {
constexpr float kFirstShotDelay = 0.55f;

// 短いダッシュ。
constexpr float kFirstDashDelay = 2.3f;
constexpr float kDashDistance = 4.2f;
constexpr float kDashSeconds = 0.18f;
constexpr float kDashSpeed = 21.0f;
constexpr float kDashClearance = 0.9f;
constexpr float kDashInterval = 2.8f;
constexpr float kInterruptedDashDelay = 0.65f;
constexpr float kSniperDashDistance = 15.0f;
constexpr float kFlankerRetreatDistance = 8.0f;

// 距離が「好みの距離 ± kDistanceMargin」にある間は横へ回る。
constexpr float kDistanceMargin = 2.5f;
constexpr float kRecoveryMobility = 0.25f;
constexpr float kBulletDamageScale = 0.7f;
constexpr float kMuzzleDistance = 1.35f;
constexpr float kMuzzleClearDistance = 1.25f;
constexpr float kMuzzleFlashSeconds = 0.12f;

constexpr int kMaxSides = 6;

int BodySides(ExpEnemyType type)
{
    switch (type) {
    case ExpEnemyType::Flanker:
        return 3;
    case ExpEnemyType::Skirmisher:
        return 4;
    case ExpEnemyType::Suppressor:
        return 5;
    default:
        return kMaxSides;
    }
}

/// @brief 拡散して撃つ種類の、予告線を左右へ開く割合。
float TelegraphFan(ExpEnemyType type)
{
    return type == ExpEnemyType::Flanker ? 0.46f : type == ExpEnemyType::Suppressor ? 0.27f : 0.0f;
}
} // namespace

GunRole::GunRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition)
    : Role(type, spawnPosition), params_(GetExpEnemyGunRole(type)), dashCooldown_(kFirstDashDelay + GetStagger())
{
    ReloadMagazine(0, 0.0f);
}

void GunRole::ReloadMagazine(int rounds, float reloadSeconds)
{
    ExpEnemyMagazineCycle::Timing timing = params_.timing;
    if (rounds > 0) {
        timing.rounds = rounds;
    }
    if (reloadSeconds > 0) {
        timing.reload = reloadSeconds;
    }
    magazine_.Reset(timing, kFirstShotDelay + GetStagger());
}

bool GunRole::IsAimLocked() const
{
    return magazine_.IsAimLocked();
}

bool GunRole::IsRecovering() const
{
    return magazine_.IsReloading();
}

bool GunRole::IsDashing() const
{
    return dashTimer_ > 0;
}

bool GunRole::IsManeuvering() const
{
    return dashWarningTimer_ > 0 || dashTimer_ > 0;
}

bool GunRole::CanTurn() const
{
    return !IsAimLocked() && !IsManeuvering();
}

void GunRole::Interrupt()
{
    // 弾倉の周期・残弾は保持し、衝撃だけで再装填や即時射撃は行わない。
    dashTimer_ = dashWarningTimer_ = 0.0f;
    dashCooldown_ = (std::max)(dashCooldown_, kInterruptedDashDelay);
}

void GunRole::Act(const Context& context)
{
    dashCooldown_ -= context.deltaTime;
    muzzleFlashTimer_ = (std::max)(0.0f, muzzleFlashTimer_ - context.deltaTime);
    TryStartDash(context);
    const bool maneuvering = IsManeuvering();
    AdvanceDash(context);
    magazine_.SetIntervalScale(context.authored.fireIntervalScale);
    // 発射通知時には周期側の残弾は既に消費されている。
    const bool shot = !maneuvering && magazine_.Advance(context.deltaTime, context.visible && context.distance <= params_.range);
    if (!maneuvering && context.hasTarget && !magazine_.IsAimLocked()) {
        KeepDistance(context);
    }
    context.body.SetDamage(magazine_.IsReloading() ? 0u : context.authored.ContactDamageOr(context.balance.shooterContactDamage));
    if (shot) {
        Fire(context);
    }
}

void GunRole::TryStartDash(const Context& context)
{
    // ダッシュは弾の到来予測ではなく、周期・距離・射線・移動先の地形で開始を決める。
    const bool sniper = GetType() == ExpEnemyType::Sniper;
    if (!context.hasTarget || !context.visible || !params_.canDash || magazine_.GetPhase() != ExpEnemyCombatPhase::Cooldown ||
        dashCooldown_ > 0 || IsManeuvering() || (sniper && context.distance >= kSniperDashDistance)) {
        return;
    }
    if (sniper) {
        dashDirection_ = context.targetDirection * -1.0f;
    } else if (GetType() == ExpEnemyType::Flanker) {
        const float forward = context.distance > kFlankerRetreatDistance ? 1.0f : -0.65f;
        dashDirection_ = myEngine::Normalize(context.targetDirection * forward + context.tangent * 0.60f);
    } else {
        dashDirection_ = context.tangent;
    }
    const myEngine::Vector3 clipped = ClipRay(context.stage, context.origin, dashDirection_, kDashDistance);
    if (!context.stage.IsCollisionWithAnyBlock(context.origin + dashDirection_ * kDashDistance, kDashClearance) &&
        myEngine::Length(clipped - context.origin) >= kDashDistance - 0.1f) {
        dashWarningTimer_ = kDashSeconds;
    }
    dashCooldown_ = kDashInterval + GetStagger();
}

void GunRole::AdvanceDash(const Context& context)
{
    if (dashWarningTimer_ > 0) {
        dashWarningTimer_ = (std::max)(0.0f, dashWarningTimer_ - context.deltaTime);
        if (dashWarningTimer_ <= 0) {
            dashTimer_ = kDashSeconds;
        }
    } else if (dashTimer_ > 0) {
        const float stepTime = (std::min)(context.deltaTime, dashTimer_);
        const bool blocked = context.body.MoveInTerrain(context.stage, dashDirection_ * (kDashSpeed * stepTime));
        dashTimer_ = blocked ? 0.0f : (std::max)(0.0f, dashTimer_ - context.deltaTime);
    }
}

void GunRole::KeepDistance(const Context& context)
{
    const auto phase = magazine_.GetPhase();
    const float mobility = phase == ExpEnemyCombatPhase::Recovery   ? kRecoveryMobility
                           : phase == ExpEnemyCombatPhase::Tracking ? params_.trackingMobility
                                                                    : 1.0f;
    const float speed = params_.moveSpeed * mobility;
    if (!context.visible || context.distance > params_.preferredDistance + kDistanceMargin) {
        Navigate(context, context.targetDirection + context.tangent * 0.22f, speed, true);
    } else if (context.distance < params_.preferredDistance - kDistanceMargin) {
        Navigate(context, context.targetDirection * -0.85f + context.tangent * 0.65f, speed, false);
    } else {
        Navigate(context, context.tangent, speed * params_.strafeScale, false);
    }
}

void GunRole::Fire(const Context& context)
{
    const myEngine::Vector3 origin = context.body.GetWorldPosition();
    const myEngine::Vector3 muzzle = ClipRay(context.stage, origin, context.aimDirection, kMuzzleDistance);
    // 銃口までの地形検査に通った場合だけ発射する。塞がれても消費済み残弾は戻さない。
    if (myEngine::Length(muzzle - origin) < kMuzzleClearDistance) {
        return;
    }
    const uint32_t baseDamage = context.authored.BulletDamageOr(context.balance.shooterBulletDamage);
    AttackParam param{};
    param.bulletSpeed = context.balance.shooterBulletSpeed * params_.bulletSpeedScale;
    param.bulletCount = params_.bulletCount;
    param.spreadAngleDeg = params_.spreadAngleDeg;
    param.randomSpread = false;
    param.damage = (std::max)(1u, static_cast<uint32_t>(std::lround(static_cast<float>(baseDamage) * kBulletDamageScale)));
    param.bulletHp = params_.bulletHp;
    param.bulletPenetration = 1.0f;
    param.canClaimRunResource = false;
    context.attack.FireFromMuzzle(muzzle, context.aimDirection, param, BulletOwner::kEnemy);
    muzzleFlashTimer_ = kMuzzleFlashSeconds;
}

void GunRole::UpdateTelegraph(const Context& context)
{
    const myEngine::Vector3 origin = context.body.GetWorldPosition();
    telegraphLength_ = myEngine::Length(ClipRay(context.stage, origin, context.aimDirection, params_.telegraphLength) - origin);
}

void GunRole::Draw(const RolePainter& painter) const
{
    const myEngine::Vector3& center = painter.Center();
    const myEngine::Vector3& forward = painter.Forward();
    const myEngine::Vector3& side = painter.Side();
    const float pulse = 1.0f + magazine_.GetWarningRatio() * kTelegraphBodyPulse;
    const int sides = BodySides(GetType());
    myEngine::Vector3 bodyPoints[kMaxSides]{};
    for (int i = 0; i < sides; ++i) {
        const float a = static_cast<float>(i) * 2 * myEngine::kPi / static_cast<float>(sides);
        bodyPoints[i] = center + (side * std::cos(a) + forward * std::sin(a)) * (0.82f * pulse);
    }
    painter.Body(bodyPoints, static_cast<uint32_t>(sides), painter.Color());
    if (painter.IsFillOnly()) {
        return;
    }
    const float width = painter.Width();
    painter.Contour(center + side * 0.20f, center + forward * 1.35f + side * 0.12f, width, painter.Color());
    painter.Contour(center - side * 0.20f, center + forward * 1.35f - side * 0.12f, width, painter.Color());
    painter.Contour(center - side * 0.36f, center + side * 0.36f, width, painter.Color());
    DrawAmmo(painter);
    DrawTelegraph(painter);
    if (IsRecovering()) {
        DrawReload(painter);
    }
    if (IsManeuvering()) {
        DrawDash(painter);
    }
    if (muzzleFlashTimer_ > 0.0f) {
        DrawMuzzleFlash(painter);
    }
}

void GunRole::DrawAmmo(const RolePainter& painter) const
{
    // 後部の短い目盛りで弾倉の容量と残弾を表示する。
    const int capacity = magazine_.GetCapacity();
    for (int i = 0; i < capacity; ++i) {
        const float offset = (static_cast<float>(i) - static_cast<float>(capacity - 1) * 0.5f) * 0.25f;
        const myEngine::Vector3 tick = painter.Center() - painter.Forward() * 1.15f + painter.Side() * offset;
        painter.Line(tick, tick - painter.Forward() * 0.24f, painter.Width() * 0.8f,
                     i < magazine_.GetAmmo() ? myEngine::Vector4{1.6f, 1.5f, 0.6f, 0.95f} : myEngine::Vector4{0.14f, 0.18f, 0.22f, 0.5f});
    }
}

void GunRole::DrawTelegraph(const RolePainter& painter) const
{
    const auto phase = magazine_.GetPhase();
    if (phase != ExpEnemyCombatPhase::Tracking && phase != ExpEnemyCombatPhase::Locked) {
        return;
    }
    const bool locked = phase == ExpEnemyCombatPhase::Locked;
    const myEngine::Vector3& center = painter.Center();
    const myEngine::Vector3& forward = painter.Forward();
    const myEngine::Vector3& side = painter.Side();
    const float width = painter.Width();
    const float start = (std::min)(kTelegraphStart, telegraphLength_);
    if (GetType() == ExpEnemyType::Sniper) {
        const myEngine::Vector4 warning = TelegraphColor(locked, {1.8f, 0.20f, 0.62f, 0.52f});
        for (float t = start; t < telegraphLength_; t += locked ? 1.6f : 2.0f) {
            painter.Line(center + forward * t, center + forward * (std::min)(telegraphLength_, t + (locked ? 1.30f : 0.85f)),
                         locked ? width * 0.85f : width * 0.60f, warning);
        }
        DrawTelegraphStop(painter, telegraphLength_, warning);
        return;
    }
    // 予告線は種類ごとに短く切り、拡散射撃では左右の線を加える。
    const myEngine::Vector4 warning = TelegraphColor(locked, kTrackingColor);
    const float reach = (std::min)(telegraphLength_, GetType() == ExpEnemyType::Skirmisher ? 3.5f : 6.0f);
    const float fan = TelegraphFan(GetType());
    painter.Line(center + forward * start, center + forward * reach + side * (reach * fan), width * 0.75f, warning);
    if (fan > 0) {
        painter.Line(center + forward * start, center + forward * reach - side * (reach * fan), width * 0.75f, warning);
    }
}

void GunRole::DrawReload(const RolePainter& painter) const
{
    DrawRecoveryBars(painter, 1.0f - magazine_.GetReloadProgress());
    const RolePainter::Camera& camera = painter.GetCamera();
    const myEngine::Vector3 start = painter.Center() - camera.up * 1.5f - camera.right * 0.9f;
    painter.Line(start, start + camera.right * 1.8f, painter.Width() * 0.7f, {0.12f, 0.3f, 0.4f, 0.6f});
    painter.Line(start, start + camera.right * (1.8f * magazine_.GetReloadProgress()), painter.Width() * 1.5f, kRecoveryColor);
}

void GunRole::DrawDash(const RolePainter& painter) const
{
    const myEngine::Vector3& center = painter.Center();
    const myEngine::Vector3 dashSide{-dashDirection_.y, dashDirection_.x, 0};
    const myEngine::Vector4 color{0.4f, 1.6f, 2.0f, 0.75f};
    for (int i = 1; i <= 2; ++i) {
        const myEngine::Vector3 marker = center + dashDirection_ * (static_cast<float>(i) * 1.5f);
        painter.Line(marker - dashDirection_ * 0.45f + dashSide * 0.35f, marker, painter.Width(), color);
        painter.Line(marker - dashDirection_ * 0.45f - dashSide * 0.35f, marker, painter.Width(), color);
    }
    if (dashTimer_ > 0) {
        const myEngine::Vector3 tail = dashDirection_ * 2.2f;
        painter.Line(center + dashSide * 0.5f, center + dashSide * 0.5f - tail, painter.Width() * 1.5f, color);
        painter.Line(center - dashSide * 0.5f, center - dashSide * 0.5f - tail, painter.Width() * 1.5f, color);
    }
}

void GunRole::DrawMuzzleFlash(const RolePainter& painter) const
{
    const myEngine::Vector3 muzzle = painter.Center() + painter.Forward() * 1.45f;
    const myEngine::Vector4 flash{2.4f, 1.6f, 0.9f, 1.0f};
    painter.Line(muzzle - painter.Side() * 0.35f, muzzle + painter.Side() * 0.35f, painter.Width() * 1.5f, flash);
    painter.Line(muzzle - painter.Forward() * 0.28f, muzzle + painter.Forward() * 0.28f, painter.Width() * 1.5f, flash);
}
} // namespace expenemy
