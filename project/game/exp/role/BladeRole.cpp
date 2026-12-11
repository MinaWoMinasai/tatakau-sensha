#include "game/exp/role/BladeRole.h"
#include "ExpEnemy.h"
#include "ParticleManager.h"
#include "Player.h"
#include "game/exp/role/ExpEnemyRolePainter.h"
#include <cmath>

namespace expenemy {
namespace {
constexpr float kFirstDelay = 0.35f;
constexpr float kStartMargin = 0.45f;
constexpr float kKeepDistance = 2.8f;
constexpr float kMoveSpeed = 6.2f;
constexpr float kDamageScale = 1.5f;
constexpr uint32_t kDefaultDamage = 27;
constexpr float kInvincibleSeconds = 0.55f;
} // namespace

BladeRole::BladeRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition) : Role(type, spawnPosition)
{
    cycle_.Reset(kFirstDelay + GetStagger());
}

bool BladeRole::IsAimLocked() const
{
    return cycle_.IsCommitted();
}

bool BladeRole::IsRecovering() const
{
    return cycle_.GetPhase() == ExpEnemyCombatPhase::Recovery;
}

bool BladeRole::IsBraced() const
{
    return cycle_.GetPhase() != ExpEnemyCombatPhase::Cooldown;
}

void BladeRole::Act(const Context& context)
{
    cycle_.SetIntervalScale(context.authored.fireIntervalScale);
    cycle_.Advance(context.deltaTime, context.visible && context.distance <= expguard::kBladeReach + kStartMargin);
    if (context.hasTarget && cycle_.GetPhase() == ExpEnemyCombatPhase::Cooldown && context.distance > kKeepDistance) {
        Navigate(context, context.targetDirection + context.tangent * 0.08f, kMoveSpeed, true);
    }
    // 接触ダメージは0。予告後の斬撃判定が成立したときだけ自機へダメージを要求する。
    context.body.SetDamage(0);
    if (context.hasTarget) {
        TryHitPlayer(context);
    }
}

void BladeRole::TryHitPlayer(const Context& context)
{
    // TryHitが1振りの受付を消費する。自機が無敵でHPを減らせなくても同じ振りで再試行しない。
    Player& player = *context.player;
    if (!cycle_.TryHit(context.aimDirection.x, context.aimDirection.y, context.toTarget.x, context.toTarget.y, player.GetRadius(),
                       context.visible)) {
        return;
    }
    const int previousHp = player.GetHp();
    const uint32_t damage =
        context.authored.enabled ? static_cast<uint32_t>(std::ceil(context.authored.contactDamage * kDamageScale)) : kDefaultDamage;
    player.TakeDamage({.amount = damage, .invincibleSeconds = kInvincibleSeconds});
    // 実際にHPが減ったときだけ、ノックバック用の速度と命中演出を設定する。
    if (player.GetHp() < previousHp) {
        player.SetVelocity(player.GetMove() * 0.25f + context.targetDirection * 0.50f);
        myEngine::ParticleManager::GetInstance()->EmitNeonDeathEffect(player.GetWorldPosition(), {1.8f, 0.55f, 0.15f, 1},
                                                                      {0.8f, 0.15f, 0.05f, 0}, 0.12f);
    }
}

float BladeRole::BladeAngle() const
{
    switch (cycle_.GetPhase()) {
    case ExpEnemyCombatPhase::Locked:
        return -expguard::kBladeHalfAngle - 0.2f * cycle_.WarningRatio();
    case ExpEnemyCombatPhase::Active:
        return -expguard::kBladeHalfAngle + 2.0f * expguard::kBladeHalfAngle * cycle_.SweepRatio();
    case ExpEnemyCombatPhase::Recovery:
        return 1.65f;
    default:
        return -0.45f;
    }
}

void BladeRole::Draw(const RolePainter& painter) const
{
    const bool recovery = IsRecovering();
    const bool active = cycle_.GetPhase() == ExpEnemyCombatPhase::Active;
    const myEngine::Vector3& center = painter.Center();
    const myEngine::Vector3& forward = painter.Forward();
    const myEngine::Vector3& side = painter.Side();
    const float width = painter.Width();
    const myEngine::Vector4 body = recovery ? myEngine::Vector4{0.25f, 0.8f, 0.95f, 0.8f} : painter.Color();
    const myEngine::Vector3 bodyPoints[]{center + forward * 0.9f, center + side * 0.72f, center - forward * 0.9f, center - side * 0.72f};
    painter.Body(bodyPoints, 4, body);
    if (painter.IsFillOnly()) {
        return;
    }

    const float angle = BladeAngle();
    const myEngine::Vector4 bladeColor =
        recovery ? myEngine::Vector4{0.2f, 0.8f, 1.0f, 0.55f} : myEngine::Vector4{2.0f, 0.65f, 0.24f, 0.95f};
    painter.Contour(painter.ArcPoint(angle, 0.65f), painter.ArcPoint(angle, active ? expguard::kBladeReach : 2.0f), width * 1.6f,
                    bladeColor);
    painter.Contour(painter.ArcPoint(angle - 0.14f, 0.9f), painter.ArcPoint(angle + 0.14f, 0.9f), width, bladeColor);
    if (cycle_.IsCommitted()) {
        DrawSwing(painter, angle);
    } else if (recovery) {
        const float radius = 1.15f + cycle_.RecoveryRatio() * 0.20f;
        painter.Line(center - side * radius - forward * 0.3f, center - side * radius + forward * 0.3f, width, body);
        painter.Line(center + side * radius - forward * 0.3f, center + side * radius + forward * 0.3f, width, body);
    }
}

void BladeRole::DrawSwing(const RolePainter& painter, float bladeAngle) const
{
    const bool active = cycle_.GetPhase() == ExpEnemyCombatPhase::Active;
    const float width = painter.Width();
    const float intensity = active ? 1.0f : 0.45f + 0.55f * cycle_.WarningRatio();
    const myEngine::Vector4 danger{1.65f, 0.35f + 0.30f * intensity, 0.10f, active ? 0.70f : 0.42f};
    constexpr int kSegments = 16;
    for (int i = 0; i < kSegments; ++i) {
        const float a = -expguard::kBladeHalfAngle + 2.0f * expguard::kBladeHalfAngle * static_cast<float>(i) / kSegments;
        const float b = -expguard::kBladeHalfAngle + 2.0f * expguard::kBladeHalfAngle * static_cast<float>(i + 1) / kSegments;
        painter.Line(painter.ArcPoint(a, expguard::kBladeReach), painter.ArcPoint(b, expguard::kBladeReach), width * (active ? 1.7f : 0.7f),
                     danger);
        if (!active && i % 4 == 0) {
            painter.Line(painter.ArcPoint(a, 1.1f), painter.ArcPoint(a, expguard::kBladeReach), width * 0.55f,
                         {danger.x, danger.y, danger.z, 0.12f});
        }
        if (active && a < bladeAngle) {
            painter.Line(painter.ArcPoint(a, 2.6f), painter.ArcPoint(b, 2.6f), width * 2.7f, {1.8f, 0.5f, 0.13f, 0.34f});
        }
    }
    painter.Line(painter.Center(), painter.ArcPoint(-expguard::kBladeHalfAngle, expguard::kBladeReach), width * 0.6f, danger);
    painter.Line(painter.Center(), painter.ArcPoint(expguard::kBladeHalfAngle, expguard::kBladeReach), width * 0.6f, danger);
}
} // namespace expenemy
