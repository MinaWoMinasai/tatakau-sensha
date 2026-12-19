#include "ScreenEffectComposer.h"
#include "Calculation.h"
#include "WinApp.h"
#include <algorithm>

namespace myEngine {

void ScreenEffectComposer::SetGaussianOverride(float intensity)
{
    gaussianOverride_ = (std::clamp)(intensity, 0.0f, 1.0f);
}

void ScreenEffectComposer::SetPulse(float bloomBoost, float chromAbAmount, const Vector2& center, float radius, float width, float strength)
{
    pulse_.bloomBoost = (std::max)(0.0f, bloomBoost);
    pulse_.chromAbAmount = (std::max)(0.0f, chromAbAmount);
    pulse_.center = center;
    pulse_.radius = (std::max)(0.0f, radius);
    pulse_.width = (std::max)(0.001f, width);
    pulse_.strength = (std::max)(0.0f, strength);
}

float ScreenEffectComposer::GetBloomGainScale() const
{
    return (1.0f + (std::max)(0.0f, pulse_.bloomBoost)) * (std::clamp)(state_.bloomScale, 0.0f, 1.0f) +
           (state_.active ? (std::max)(0.0f, state_.param.intensity) : 0.0f);
}

void ScreenEffectComposer::CaptureBase(const BloomParam& param)
{
    base_.vignetteIntensity = param.vignetteIntensity;
    base_.vignetteScale = param.vignetteScale;
    base_.noiseIntensity = param.noiseIntensity;
    base_.scanlineIntensity = param.scanlineIntensity;
    base_.scanlineFrequency = param.scanlineFrequency;
    base_.glitchAmount = param.glitchAmount;
    base_.boxBlurRadius = param.boxBlurRadius;
    base_.radialBlurCenter = param.radialBlurCenter;
    base_.radialBlurWidth = param.radialBlurWidth;
    base_.radialBlurIntensity = param.radialBlurIntensity;
    base_.randomIntensity = param.randomIntensity;
    base_.randomScale = param.randomScale;
    base_.randomTimeScale = param.randomTimeScale;
    base_.exposure = param.exposure;
    // シーン内だけの抑制を、次のシーンの保存済み基準値にしてはならない。
    if (!state_.suppressOutlines) {
        base_.outlineWidth = param.outlineWidth;
        base_.outlineThreshold = param.outlineThreshold;
        base_.outlineColor = param.outlineColor;
        base_.outlineBloomIntensity = param.outlineBloomIntensity;
        base_.outlineBloomWidth = param.outlineBloomWidth;
        base_.depthOutlineEnabled = param.depthOutlineEnabled;
        base_.depthOutlineScale = param.depthOutlineScale;
    }
}

void ScreenEffectComposer::Compose(const PostEffectOptions& options, BloomParam& param) const
{
    const BloomParam& effect = state_.param;
    const BloomParam& base = base_;

    param.intensity = (std::clamp)((options.bloomIntensity + pulse_.bloomBoost) * (std::clamp)(state_.bloomScale, 0.0f, 1.0f) +
                                       (state_.active ? effect.intensity : 0.0f),
                                   0.0f, 4.0f);
    param.distortionAmount = options.distortionAmount;
    param.chromAbAmount =
        (std::clamp)(options.chromAbAmount + pulse_.chromAbAmount + (state_.active ? effect.chromAbAmount : 0.0f), 0.0f, 0.20f);
    param.isGrayscale =
        (options.grayscale || forceGrayscale_) ? 1.0f : (state_.active ? (std::clamp)(effect.isGrayscale, 0.0f, 1.0f) : 0.0f);

    param.vignetteIntensity = state_.active ? (std::max)(base.vignetteIntensity, effect.vignetteIntensity) : base.vignetteIntensity;
    param.vignetteScale = state_.active ? (std::max)(base.vignetteScale, effect.vignetteScale) : base.vignetteScale;
    param.noiseIntensity = state_.active ? (std::max)(base.noiseIntensity, effect.noiseIntensity) : base.noiseIntensity;
    param.scanlineIntensity = state_.active ? (std::max)(base.scanlineIntensity, effect.scanlineIntensity) : base.scanlineIntensity;
    param.scanlineFrequency = state_.active && effect.scanlineIntensity > 0.0f
                                  ? (std::max)(base.scanlineFrequency, effect.scanlineFrequency)
                                  : base.scanlineFrequency;
    param.glitchAmount = state_.active ? (std::max)(base.glitchAmount, effect.glitchAmount) : base.glitchAmount;

    const float manualGaussian = options.smoothing == static_cast<int>(ScreenSmoothing::Gaussian) ? options.gaussianBlend : 0.0f;
    const float manualBox = options.smoothing == static_cast<int>(ScreenSmoothing::Box5x5) ? options.boxBlurBlend : 0.0f;
    param.gaussianIntensity = (std::max)((std::max)(manualGaussian, gaussianOverride_), state_.active ? effect.gaussianIntensity : 0.0f);
    param.fullScreenBoxBlurBlend = (std::max)(manualBox, state_.active ? effect.fullScreenBoxBlurBlend : 0.0f);
    param.boxBlurRadius =
        state_.active && effect.fullScreenBoxBlurBlend > 0.0f ? (std::max)(base.boxBlurRadius, effect.boxBlurRadius) : base.boxBlurRadius;

    param.radialBlurCenter =
        state_.active && effect.radialBlurIntensity > base.radialBlurIntensity ? effect.radialBlurCenter : base.radialBlurCenter;
    param.radialBlurWidth = state_.active ? (std::max)(base.radialBlurWidth, effect.radialBlurWidth) : base.radialBlurWidth;
    param.radialBlurIntensity = state_.active ? (std::max)(base.radialBlurIntensity, effect.radialBlurIntensity) : base.radialBlurIntensity;
    param.randomIntensity = state_.active ? (std::max)(base.randomIntensity, effect.randomIntensity) : base.randomIntensity;
    param.randomScale =
        state_.active && effect.randomIntensity > 0.0f ? (std::max)(base.randomScale, effect.randomScale) : base.randomScale;
    param.randomTimeScale =
        state_.active && effect.randomIntensity > 0.0f ? (std::max)(base.randomTimeScale, effect.randomTimeScale) : base.randomTimeScale;
    param.exposure = (std::clamp)(base.exposure + (state_.active ? effect.exposure : 0.0f), 0.05f, 4.0f);
    if (state_.active && effect.outlineWidth > 0.0f) {
        param.outlineWidth = effect.outlineWidth;
        param.outlineThreshold = effect.outlineThreshold;
        param.outlineColor = effect.outlineColor;
        param.depthOutlineEnabled = effect.depthOutlineEnabled;
        param.depthOutlineScale = effect.depthOutlineScale;
    } else {
        param.outlineWidth = base.outlineWidth;
        param.outlineThreshold = base.outlineThreshold;
        param.outlineColor = base.outlineColor;
        param.depthOutlineEnabled = base.depthOutlineEnabled;
        param.depthOutlineScale = base.depthOutlineScale;
    }
    param.outlineBloomIntensity = base.outlineBloomIntensity;
    param.outlineBloomWidth = base.outlineBloomWidth;

    const bool useScreenShockwave = state_.active && effect.shockwaveStrength >= pulse_.strength;
    if (useScreenShockwave) {
        param.shockwaveCenter = effect.shockwaveCenter;
        param.shockwaveRadius = effect.shockwaveRadius;
        param.shockwaveWidth = (std::max)(0.001f, effect.shockwaveWidth);
        param.shockwaveStrength = (std::max)(0.0f, effect.shockwaveStrength);
    } else {
        param.shockwaveCenter = pulse_.center;
        param.shockwaveRadius = pulse_.radius;
        param.shockwaveWidth = pulse_.width;
        param.shockwaveStrength = pulse_.strength;
    }
    if (state_.suppressOutlines) {
        param.outlineWidth = 0.0f;
        param.outlineBloomIntensity = 0.0f;
        param.outlineBloomWidth = 0.0f;
        param.depthOutlineEnabled = 0.0f;
        param.depthOutlineScale = 0.0f;
    }
    ApplyArenaLook(param);
}

void ScreenEffectComposer::ApplyArenaLook(BloomParam& param) const
{
    const ArenaLookSettings& look = arenaLook_;
    param.arenaEnabled = look.enabled ? 1.0f : 0.0f;
    param.arenaPersistenceMaskX = look.persistenceMaskCenter.x;
    param.arenaPersistenceMaskY = look.persistenceMaskCenter.y;
    param.arenaPersistenceMaskRadius = look.enabled ? (std::max)(0.0f, look.persistenceMaskRadius) : 0.0f;
    param.arenaPersistenceMaskAspect = static_cast<float>(WinApp::kRenderWidth) / static_cast<float>(WinApp::kRenderHeight);
    // 入力側も同じ歪みで論理座標へ戻し、照準とUIの当たり判定を見た目に合わせる。
    WinApp::GetInstance()->SetPresentationCurvature(look.enabled ? (std::max)(0.0f, look.curvature) : 0.0f);
    if (!look.enabled) {
        param.arenaNebulaIntensity = 0.0f;
        param.arenaPhosphorDecay = 0.0f;
        param.arenaGrainIntensity = 0.0f;
        param.arenaBezelMargin = 0.0f;
        param.arenaBezelRadius = 0.0f;
        param.arenaCurvature = 0.0f;
        param.arenaChromAb = 0.0f;
        param.arenaVignette = 0.0f;
        param.arenaScanlineIntensity = 0.0f;
        return;
    }
    // ブラウン管の歪み・色収差・走査線・周辺減光・枠は、UIを含めた最終提示パスでかける。
    // 被弾やスローの演出値は合成パス側に残るので、基準表現とは独立に重なる。
    param.arenaCurvature = (std::max)(0.0f, look.curvature);
    param.arenaChromAb = (std::clamp)(look.chromAbAmount, 0.0f, 0.05f);
    param.arenaVignette = (std::max)(0.0f, look.vignetteIntensity * (std::max)(look.vignetteScale, 0.0f));
    param.arenaScanlineIntensity = (std::clamp)(look.scanlineIntensity, 0.0f, 1.0f);
    param.arenaScanlineFrequency = kTwoPi * static_cast<float>(WinApp::kRenderHeight) / (std::max)(1.0f, look.scanlinePeriodPixels);
    param.noiseIntensity = (std::max)(param.noiseIntensity, look.noiseIntensity);
    param.arenaGrainIntensity = (std::max)(0.0f, look.grainIntensity);
    param.arenaPhosphorDecay = (std::clamp)(look.phosphorDecay, 0.0f, 0.97f);
    param.arenaNebulaIntensity = (std::max)(0.0f, look.nebulaIntensity);
    param.arenaNebulaScale = (std::max)(0.0001f, look.nebulaScale);
    param.arenaNebulaDrift = look.nebulaDrift;
    param.arenaNebulaColorA = look.nebulaColorA;
    param.arenaNebulaColorB = look.nebulaColorB;
    // 熱が高まるほど、星雲を赤いネオンへ寄せ、流れを速め、周辺減光と色収差を強める。
    const float heat = (std::clamp)(state_.heatTint, 0.0f, 1.5f);
    if (heat > 0.0f) {
        const float t = (std::min)(1.0f, heat);
        auto mix = [t](const Vector3& from, const Vector3& to) {
            return Vector3{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t, from.z + (to.z - from.z) * t};
        };
        param.arenaNebulaColorA = mix(look.nebulaColorA, Vector3{0.78f, 0.02f, 0.12f});
        param.arenaNebulaColorB = mix(look.nebulaColorB, Vector3{0.36f, 0.0f, 0.10f});
        param.arenaNebulaIntensity = (std::max)(0.0f, look.nebulaIntensity) * (1.0f + 1.1f * heat);
        param.arenaNebulaDrift = look.nebulaDrift * (1.0f + 4.0f * heat);
        param.arenaChromAb = (std::clamp)(look.chromAbAmount + 0.006f * heat, 0.0f, 0.05f);
        param.arenaVignette = (std::max)(0.0f, look.vignetteIntensity * (std::max)(look.vignetteScale, 0.0f)) + 0.35f * heat;
    }
    param.arenaBezelMargin = (std::clamp)(look.bezelMargin, 0.0f, 0.2f);
    param.arenaBezelRadius = (std::clamp)(look.bezelRadius, 0.0f, 0.5f);
    param.arenaMaskSoftness = (std::clamp)(look.bezelSoftness, 0.0005f, 0.1f);
}

} // namespace myEngine
