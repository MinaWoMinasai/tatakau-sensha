#include "PostEffectOptions.h"
#include "Calculation.h"
#include "WinApp.h"
#include <algorithm>
#include <cmath>

namespace myEngine {
namespace {
// 動きベクトルの診断の表示。この表示の間は、前のフレームと重ねない。
constexpr int kMotionDiagnosticView = 15;
constexpr int kLastDebugView = 16;
} // namespace

bool PostEffectOptions::HasUsableMotion(const BloomParam& param) const
{
    return motionVector && param.motionVectorScale >= 0.0f && debugView != kMotionDiagnosticView;
}

void ApplyVisibleNeonBloomPreset(BloomParam& param)
{
    // フィルタをかけない芯は残し、正規化した粗いレベルに見えるハローを付ける。
    param.bloomMode = 2;
    param.threshold = 0.65f;
    param.bloomSoftKnee = 0.5f;
    param.bloomScatter = 0.55f;
    param.bloomRadius = 0.9f;
    param.bloomGain = 0.55f;
}

BloomParam MakeDefaultPostEffectParam()
{
    BloomParam param{};
    ApplyVisibleNeonBloomPreset(param);
    param.intensity = 0.35f;
    param.vignetteIntensity = 0.0f;
    param.vignetteScale = 0.0f;
    param.chromAbAmount = 0.0f;
    param.distortionAmount = 0.0f;
    param.noiseIntensity = 0.0f;
    param.scanlineIntensity = 0.0f;
    param.scanlineFrequency = 0.0f;
    param.curvature = 0.0f;
    param.borderSharp = 0.0f;
    param.glitchAmount = 0.00f;
    param.gaussianIntensity = 0.0f;
    param.boxBlurIntensity = 0.0f;
    param.boxBlurRadius = 1.0f;
    param.fullScreenBoxBlurBlend = 0.0f;
    param.depthOutlineEnabled = 1.0f;
    param.depthNearClip = 0.1f;
    param.depthFarClip = 5000.0f;
    param.depthOutlineScale = 1.0f;
    param.shockwaveCenter = {0.5f, 0.5f};
    param.shockwaveRadius = 0.0f;
    param.shockwaveWidth = 0.05f;
    param.shockwaveStrength = 0.0f;
    param.radialBlurCenter = {0.5f, 0.5f};
    param.radialBlurWidth = 0.01f;
    param.radialBlurIntensity = 0.0f;
    param.dissolveEdgeColor = {1.0f, 0.4f, 0.3f};
    param.dissolveEdgeWidth = 0.03f;
    param.dissolveNoiseScale = 100.0f;
    param.dissolveNoiseSpeed = 0.0f;
    param.randomIntensity = 0.0f;
    param.randomScale = 160.0f;
    param.randomTimeScale = 8.0f;
    param.randomGrayscalePreview = 0.0f;
    param.exposure = 1.0f;
    param.toneMappingMode = 1.0f;
    param.hdrWhitePoint = 11.2f;
    param.renderDebugMode = 0.0f;
    param.linearDepthDebugRange = 800.0f;
    param.depthNormalScale = 0.035f;
    param.depthFogEnabled = 0.0f;
    param.depthFogColor = {0.62f, 0.78f, 0.84f};
    param.depthFogStart = 180.0f;
    param.depthFogEnd = 1400.0f;
    param.depthFogDensity = 0.0012f;
    param.depthFogMaxOpacity = 0.55f;
    param.ssaoEnabled = 1.0f;
    param.ssaoRadius = 18.0f;
    param.ssaoIntensity = 0.55f;
    param.ssaoBias = 0.08f;
    param.ssaoPower = 1.25f;
    param.ssaoSampleCount = 12.0f;
    param.ssaoNormalInfluence = 0.65f;
    param.ssaoDistanceFalloff = 22.0f;
    param.ssaoDenoiseEnabled = 1.0f;
    param.ssaoDenoiseRadius = 2.0f;
    param.ssaoDenoiseDepthSigma = 24.0f;
    param.ssaoDenoiseNormalSigma = 18.0f;
    param.ssrViewMatrix = MakeIdentity4x4();
    const float aspectRatio = static_cast<float>(WinApp::kRenderWidth) / static_cast<float>(WinApp::kRenderHeight);
    const float tanHalfFovY = std::tan(0.45f * 0.5f);
    param.ssrProjectionScale = {aspectRatio * tanHalfFovY, tanHalfFovY};
    param.ssrEnabled = 1.0f;
    param.ssrIntensity = 0.32f;
    param.ssrMaxDistance = 420.0f;
    param.ssrThickness = 2.5f;
    param.ssrStepCount = 28.0f;
    param.ssrStride = 1.0f;
    param.ssrFresnelPower = 2.2f;
    param.ssrEdgeFade = 0.075f;
    param.ssrDepthFade = 1800.0f;
    param.ssrNormalFade = 0.85f;
    param.ssrMaskPower = 1.0f;
    param.ssrBlurRadius = 3.5f;
    param.ssrDenoiseEnabled = 1.0f;
    param.ssrDenoiseRadius = 2.0f;
    param.ssrDenoiseDepthSigma = 28.0f;
    param.ssrDenoiseNormalSigma = 20.0f;
    param.motionCurrentViewProjection = MakeIdentity4x4();
    param.motionPreviousViewProjection = MakeIdentity4x4();
    param.motionInverseCurrentViewProjection = MakeIdentity4x4();
    param.motionVectorEnabled = 1.0f;
    param.motionVectorScale = 1.0f;
    param.motionVectorDebugScale = 80.0f;
    param.temporalEnabled = 1.0f;
    param.temporalHistoryValid = 0.0f;
    param.temporalBlendFactor = 0.88f;
    param.temporalMotionRejection = 24.0f;
    param.temporalJitter = {0.0f, 0.0f};
    param.temporalPreviousJitter = {0.0f, 0.0f};
    param.temporalJitterEnabled = 1.0f;
    param.temporalJitterScale = 1.0f;
    param.waterDiagnosticsEnabled = 0.0f;
    param.waterTaaEnabled = 1.0f;
    param.waterBloomEnabled = 1.0f;
    param.waterHistoryWeight = 0.08f;
    param.waterDebugMode = 0.0f;
    return param;
}

void ApplyPostEffectOptions(PostEffectOptions& options, BloomParam& param)
{
    options.debugView = (std::clamp)(options.debugView, 0, kLastDebugView);
    param.isInverted = options.inverted ? 1.0f : 0.0f;
    param.depthOutlineEnabled = options.depthOutline ? 1.0f : 0.0f;
    param.depthFogEnabled = options.depthFog ? 1.0f : 0.0f;
    param.ssaoEnabled = options.ssao ? 1.0f : 0.0f;
    param.ssaoSampleCount = (std::clamp)(param.ssaoSampleCount, 1.0f, 16.0f);
    param.ssaoRadius = (std::max)(param.ssaoRadius, 0.0f);
    param.ssaoIntensity = (std::max)(param.ssaoIntensity, 0.0f);
    param.ssaoDistanceFalloff = (std::max)(param.ssaoDistanceFalloff, 0.001f);
    param.ssaoDenoiseEnabled = options.ssaoDenoise ? 1.0f : 0.0f;
    param.ssaoDenoiseRadius = (std::max)(param.ssaoDenoiseRadius, 0.0f);
    param.ssaoDenoiseDepthSigma = (std::max)(param.ssaoDenoiseDepthSigma, 0.001f);
    param.ssaoDenoiseNormalSigma = (std::max)(param.ssaoDenoiseNormalSigma, 0.0f);
    param.ssrEnabled = options.ssr ? 1.0f : 0.0f;
    param.ssrStepCount = (std::clamp)(param.ssrStepCount, 1.0f, 48.0f);
    param.ssrStride = (std::max)(param.ssrStride, 0.1f);
    param.ssrThickness = (std::max)(param.ssrThickness, 0.01f);
    param.ssrMaxDistance = (std::max)(param.ssrMaxDistance, 1.0f);
    param.ssrMaskPower = (std::max)(param.ssrMaskPower, 0.1f);
    param.ssrBlurRadius = (std::max)(param.ssrBlurRadius, 0.0f);
    param.ssrDenoiseEnabled = options.ssrDenoise ? 1.0f : 0.0f;
    param.ssrDenoiseRadius = (std::max)(param.ssrDenoiseRadius, 0.0f);
    param.ssrDenoiseDepthSigma = (std::max)(param.ssrDenoiseDepthSigma, 0.001f);
    param.ssrDenoiseNormalSigma = (std::max)(param.ssrDenoiseNormalSigma, 0.0f);
    param.motionVectorEnabled = options.motionVector ? 1.0f : 0.0f;
    param.motionVectorScale = (std::clamp)(param.motionVectorScale, -1.0f, 8.0f);
    param.motionVectorDebugScale = (std::max)(param.motionVectorDebugScale, 1.0f);
    param.temporalEnabled = options.temporalAccumulation ? 1.0f : 0.0f;
    param.temporalBlendFactor = (std::clamp)(param.temporalBlendFactor, 0.0f, 0.98f);
    param.temporalMotionRejection = (std::max)(param.temporalMotionRejection, 0.0f);
    options.temporalJitterScale = (std::clamp)(options.temporalJitterScale, 0.0f, 2.0f);
    param.temporalJitterEnabled = options.temporalJitter ? 1.0f : 0.0f;
    param.temporalJitterScale = options.temporalJitterScale;
    param.renderDebugMode =
        static_cast<float>(options.motionVector && param.motionVectorScale < -0.5f ? kMotionDiagnosticView : options.debugView);
}

void ApplyWaterSettings(const WaterPostProcessSettings& water, BloomParam& param)
{
    param.waterDiagnosticsEnabled = water.diagnosticsEnabled ? 1.0f : 0.0f;
    param.waterTaaEnabled = water.taaEnabled ? 1.0f : 0.0f;
    param.waterBloomEnabled = water.bloomEnabled ? 1.0f : 0.0f;
    param.waterHistoryWeight = (std::clamp)(water.historyWeight, 0.0f, 0.10f);
    param.waterDebugMode = static_cast<float>((std::clamp)(water.debugMode, 0, 5));
}

} // namespace myEngine
