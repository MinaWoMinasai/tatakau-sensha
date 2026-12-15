#include "NeonProjectileRenderer.h"
#include "game/player/actor/Bullet.h"
#include "Calculation.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
bool Finite(const myEngine::Vector3& value)
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

float Bounded(float value, float fallback, float low, float high)
{
    return std::isfinite(value) ? (std::clamp)(value, low, high) : fallback;
}

/// @brief 色と強さから発光色を作る。
myEngine::Vector4 Emission(const myEngine::Vector3& color, float intensity, float alpha)
{
    return {color.x * intensity, color.y * intensity, color.z * intensity, alpha};
}
} // namespace

namespace {
/// @brief 弾の色を、色合い（一番強い成分を1にした物）と明るさに分けた物。
struct BulletTint {
    myEngine::Vector3 color;
    float peak = 0.0f;
    float alpha = 0.0f;
};

/// @brief 色相（0〜1で1周）と濃さから、一番強い成分が1の色を作る。
myEngine::Vector3 Rainbow(float hue, float saturation)
{
    hue -= std::floor(hue);
    const auto channel = [hue](float offset) {
        const float h = std::fmod(hue * 6.0f + offset, 6.0f);
        return (std::clamp)(std::abs(h - 3.0f) - 1.0f, 0.0f, 1.0f);
    };
    const myEngine::Vector3 pure{channel(0.0f), channel(4.0f), channel(2.0f)};
    return pure * saturation + myEngine::Vector3{1.0f, 1.0f, 1.0f} * (1.0f - saturation);
}

BulletTint SplitBrightness(const myEngine::Vector4& source)
{
    const myEngine::Vector3 color{Bounded(source.x, 0, 0, 4), Bounded(source.y, 0, 0, 4), Bounded(source.z, 0, 0, 4)};
    const float peak = (std::max)({color.x, color.y, color.z});
    return {peak > 0.0f ? color / peak : color, peak, Bounded(source.w, 1, 0, 1)};
}
} // namespace

void NeonProjectileRenderer::Initialize(myEngine::DirectXCommon* dx)
{
    if (!dx || dx_) {
        throw std::logic_error("Initialize projectile presentation once with a valid device.");
    }
    dx_ = dx;
    geometry_.Initialize(dx, "resources/white512x512.png");
}

void NeonProjectileRenderer::SetParams(const NeonProjectileParams& params)
{
    const NeonProjectileParams defaults{};
    params_ = params;
    params_.headLength = Bounded(params.headLength, defaults.headLength, 0.05f, 3.0f);
    params_.headWidth = Bounded(params.headWidth, defaults.headWidth, 0.03f, 1.5f);
    params_.coreLengthScale = Bounded(params.coreLengthScale, defaults.coreLengthScale, 0.05f, 1.0f);
    params_.coreWidthScale = Bounded(params.coreWidthScale, defaults.coreWidthScale, 0.05f, 0.75f);
    params_.headIntensity = Bounded(params.headIntensity, defaults.headIntensity, 0.0f, 8.0f);
    params_.coreIntensity = Bounded(params.coreIntensity, defaults.coreIntensity, 0.0f, 12.0f);
    params_.haloWidthScale = Bounded(params.haloWidthScale, defaults.haloWidthScale, 1.0f, 4.0f);
    params_.haloIntensity = Bounded(params.haloIntensity, defaults.haloIntensity, 0.0f, 4.0f);
    params_.haloAlpha = Bounded(params.haloAlpha, defaults.haloAlpha, 0.0f, 0.4f);
}

void NeonProjectileRenderer::BeginFrame(const std::vector<Bullet*>& bullets, const myEngine::Vector3& cameraForward)
{
    if (!dx_) {
        throw std::logic_error("Initialize projectile presentation before preparing a frame.");
    }
    const uint64_t fence = dx_->GetFenceValue();
    if ((prepared_ && preparedFence_ == fence) || dx_->GetCompletedFenceValue() < lastDrawFence_) {
        throw std::logic_error("Prepare projectile presentation once after the previous frame Fence.");
    }
    prepared_ = true;
    preparedFence_ = fence;
    time_ = std::chrono::duration<float>(std::chrono::steady_clock::now() - start_).count();
    drawn_ = false;
    stats_ = {};
    geometry_.BeginFrame();
    if (!params_.enabled) {
        return;
    }
    for (const Bullet* bullet : bullets) {
        if (!bullet || bullet->IsDead() || bullet->GetSpecialKind() == Bullet::SpecialKind::Rail) {
            ++stats_.skipped;
            continue;
        }
        // 柔らかい帯3本（各18頂点）と12角形のキャップ2つ（各36頂点）。
        // 針の弾は、丸い端の線2本と、端の無い尾4本（378×2＋42×4）。
        const uint32_t verticesPerHead = params_.needle.enabled ? 924 : 126;
        if (geometry_.GetVertexCount() + verticesPerHead > myEngine::NeonGridRenderer::kMaxVertices) {
            ++stats_.truncated;
            continue;
        }
        QueueHead(*bullet, cameraForward);
    }
    stats_.vertices = geometry_.GetVertexCount();
}

void NeonProjectileRenderer::QueueHead(const Bullet& bullet, const myEngine::Vector3& cameraForward)
{
    const myEngine::Vector3 center = bullet.GetWorldPosition();
    if (!Finite(center)) {
        ++stats_.skipped;
        return;
    }
    myEngine::Vector3 direction = bullet.GetMove();
    direction.z = 0.0f; // ゲームの既存のXY平面での弾の見せ方に合わせる。
    const float speed = Finite(direction) ? myEngine::Length(direction) : 0.0f;
    direction = std::isfinite(speed) && speed > 0.0001f ? direction / speed : myEngine::Vector3{1.0f, 0.0f, 0.0f};
    myEngine::Vector3 forward = cameraForward;
    const float forwardLength = Finite(forward) ? myEngine::Length(forward) : 0.0f;
    forward = std::isfinite(forwardLength) && forwardLength > 0.0001f ? forward / forwardLength : myEngine::Vector3{0, 0, 1};
    myEngine::Vector3 side = myEngine::Cross(forward, direction);
    if (myEngine::Length(side) <= 0.0001f) {
        side = {-direction.y, direction.x, 0};
    }
    side = myEngine::Normalize(side);

    if (params_.needle.enabled && bullet.GetOwner() == kPlayer && bullet.GetSpecialKind() == Bullet::SpecialKind::None) {
        QueueNeedle(bullet, center, direction, forward);
        return;
    }
    if (params_.needle.enabled && params_.bossNeedle.enabled && bullet.IsBossBullet()) {
        QueueNeedle(bullet, center, direction, forward, &params_.bossNeedle);
        return;
    }

    const myEngine::Vector4 source = bullet.GetVisualColor();
    const auto [color, peak, alpha] = SplitBrightness(source);
    if (peak <= 0.0001f || alpha <= 0.001f) {
        ++stats_.skipped;
        return;
    }
    const myEngine::Vector3 pale = color * 0.16f + myEngine::Vector3{0.84f, 0.84f, 0.84f};
    const myEngine::Vector3 tip = center + direction * (params_.headLength * 0.2f);
    const myEngine::Vector3 back = center - direction * (params_.headLength * 0.8f);

    geometry_.SetLineStyle(0.86f, 1.0f);
    geometry_.QueueCameraFacingLine(back - direction * (params_.headLength * 0.12f), tip, params_.headWidth * params_.haloWidthScale,
                                    Emission(color, params_.haloIntensity, params_.haloAlpha * alpha), forward);
    geometry_.SetLineStyle(0.3f, 1.0f);
    geometry_.QueueCameraFacingLine(back, tip, params_.headWidth, Emission(color, params_.headIntensity, alpha), forward);
    geometry_.QueueBillboardDisc(tip, params_.headWidth * 0.35f, Emission(color, params_.headIntensity, alpha), direction, side, 12);
    geometry_.SetLineStyle(0.5f, 1.0f);
    geometry_.QueueCameraFacingLine(tip - direction * (params_.headLength * params_.coreLengthScale), tip,
                                    params_.headWidth * params_.coreWidthScale, Emission(pale, params_.coreIntensity, alpha), forward);
    geometry_.QueueBillboardDisc(tip, params_.headWidth * params_.coreWidthScale * 0.25f, Emission(pale, params_.coreIntensity, alpha),
                                 direction, side, 12);
    ++stats_.heads;
}

void NeonProjectileRenderer::QueueNeedle(const Bullet& bullet, const myEngine::Vector3& center, const myEngine::Vector3& direction,
                                         const myEngine::Vector3& forward, const NeonProjectileParams::BossNeedle* boss)
{
    const auto& needle = params_.needle;
    const myEngine::Vector4 source = boss ? myEngine::Vector4{boss->color.x, boss->color.y, boss->color.z, 1.0f} : bullet.GetVisualColor();
    auto [color, peak, alpha] = SplitBrightness(source);
    if (peak <= 0.0001f || alpha <= 0.001f) {
        ++stats_.skipped;
        return;
    }
    // 虹色（自機の弾だけ）：時間で流れ、場所でずれるので、並んだ弾が波のように色を変える。
    const bool rainbow = !boss && needle.rainbow;
    const float hue = time_ * needle.rainbowSpeed + (center.x + center.y) * needle.rainbowWave;
    if (rainbow) {
        color = Rainbow(hue, needle.rainbowSaturation);
    }
    // ボスの弾は、決めた色の明るさのまま描く（自機の弾は色の向きだけを使い、明るさは needle.brightness）。
    const float brightness = boss ? peak * needle.brightness : needle.brightness;
    // 大きい弾（ロケットなど）は、当たりの大きさに合わせて長く太くする。ボスの弾は、自機の弾の大きさに倍率を掛ける。
    const float size = boss ? boss->scale : (std::clamp)(bullet.GetRadius() / 0.5f, 0.5f, 2.0f);
    // 撃った直後は短く、すぐに伸びる（尾が砲口より後ろへ出ない）。
    const float born = (std::min)(1.0f, bullet.GetVisualAge() * 9.0f);
    const myEngine::Vector3 front = center + direction * (needle.front * size);
    const myEngine::Vector3 back = center - direction * (needle.back * born * size);
    const myEngine::Vector3 end = center - direction * (needle.tail * born * size);
    const myEngine::Vector4 lit{color.x * brightness, color.y * brightness, color.z * brightness, alpha};
    const float width = needle.width * size;
    if (needle.tail > needle.back && born > 0.2f) {
        // 尾は4つに分け、後ろほど細く淡くする。
        myEngine::NeonContourStyle style = needle.style;
        style.roundCaps = false;
        constexpr int kSteps = 4;
        for (int i = 0; i < kSteps; ++i) {
            const float from = static_cast<float>(i) / kSteps, to = static_cast<float>(i + 1) / kSteps;
            const float fade = 1.0f - (from + to) * 0.5f;
            myEngine::Vector4 tail = lit;
            if (rainbow) {
                const myEngine::Vector3 shade =
                    Rainbow(hue - needle.rainbowTail * (from + to) * 0.5f, needle.rainbowSaturation) * brightness;
                tail = {shade.x, shade.y, shade.z, lit.w};
            }
            tail.w *= needle.tailAlpha * fade;
            geometry_.QueueContourLine(back + (end - back) * to, back + (end - back) * from, width * needle.tailWidth * (0.4f + 0.6f * fade), tail,
                                       forward, style);
        }
    }
    if (needle.nearGlow > 0.0f) {
        // 敵の管と同じ、線の太さとは別の近いにじみ。
        myEngine::NeonContourStyle glow = myEngine::ActorNeonContourStyle();
        glow.coreWidthRatio = 0.08f;
        glow.coreIntensity = needle.nearGlow;
        glow.coreWhiteMix = 0.0f;
        glow.shoulderIntensity = needle.nearGlow * 0.42f;
        glow.haloWidthScale = 1.4f;
        glow.haloIntensity = needle.nearGlow * 0.3f;
        glow.haloAlpha = 0.4f;
        const myEngine::Vector4 halo{brightness * std::pow(color.x, 1.7f), brightness * std::pow(color.y, 1.7f),
                                     brightness * std::pow(color.z, 1.7f), alpha};
        geometry_.QueueContourLine(back, front, needle.nearGlowRadius / 0.7f * size, halo, forward, glow);
    }
    geometry_.QueueContourLine(back, front, width, lit, forward, needle.style);
    ++stats_.heads;
}

void NeonProjectileRenderer::Draw(const myEngine::Matrix4x4& viewProjection)
{
    if (!prepared_ || drawn_ || stats_.vertices == 0) {
        return;
    }
    if (dx_->GetFenceValue() != preparedFence_) {
        throw std::logic_error("Prepare projectile geometry for the current frame.");
    }
    geometry_.DrawAll(viewProjection);
    drawn_ = true;
    stats_.drawCalls = 1;
    lastDrawFence_ = preparedFence_ + 1;
}
