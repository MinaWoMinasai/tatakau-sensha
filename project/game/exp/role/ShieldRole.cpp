#include "game/exp/role/ShieldRole.h"
#include "Calculation.h"
#include "ExpGuardCombat.h"
#include "ParticleManager.h"
#include "game/exp/role/ExpEnemyRolePainter.h"
#include <algorithm>
#include <cmath>

namespace expenemy {
namespace {
constexpr float kTurnSpeed = 1.65f; // ラジアン/秒
constexpr float kFlashSeconds = 0.13f;
constexpr uint32_t kSparkCount = 4;
} // namespace

void ShieldRole::AdvanceEffects(float deltaTime)
{
    flashTimer_ = (std::max)(0.0f, flashTimer_ - deltaTime);
}

myEngine::Vector3 ShieldRole::TurnTo(const myEngine::Vector3& aim, const myEngine::Vector3& desired, float deltaTime) const
{
    // 最短の角度差を、決まった速さ以内で回す。
    const float oldAngle = std::atan2(aim.y, aim.x);
    const float goalAngle = std::atan2(desired.y, desired.x);
    const float turn = std::remainder(goalAngle - oldAngle, myEngine::kTwoPi);
    const float angle = oldAngle + (std::clamp)(turn, -kTurnSpeed * deltaTime, kTurnSpeed * deltaTime);
    return {std::cos(angle), std::sin(angle), 0};
}

void ShieldRole::Flash(const myEngine::Vector3& sparkPosition, const myEngine::Vector3& normal, const myEngine::Vector4& sparkColor)
{
    if (flashTimer_ <= 0.0f) {
        myEngine::ParticleManager::GetInstance()->EmitNeonImpactEffect(sparkPosition, normal, sparkColor, kSparkCount);
    }
    flashTimer_ = kFlashSeconds;
}

void ShieldRole::Draw(const RolePainter& painter) const
{
    if (!painter.IsFillOnly()) {
        const float halfAngle = HalfAngle();
        const float flash = flashTimer_ / kFlashSeconds;
        const float width = painter.Width();
        const myEngine::Vector4 color = ShieldColor(flash);
        constexpr int kSegments = 8;
        for (int i = 0; i < kSegments; ++i) {
            const float a = -halfAngle + 2.0f * halfAngle * static_cast<float>(i) / kSegments;
            const float b = -halfAngle + 2.0f * halfAngle * static_cast<float>(i + 1) / kSegments;
            painter.Line(painter.ArcPoint(a, 1.45f), painter.ArcPoint(b, 1.45f), width * (1.3f + flash), color);
            // 盾の内側に低い不透明度の帯を重ね、機体や弾・照準を隠しすぎない面表示にする。
            painter.Line(painter.ArcPoint(a, 1.33f), painter.ArcPoint(b, 1.33f), 0.22f, {color.x, color.y, color.z, 0.12f + 0.16f * flash});
        }
        painter.Line(painter.ArcPoint(-halfAngle, 1.2f), painter.ArcPoint(-halfAngle, 1.55f), width, color);
        painter.Line(painter.ArcPoint(halfAngle, 1.2f), painter.ArcPoint(halfAngle, 1.55f), width, color);
    }
    GunRole::Draw(painter);
}

uint32_t ShieldGuardRole::ReduceDamage(uint32_t amount, const Hit& hit, bool melee)
{
    const myEngine::Vector3 offset = hit.source - hit.position;
    const uint32_t result = expguard::ShieldDamage(amount, hit.facing.x, hit.facing.y, offset.x, offset.y, melee);
    if (result < amount) {
        const myEngine::Vector3 normal = myEngine::NormalizeOr(offset, hit.facing);
        Flash(hit.position + normal * 1.25f, normal, {0.30f, 1.40f, 1.90f, 0.95f});
    }
    return result;
}

float ShieldGuardRole::HalfAngle() const
{
    return expguard::kShieldHalfAngle;
}

myEngine::Vector4 ShieldGuardRole::ShieldColor(float flash) const
{
    return {0.25f + 1.1f * flash, 1.15f + 0.8f * flash, 1.65f + 0.5f * flash, 0.58f + 0.35f * flash};
}

bool ReflectArmorRole::TryReflect(const Hit& hit)
{
    const myEngine::Vector3 offset = hit.source - hit.position;
    if (myEngine::Length(offset) < 0.0001f ||
        !expguard::InFacingCone(hit.facing.x, hit.facing.y, offset.x, offset.y, expguard::kReflectHalfAngle)) {
        return false;
    }
    const myEngine::Vector3 normal = myEngine::Normalize(offset);
    Flash(hit.position + normal * 1.2f, normal, {1.7f, 0.20f, 1.3f, 1});
    return true;
}

float ReflectArmorRole::HalfAngle() const
{
    return expguard::kReflectHalfAngle;
}

myEngine::Vector4 ReflectArmorRole::ShieldColor(float flash) const
{
    return {1.7f + flash, 0.25f + 0.45f * flash, 1.6f + 0.55f * flash, 0.58f + 0.35f * flash};
}
} // namespace expenemy
