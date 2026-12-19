#include "game/exp/role/ChargerRole.h"
#include "Calculation.h"
#include "ExpEnemy.h"
#include "ParticleManager.h"
#include "game/exp/ExpEnemyTerrain.h"
#include "game/exp/role/ExpEnemyRolePainter.h"
#include <algorithm>

namespace expenemy {
namespace {
constexpr float kFirstDelay = 0.55f;
constexpr float kStartDistance = 13.0f;
constexpr float kChargeSpeed = 30.0f;
constexpr float kTelegraphLength = 9.0f;
constexpr float kKeepDistance = 2.2f;
constexpr float kMoveSpeed = 6.8f;
constexpr float kTrackingSpeed = 3.0f;
constexpr float kMinRecoveryScale = 0.8f;
} // namespace

ChargerRole::ChargerRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition) : Role(type, spawnPosition)
{
    const ExpEnemyCombatCycle::Timing timing{0.36f, 0.23f, 0.30f, 0.70f, 0.23f};
    cycle_.Reset(timing, kFirstDelay + GetStagger());
}

bool ChargerRole::IsAimLocked() const
{
    return cycle_.IsAimLocked();
}

bool ChargerRole::IsRecovering() const
{
    return cycle_.GetPhase() == ExpEnemyCombatPhase::Recovery;
}

bool ChargerRole::IsDashing() const
{
    return cycle_.GetPhase() == ExpEnemyCombatPhase::Active;
}

void ChargerRole::Interrupt()
{
    cycle_.EnterRecovery();
}

bool ChargerRole::OnTouchPlayer()
{
    if (!IsDashing()) {
        return false;
    }
    cycle_.EnterRecovery();
    return true;
}

void ChargerRole::Act(const Context& context)
{
    cycle_.SetRecoveryScale((std::max)(kMinRecoveryScale, context.authored.fireIntervalScale));
    cycle_.Advance(context.deltaTime, context.visible && context.distance < kStartDistance);
    const auto phase = cycle_.GetPhase();
    // Activeでは固定済みの方向へ突進し、地形補正が生じたら回復段階へ移る。
    if (phase == ExpEnemyCombatPhase::Active) {
        if (context.body.MoveInTerrain(context.stage,
                                       context.aimDirection * (kChargeSpeed * context.authored.moveSpeedScale * context.deltaTime))) {
            cycle_.EnterRecovery();
            myEngine::ParticleManager::GetInstance()->EmitNeonDeathEffect(context.body.GetWorldPosition(), {1.8f, 0.7f, 0.15f, 1},
                                                                          {0.8f, 0.2f, 0.1f, 0}, 0.12f);
        }
    } else if (context.hasTarget && context.distance > kKeepDistance &&
               (phase == ExpEnemyCombatPhase::Cooldown || phase == ExpEnemyCombatPhase::Tracking)) {
        Navigate(context, context.targetDirection + context.tangent * 0.18f,
                 phase == ExpEnemyCombatPhase::Tracking ? kTrackingSpeed : kMoveSpeed, true);
    }
    const uint32_t contact = context.authored.ContactDamageOr(context.balance.contactDamage);
    context.body.SetDamage(phase == ExpEnemyCombatPhase::Recovery ? 0u : contact * (phase == ExpEnemyCombatPhase::Active ? 2u : 1u));
}

void ChargerRole::UpdateTelegraph(const Context& context)
{
    const myEngine::Vector3 origin = context.body.GetWorldPosition();
    const float reach = kTelegraphLength * context.authored.moveSpeedScale;
    telegraphLength_ = myEngine::Length(ClipRay(context.stage, origin, context.aimDirection, reach) - origin);
}

void ChargerRole::Draw(const RolePainter& painter) const
{
    const myEngine::Vector3& center = painter.Center();
    const myEngine::Vector3& forward = painter.Forward();
    const myEngine::Vector3& side = painter.Side();
    const float pulse = 1.0f + cycle_.GetWarningRatio() * kTelegraphBodyPulse;
    const myEngine::Vector3 bodyPoints[]{center + forward * (1.18f * pulse), center - forward * (0.72f * pulse) + side * (0.82f * pulse),
                                         center - forward * (0.72f * pulse) - side * (0.82f * pulse)};
    painter.Body(bodyPoints, 3, painter.Color());
    if (painter.IsFillOnly()) {
        return;
    }
    const float width = painter.Width() * 0.80f;
    painter.Contour(center - side * 0.42f, center + forward * 0.48f, width, painter.Color());
    painter.Contour(center + forward * 0.48f, center + side * 0.42f, width, painter.Color());
    DrawTelegraph(painter);
    if (IsRecovering()) {
        DrawRecoveryBars(painter, cycle_.GetRecoveryRatio());
    }
}

void ChargerRole::DrawTelegraph(const RolePainter& painter) const
{
    const auto phase = cycle_.GetPhase();
    if (phase != ExpEnemyCombatPhase::Tracking && phase != ExpEnemyCombatPhase::Locked) {
        return;
    }
    const myEngine::Vector4 warning = TelegraphColor(phase == ExpEnemyCombatPhase::Locked, kTrackingColor);
    const myEngine::Vector3& forward = painter.Forward();
    const myEngine::Vector3& side = painter.Side();
    const float width = painter.Width() * 0.80f;
    for (float t = (std::min)(kTelegraphStart, telegraphLength_); t < telegraphLength_; t += 2.0f) {
        const myEngine::Vector3 marker = painter.Center() + forward * t;
        painter.Line(marker - forward * 0.50f + side * 0.40f, marker, width, warning);
        painter.Line(marker - forward * 0.50f - side * 0.40f, marker, width, warning);
    }
    DrawTelegraphStop(painter, telegraphLength_, warning);
}
} // namespace expenemy
