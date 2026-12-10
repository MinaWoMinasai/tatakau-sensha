#include "game/run/hero/abilities/SlashShape.h"

namespace gameplay::ability {
namespace {
constexpr float kPi = 3.14159265f;
// 三日月の太さ（届く距離に対する割合）と、両端の細り方。
constexpr float kThickness = 0.34f;
constexpr float kTaper = 0.8f;
constexpr float kMaxThickness = 2.1f;
// 短い弧では、弧のふくらみの何割までにするか（これより太いと、三日月ではなく葉の形になる）。
constexpr float kBulgeShare = 0.62f;
// 自機のすぐそばは、向きに関わらず当てる（自機の中心からの距離）。
constexpr float kCloseRange = 1.1f;
// 輪郭の点の数（外側）の上限と、点の間の角度（ラジアン）。
constexpr int kMaxPoints = 48;
constexpr float kPointStep = 0.11f;
// 塗り：黒は濃さ、光は後ろの端と先端の濃さ。
constexpr float kDarkAlpha = 0.6f;
constexpr float kGlowTail = 0.015f;
constexpr float kGlowLead = 0.16f;

/// @brief 真ん中の向きから見た、敵のいる角度（振る向きを正にして -π〜π）。
float LocalAngle(const Slash& slash, const myEngine::Vector3& to)
{
    return slash.turn * std::remainder(std::atan2(to.y, to.x) - slash.angle, 2.0f * kPi);
}

/// @brief 円の内側の、先端がもう通った所にあるか。
bool Reached(const Slash& slash, const myEngine::Vector3& position, float radius)
{
    const myEngine::Vector3 to{position.x - slash.center.x, position.y - slash.center.y, 0.0f};
    const float distance = myEngine::Length(to);
    if (distance > slash.reach + radius) {
        return false;
    }
    if (slash.IsFlying()) {
        // 飛ぶ斬撃は、外側の三日月に触れた物だけ。
        return distance > slash.reach * (1.0f - kThickness) - radius && std::abs(LocalAngle(slash, to)) <= slash.half + radius / (std::max)(0.5f, distance);
    }
    if (distance < radius + kCloseRange) {
        return true;
    }
    // 一周する斬撃は、後ろから回ってきた分（-π より先）も数える。
    const float margin = radius / distance;
    const float lead = slash.half * (2.0f * slash.Lead() - 1.0f) + margin;
    const float local = LocalAngle(slash, to);
    return local >= -slash.half - margin && local <= lead;
}
} // namespace

uint64_t HitSlash(HeroHost& host, Slash& slash, int& hits)
{
    uint64_t dealt = 0;
    const uint32_t amount = DamageAmount(host.DamageUnit(slash.damage));
    ForEachTarget(host, [&](Collider* target, bool rival, const myEngine::Vector3& position, float radius) {
        if (!Reached(slash, position, radius) || std::find(slash.hit.begin(), slash.hit.end(), target) != slash.hit.end()) {
            return;
        }
        slash.hit.push_back(target);
        ++hits;
        // 斬った敵は、中心から外へ押す（ボスは押さない）。
        if (!rival && slash.push > 0.0f) {
            const myEngine::Vector3 away = myEngine::NormalizeOr(myEngine::Vector3{position.x - slash.center.x, position.y - slash.center.y, 0.0f},
                                                                 myEngine::Vector3{std::cos(slash.angle), std::sin(slash.angle), 0.0f}, 0.001f);
            static_cast<ExpEnemy*>(target)->ApplyKnockback(away, slash.push);
        }
        dealt += host.DealDamage(target, rival, amount, slash.center);
    });
    return dealt;
}

int CutBullets(const HeroHost& host, const Slash& slash)
{
    int cut = 0;
    for (Bullet* bullet : host.HostWorld().resources.bulletManager_->GetBulletPtrs()) {
        if (bullet && !bullet->IsDead() && bullet->GetOwner() != kPlayer && Reached(slash, bullet->GetWorldPosition(), 0.3f)) {
            bullet->ApplyBulletDurabilityDamage(1000000.0f);
            ++cut;
        }
    }
    return cut;
}

void DrawSlash(const Slash& slash, const myEngine::Vector4& color, survivor::SlashFill fill, const HeroFrontDraw& draw)
{
    const float lead = slash.Lead(), tail = slash.Tail();
    if (lead - tail < 0.02f) {
        return;
    }
    const float progress = slash.Progress();
    const float alpha = (std::clamp)((1.0f - progress) / 0.3f, 0.0f, 1.0f);
    const float bulge = slash.reach * (1.0f - std::cos((std::min)(kPi, slash.half * (lead - tail))));
    const float thick = (std::min)({kMaxThickness, slash.reach * kThickness, bulge * kBulgeShare}) * (slash.IsFlying() ? 0.8f : 1.0f);
    const int points = (std::clamp)(static_cast<int>(2.0f * slash.half * (lead - tail) / kPointStep) + 1, 8, kMaxPoints);
    std::array<myEngine::Vector3, kMaxPoints> outer, inner;
    for (int i = 0; i < points; ++i) {
        const float w = static_cast<float>(i) / static_cast<float>(points - 1);
        const float a = slash.AngleAt(tail + (lead - tail) * w);
        const float width = thick * std::pow(std::sin(kPi * w), kTaper);
        const myEngine::Vector3 direction{std::cos(a), std::sin(a), 0.0f};
        const myEngine::Vector3 floor{0.0f, 0.0f, HeroPartDraw::kFloorOffset};
        outer[static_cast<size_t>(i)] = slash.center + direction * slash.reach + floor;
        inner[static_cast<size_t>(i)] = slash.center + direction * (slash.reach - width) + floor;
    }
    // 中の塗り：黒なら、下の物を隠す。光なら、先端ほど濃い薄い色を足す。
    draw.Lines();
    for (size_t i = 0; i + 1 < static_cast<size_t>(points); ++i) {
        const float w = (static_cast<float>(i) + 0.5f) / static_cast<float>(points - 1);
        const myEngine::Vector4 paint = fill == survivor::SlashFill::Dark
                                            ? myEngine::Vector4{0.0f, 0.0f, 0.0f, kDarkAlpha * alpha}
                                            : myEngine::Vector4{color.x, color.y, color.z, (kGlowTail + (kGlowLead - kGlowTail) * w * w) * alpha};
        draw.renderer.QueueGradientQuad(inner[i], inner[i + 1], outer[i], outer[i + 1], paint, paint);
    }
    fill == survivor::SlashFill::Dark ? draw.Solid() : draw.Lines();

    // 輪郭：芯は白く、外側に色。先端へ向かって明るくするため、後ろ半分は薄い線で描く。
    std::array<myEngine::Vector3, kMaxPoints * 2 - 2> outline;
    size_t count = 0;
    for (int i = 0; i < points; ++i) {
        outline[count++] = outer[static_cast<size_t>(i)];
    }
    for (int i = points - 2; i > 0; --i) {
        outline[count++] = inner[static_cast<size_t>(i)];
    }
    const auto& look = draw.look;
    myEngine::NeonContourStyle style = tubefx::Style(look);
    style.coreWhiteMix = 0.85f;
    style.coreIntensity = (std::max)(style.coreIntensity, 1.8f);
    const myEngine::Vector4 lit{color.x, color.y, color.z, alpha};
    if (look.nearGlow > 0.0f) {
        draw.renderer.QueueContourPolygon(outline.data(), static_cast<uint32_t>(count), look.nearGlowRadius / 0.7f, tubefx::GlowColor(look, lit, 1.6f),
                                          draw.cameraForward, tubefx::GlowStyle());
    }
    draw.renderer.QueueContourPolygon(outline.data(), static_cast<uint32_t>(count), 0.075f * look.effectLine, tubefx::Color(look, lit), draw.cameraForward,
                                      style);
    // 先端が一番明るい。
    const myEngine::Vector3 tip = outer[static_cast<size_t>(points - 1)];
    const myEngine::Vector3 along = myEngine::NormalizeOr(tip - outer[static_cast<size_t>(points - 3)], myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.0001f);
    const myEngine::Vector3 side{-along.y, along.x, 0.0f};
    draw.renderer.QueueSoftEllipse(tip - along * 0.35f, along * 1.1f, side * 0.45f,
                                   {0.6f + color.x * 0.8f, 0.6f + color.y * 0.8f, 0.6f + color.z * 0.8f, alpha});
    draw.Lines();
}

} // namespace gameplay::ability
