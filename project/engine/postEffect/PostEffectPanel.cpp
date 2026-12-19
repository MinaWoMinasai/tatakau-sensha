#include "PostEffectPanel.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace myEngine {

#ifdef USE_IMGUI
namespace {
/// @brief すべて初めの値へ戻す。輪郭は、太さを上げたらすぐ見える値にしておく。
void ResetToDefault(BloomParam& param, PostEffectOptions& options)
{
    const float timer = param.timer;
    param = MakeDefaultPostEffectParam();
    param.timer = timer;
    param.outlineThreshold = 0.5f;
    param.outlineColor = {1.0f, 1.0f, 1.0f};
    param.outlineBloomWidth = 6.0f;
    options = {};
}

void DrawBloomAndScreen(BloomParam& param, PostEffectOptions& options)
{
    ImGui::Text("HDR Output");
    ImGui::DragFloat("Exposure", &param.exposure, 0.01f, 0.01f, 10.0f);
    int toneMode = static_cast<int>(param.toneMappingMode);
    const char* toneModes[] = {"Reinhard", "Legacy ACES", "Neon RGB shoulder"};
    if (ImGui::Combo("Tone mapping", &toneMode, toneModes, IM_ARRAYSIZE(toneModes))) {
        param.toneMappingMode = static_cast<float>(toneMode);
    }
    ImGui::DragFloat("HDR White Point", &param.hdrWhitePoint, 0.1f, 1.0f, 32.0f);
    ImGui::DragFloat("Threshold", &param.threshold, 0.01f, 0.0f, 20.0f);
    int bloomMode = static_cast<int>(param.bloomMode);
    const char* bloomModes[] = {"Off", "Legacy", "New Quality", "New Light"};
    if (ImGui::Combo("Bloom presentation", &bloomMode, bloomModes, IM_ARRAYSIZE(bloomModes))) {
        param.bloomMode = static_cast<uint32_t>(bloomMode);
    }
    if (ImGui::Button("Recommended visible neon Bloom")) {
        ApplyVisibleNeonBloomPreset(param);
    }
    ImGui::TextWrapped(
        "Bloom settings only: retain the source core and add a visible colored halo. Exposure and tone mapping stay unchanged.");
    ImGui::DragFloat("New bloom gain (linear)", &param.bloomGain, 0.005f, 0.0f, 2.0f);
    ImGui::SliderFloat("Soft knee", &param.bloomSoftKnee, 0.0f, 1.0f);
    ImGui::SliderFloat("Coarse glow scatter", &param.bloomScatter, 0.0f, 0.9f);
    ImGui::SliderFloat("Glow radius (texels per level)", &param.bloomRadius, 0.25f, 2.0f);
    ImGui::DragFloat("Intensity", &options.bloomIntensity, 0.01f);
    ImGui::DragFloat("Vignette Intensity", &param.vignetteIntensity, 0.01f);
    ImGui::DragFloat("Vignette Scale", &param.vignetteScale, 0.01f);
    ImGui::DragFloat("Distortion Amount", &options.distortionAmount, 0.001f);
    ImGui::DragFloat("ChromAb Amount", &options.chromAbAmount, 0.001f);
    ImGui::DragFloat("Noise", &param.noiseIntensity, 0.01f);
    ImGui::DragFloat("Scanline Intensity", &param.scanlineIntensity, 0.01f);
    ImGui::DragFloat("Scanline Frequency", &param.scanlineFrequency, 0.01f);
    ImGui::DragFloat("Curvature", &param.curvature, 0.001f);
    ImGui::DragFloat("Border Sharp", &param.borderSharp, 0.1f);
    ImGui::DragFloat("Glitch Amount", &param.glitchAmount, 0.001f);
    const char* smoothingModes[] = {"Off", "Gaussian Blur", "5x5 Box Filter"};
    ImGui::Combo("Full-Screen Smoothing Filter", &options.smoothing, smoothingModes, IM_ARRAYSIZE(smoothingModes));
    ImGui::DragFloat("Gaussian Blur Blend", &options.gaussianBlend, 0.01f, 0.0f, 1.0f);
    ImGui::DragFloat("5x5 Box Filter Blend", &options.boxBlurBlend, 0.01f, 0.0f, 1.0f);
    ImGui::DragFloat("Final 3x3 Box Smoothing Blend", &param.boxBlurIntensity, 0.01f, 0.0f, 1.0f);
    ImGui::DragFloat("Final 3x3 Box Smoothing Radius", &param.boxBlurRadius, 0.1f, 0.0f, 8.0f);
}

void DrawScreenEffects(BloomParam& param, PostEffectOptions& options)
{
    ImGui::Separator();
    ImGui::Text("New Effects");

    // --- Radial Blur（放射状ブラー） ---
    ImGui::Text("Radial Blur");
    ImGui::DragFloat2("Radial Center", &param.radialBlurCenter.x, 0.005f, 0.0f, 1.0f);
    ImGui::DragFloat("Radial Width", &param.radialBlurWidth, 0.001f, 0.0f, 0.1f);
    ImGui::DragFloat("Radial Intensity", &param.radialBlurIntensity, 0.01f, 0.0f, 1.0f);

    // --- Dissolve (ディゾルブ) ---
    ImGui::DragFloat("Dissolve Progress", &param.dissolveThreshold, 0.01f, 0.0f, 1.0f);
    ImGui::ColorEdit3("Dissolve Edge Color", &param.dissolveEdgeColor.x);
    ImGui::DragFloat("Dissolve Edge Width", &param.dissolveEdgeWidth, 0.001f, 0.0f, 0.25f);
    ImGui::DragFloat("Dissolve Noise Scale", &param.dissolveNoiseScale, 1.0f, 1.0f, 400.0f);
    ImGui::DragFloat("Dissolve Noise Speed", &param.dissolveNoiseSpeed, 0.01f, 0.0f, 10.0f);

    ImGui::Separator();
    ImGui::Text("Random GPU Noise");
    bool randomPreview = param.randomGrayscalePreview > 0.5f;
    if (ImGui::Checkbox("Random Grayscale Preview", &randomPreview)) {
        param.randomGrayscalePreview = randomPreview ? 1.0f : 0.0f;
    }
    ImGui::DragFloat("Random Multiply Intensity", &param.randomIntensity, 0.01f, 0.0f, 1.0f);
    ImGui::DragFloat("Random Scale", &param.randomScale, 1.0f, 1.0f, 1000.0f);
    ImGui::DragFloat("Random Time Seed Speed", &param.randomTimeScale, 0.1f, 0.0f, 60.0f);

    // --- Outline (アウトライン) ---
    ImGui::DragFloat("Outline Width", &param.outlineWidth, 0.1f, 0.0f, 10.0f);
    ImGui::DragFloat("Outline Threshold", &param.outlineThreshold, 0.01f, 0.0f, 2.0f);
    ImGui::Checkbox("Depth Outline", &options.depthOutline);
    ImGui::DragFloat("Depth Outline Scale", &param.depthOutlineScale, 0.01f, 0.01f, 10.0f);
    // Vector3がfloat[3]として解釈されるようにポインタを渡す
    ImGui::ColorEdit3("Outline Color", &param.outlineColor.x);
}

void DrawDebugView(BloomParam& param, PostEffectOptions& options)
{
    ImGui::Separator();
    ImGui::Text("Render Target Debug");
    const char* renderDebugModes[] = {
        "Final",         "Scene Color",    "Bloom Only",    "Linear Depth",      "Depth Edge",         "Depth-derived Normal",
        "Normal Buffer", "SSAO",           "SSR",           "SSR Mask",          "Material Roughness", "Material Metallic",
        "Material AO",   "Material Class", "Motion Vector", "Motion Diagnostic", "Temporal Source"};
    ImGui::Combo("Debug View", &options.debugView, renderDebugModes, IM_ARRAYSIZE(renderDebugModes));
    ImGui::DragFloat("Linear Depth Range", &param.linearDepthDebugRange, 10.0f, 1.0f, 5000.0f);
    ImGui::DragFloat("Depth Normal Scale", &param.depthNormalScale, 0.001f, 0.001f, 0.25f);
}

void DrawAmbientOcclusion(BloomParam& param, PostEffectOptions& options)
{
    ImGui::Separator();
    ImGui::Text("SSAO");
    ImGui::Checkbox("Enable SSAO", &options.ssao);
    ImGui::DragFloat("SSAO Radius", &param.ssaoRadius, 0.5f, 1.0f, 96.0f);
    ImGui::DragFloat("SSAO Intensity", &param.ssaoIntensity, 0.01f, 0.0f, 3.0f);
    ImGui::DragFloat("SSAO Bias", &param.ssaoBias, 0.01f, 0.0f, 5.0f);
    ImGui::DragFloat("SSAO Power", &param.ssaoPower, 0.01f, 0.1f, 4.0f);
    ImGui::DragFloat("SSAO Samples", &param.ssaoSampleCount, 1.0f, 1.0f, 16.0f);
    ImGui::DragFloat("SSAO Normal Influence", &param.ssaoNormalInfluence, 0.01f, 0.0f, 1.0f);
    ImGui::DragFloat("SSAO Distance Falloff", &param.ssaoDistanceFalloff, 0.5f, 1.0f, 200.0f);
    ImGui::Checkbox("Enable SSAO Denoise", &options.ssaoDenoise);
    ImGui::DragFloat("SSAO Denoise Radius", &param.ssaoDenoiseRadius, 0.1f, 0.0f, 8.0f);
    ImGui::DragFloat("SSAO Denoise Depth Sigma", &param.ssaoDenoiseDepthSigma, 1.0f, 1.0f, 200.0f);
    ImGui::DragFloat("SSAO Denoise Normal Sigma", &param.ssaoDenoiseNormalSigma, 0.5f, 0.0f, 80.0f);
}

void DrawReflection(BloomParam& param, PostEffectOptions& options)
{
    ImGui::Separator();
    ImGui::Text("SSR");
    ImGui::Checkbox("Enable SSR", &options.ssr);
    ImGui::DragFloat("SSR Intensity", &param.ssrIntensity, 0.01f, 0.0f, 1.0f);
    ImGui::DragFloat("SSR Max Distance", &param.ssrMaxDistance, 5.0f, 1.0f, 2500.0f);
    ImGui::DragFloat("SSR Thickness", &param.ssrThickness, 0.1f, 0.01f, 40.0f);
    ImGui::DragFloat("SSR Steps", &param.ssrStepCount, 1.0f, 1.0f, 48.0f);
    ImGui::DragFloat("SSR Stride", &param.ssrStride, 0.01f, 0.1f, 4.0f);
    ImGui::DragFloat("SSR Fresnel Power", &param.ssrFresnelPower, 0.01f, 0.1f, 8.0f);
    ImGui::DragFloat("SSR Edge Fade", &param.ssrEdgeFade, 0.001f, 0.001f, 0.3f);
    ImGui::DragFloat("SSR Depth Fade", &param.ssrDepthFade, 10.0f, 10.0f, 5000.0f);
    ImGui::DragFloat("SSR Normal Fade", &param.ssrNormalFade, 0.01f, 0.0f, 1.0f);
    ImGui::DragFloat("SSR Mask Power", &param.ssrMaskPower, 0.01f, 0.1f, 4.0f);
    ImGui::DragFloat("SSR Blur Radius", &param.ssrBlurRadius, 0.1f, 0.0f, 16.0f);
    ImGui::Checkbox("Enable SSR Denoise", &options.ssrDenoise);
    ImGui::DragFloat("SSR Denoise Radius", &param.ssrDenoiseRadius, 0.1f, 0.0f, 8.0f);
    ImGui::DragFloat("SSR Denoise Depth Sigma", &param.ssrDenoiseDepthSigma, 1.0f, 1.0f, 200.0f);
    ImGui::DragFloat("SSR Denoise Normal Sigma", &param.ssrDenoiseNormalSigma, 0.5f, 0.0f, 80.0f);
}

/// @return 前のフレームの履歴を捨てるべきなら true。
bool DrawTemporal(BloomParam& param, PostEffectOptions& options, const PostEffectTemporalStatus& temporal)
{
    bool resetHistory = false;
    ImGui::Separator();
    ImGui::Text("Motion Vector");
    ImGui::Checkbox("Enable Motion Vector", &options.motionVector);
    ImGui::DragFloat("Motion Vector Scale", &param.motionVectorScale, 0.01f, -1.0f, 8.0f);
    ImGui::DragFloat("Motion Vector Debug Scale", &param.motionVectorDebugScale, 1.0f, 1.0f, 500.0f);
    ImGui::Text("Motion matrix delta: %.6f", temporal.matrixDelta);
    ImGui::Text("Set Motion Vector Scale to -1.0 or choose Motion Diagnostic to test the RT path.");

    ImGui::Separator();
    ImGui::Text("Temporal");
    if (ImGui::Checkbox("Enable Temporal Accumulation", &options.temporalAccumulation)) {
        resetHistory = true;
    }
    if (ImGui::Checkbox("Enable TAA Camera Jitter", &options.temporalJitter)) {
        resetHistory = true;
    }
    ImGui::DragFloat("Temporal History Blend", &param.temporalBlendFactor, 0.01f, 0.0f, 0.98f);
    ImGui::DragFloat("Temporal Motion Rejection", &param.temporalMotionRejection, 0.5f, 0.0f, 96.0f);
    if (ImGui::DragFloat("Temporal Jitter Scale", &options.temporalJitterScale, 0.01f, 0.0f, 2.0f)) {
        resetHistory = true;
    }
    ImGui::Text("TAA jitter: %.6f, %.6f", temporal.jitter.x, temporal.jitter.y);
    ImGui::Text("Temporal history: %s", temporal.hasHistory ? "valid" : "reset");
    if (ImGui::Button("Reset Temporal History")) {
        resetHistory = true;
    }
    return resetHistory;
}

void DrawDepthFog(BloomParam& param, PostEffectOptions& options)
{
    ImGui::Separator();
    ImGui::Text("Depth Fog");
    ImGui::Checkbox("Enable Depth Fog", &options.depthFog);
    ImGui::ColorEdit3("Depth Fog Color", &param.depthFogColor.x);
    ImGui::DragFloat("Depth Fog Start", &param.depthFogStart, 5.0f, 0.0f, 5000.0f);
    ImGui::DragFloat("Depth Fog End", &param.depthFogEnd, 5.0f, 1.0f, 5000.0f);
    ImGui::DragFloat("Depth Fog Density", &param.depthFogDensity, 0.0001f, 0.0f, 0.02f, "%.4f");
    ImGui::DragFloat("Depth Fog Max Opacity", &param.depthFogMaxOpacity, 0.01f, 0.0f, 1.0f);
}
} // namespace
#endif

bool DrawPostEffectPanel([[maybe_unused]] BloomParam& param, [[maybe_unused]] PostEffectOptions& options,
                         [[maybe_unused]] const PostEffectTemporalStatus& temporal)
{
#ifdef USE_IMGUI
    ImGui::Begin("BloomAndVignette");
    DrawBloomAndScreen(param, options);
    DrawScreenEffects(param, options);
    DrawDebugView(param, options);
    DrawAmbientOcclusion(param, options);
    DrawReflection(param, options);
    bool resetHistory = DrawTemporal(param, options, temporal);
    DrawDepthFog(param, options);
    ImGui::Separator();

    ImGui::Checkbox("Grayscale", &options.grayscale);
    ImGui::Checkbox("Invert Color", &options.inverted);

    // リセットボタン
    if (ImGui::Button("Reset")) {
        ResetToDefault(param, options);
        resetHistory = true;
    }

    ImGui::End();
    return resetHistory;
#else
    return false;
#endif
}

} // namespace myEngine
