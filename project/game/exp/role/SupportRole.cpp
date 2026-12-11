#include "game/exp/role/SupportRole.h"
#include "Calculation.h"
#include "ExpEnemy.h"
#include "Player.h"
#include "game/exp/role/ExpEnemyRolePainter.h"
#include <algorithm>

namespace expenemy {
namespace {
constexpr SupportRole::Params kJammer{6.0f, 1.0f, 2.0f, true, 15.0f, 6.4f, 4.0f};
constexpr SupportRole::Params kSummoner{5.0f, 0.75f, 4.25f, false, 32.0f, 15.0f, 3.1f};
constexpr SupportRole::Look kJammerLook{{0.35f, 1.3f, 2.0f, 0.80f}, 4, expguard::kEmpRadius, false};
constexpr SupportRole::Look kSummonerLook{{1.65f, 0.45f, 2.0f, 0.80f}, 6, 2.8f, true};

constexpr float kDistanceMargin = 2.0f;
constexpr float kRetreatSpeed = 3.0f;
constexpr float kStrafeSpeed = 1.2f;
constexpr float kFlashSeconds = 0.32f;
constexpr uint32_t kContactDamage = 8;
constexpr int kMaxSides = 6;
} // namespace

SupportRole::SupportRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition, const Params& params, const Look& look)
    : Role(type, spawnPosition), params_(params), look_(look)
{
    pulse_.Reset(params_.period, params_.warning, params_.firstDelay + (params_.staggerFirst ? GetStagger() : 0.0f));
}

void SupportRole::AdvanceEffects(float deltaTime)
{
    flashTimer_ = (std::max)(0.0f, flashTimer_ - deltaTime);
}

bool SupportRole::IsAimLocked() const
{
    return pulse_.IsWarning();
}

bool SupportRole::IsBraced() const
{
    return pulse_.IsWarning();
}

void SupportRole::Act(const Context& context)
{
    if (pulse_.Advance(context.deltaTime, context.hasTarget && context.distance < params_.startDistance && CanPulse())) {
        flashTimer_ = kFlashSeconds;
        Pulse(context);
    }
    if (context.hasTarget && !pulse_.IsWarning()) {
        if (!context.visible || context.distance > params_.preferredDistance + kDistanceMargin) {
            Navigate(context, context.targetDirection + context.tangent * 0.18f, params_.approachSpeed, true);
        } else if (context.distance < params_.preferredDistance - kDistanceMargin) {
            Navigate(context, context.targetDirection * -0.75f + context.tangent * 0.35f, kRetreatSpeed, false);
        } else {
            Navigate(context, context.tangent, kStrafeSpeed, false);
        }
    }
    context.body.SetDamage(context.authored.ContactDamageOr(kContactDamage));
}

void SupportRole::Draw(const RolePainter& painter) const
{
    const float charge = pulse_.WarningRatio();
    auto cornerAngle = [&](int index) {
        return myEngine::kTwoPi * static_cast<float>(index) / look_.sides;
    };
    myEngine::Vector3 bodyPoints[kMaxSides]{};
    for (int i = 0; i < look_.sides; ++i) {
        bodyPoints[i] = painter.ArcPoint(cornerAngle(i), 0.90f);
    }
    painter.Body(bodyPoints, static_cast<uint32_t>(look_.sides), painter.Color());
    if (painter.IsFillOnly()) {
        return;
    }
    for (int i = 0; i < look_.sides; ++i) {
        painter.Contour(painter.ArcPoint(cornerAngle(i), 0.55f), painter.ArcPoint(cornerAngle(i), 1.20f + charge * 0.20f), painter.Width(),
                        look_.signal);
    }
    if (pulse_.IsWarning() || flashTimer_ > 0.0f) {
        DrawEffectRing(painter);
    }
}

void SupportRole::DrawEffectRing(const RolePainter& painter) const
{
    // 予告は既存の線描画へ積み、ここで専用の演出アクター・メッシュ・テクスチャを生成しない。
    const bool warning = pulse_.IsWarning();
    const float charge = pulse_.WarningRatio();
    const myEngine::Vector4& signal = look_.signal;
    const float width = painter.Width();
    const float radius = look_.effectRadius;
    const float flash = (std::clamp)(flashTimer_ / kFlashSeconds, 0.0f, 1.0f);
    const float growing = warning ? 0.25f + 0.75f * charge : 1.0f;
    constexpr int kSegments = 32;
    for (int i = 0; i < kSegments; ++i) {
        const float a = myEngine::kTwoPi * static_cast<float>(i) / kSegments;
        const float b = myEngine::kTwoPi * static_cast<float>(i + 1) / kSegments;
        painter.Line(painter.ArcPoint(a, radius), painter.ArcPoint(b, radius), width * (0.65f + flash),
                     {signal.x, signal.y, signal.z, warning ? 0.30f + 0.30f * charge : flash * 0.7f});
        if (warning) {
            painter.Line(painter.ArcPoint(a, radius * growing), painter.ArcPoint(b, radius * growing), width * 0.60f,
                         {signal.x, signal.y, signal.z, 0.18f + charge * 0.24f});
        }
    }
    if (!look_.markers) {
        return;
    }
    for (int i = 0; i < 3; ++i) {
        const myEngine::Vector3 marker = painter.ArcPoint(myEngine::kTwoPi * static_cast<float>(i) / 3.0f, radius);
        painter.Line(marker - painter.Side() * 0.30f, marker + painter.Side() * 0.30f, width, signal);
        painter.Line(marker - painter.Forward() * 0.30f, marker + painter.Forward() * 0.30f, width, signal);
    }
}

JammerRole::JammerRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition) : SupportRole(type, spawnPosition, kJammer, kJammerLook)
{
}

void JammerRole::Pulse(const Context& context)
{
    // 効果は、予告が終わった時点の距離と遮蔽で決まる。
    if (context.visible && context.distance <= expguard::kEmpRadius + context.player->GetRadius()) {
        context.player->ApplyEmpJammer();
    }
}

SummonerRole::SummonerRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition)
    : SupportRole(type, spawnPosition, kSummoner, kSummonerLook)
{
}

SummonLedger* SummonerRole::GetSummons()
{
    return &summons_;
}

bool SummonerRole::CanPulse() const
{
    return summons_.GetTotal() < expguard::kSummonLifetimeLimit;
}

void SummonerRole::Pulse(const Context&)
{
    summons_.Request();
}
} // namespace expenemy
