#include "Bloom.h"
#include "PostEffectPanel.h"
#include "WinApp.h"
#include <algorithm>

namespace myEngine {

void Bloom::Initialize(DirectXCommon* dxCommon, SrvManager* srvManager, RtvManager* rtvManager)
{
    dxCommon_ = dxCommon;
    srvManager_ = srvManager;
    constexpr uint32_t kWidth = WinApp::kRenderWidth;
    constexpr uint32_t kHeight = WinApp::kRenderHeight;

    scene_.Initialize(*dxCommon, *srvManager, *rtvManager);
    constants_.Initialize(dxCommon);
    postEffect_.Initialize(dxCommon, &constants_);
    pyramid_.Initialize(dxCommon, srvManager, kWidth, kHeight);
    blur_.Initialize(*dxCommon, *srvManager, *rtvManager, postEffect_);
    random_.Initialize(dxCommon, srvManager, rtvManager, kWidth, kHeight, {0.0f, 0.0f, 0.0f, 1.0f}, false,
                       DirectXCommon::kSceneRenderTargetFormat);
    occlusion_.Initialize(*dxCommon, *srvManager, *rtvManager, {1.0f, 1.0f, 1.0f, 1.0f}, DirectXCommon::kAmbientOcclusionBufferFormat);
    reflection_.Initialize(*dxCommon, *srvManager, *rtvManager, {0.0f, 0.0f, 0.0f, 0.0f}, DirectXCommon::kSceneRenderTargetFormat);
    motionVector_.Initialize(dxCommon, srvManager, rtvManager, kWidth, kHeight, {0.0f, 0.0f, 0.0f, 0.0f}, false,
                             DirectXCommon::kMotionVectorBufferFormat);
    temporal_.Initialize(*dxCommon, *srvManager, *rtvManager);
    // 3D合成とUIをいったん受け、最後にブラウン管の提示パスでバックバッファへ写す。
    present_.Initialize(dxCommon, srvManager, rtvManager, kWidth, kHeight, {0.0f, 0.0f, 0.0f, 1.0f}, false);
    phosphor_.Initialize(*dxCommon, *srvManager, *rtvManager);

    param_ = MakeDefaultPostEffectParam();
    composer_.CaptureBase(param_);
    constants_.Update(param_);
}

void Bloom::Update(const BloomFrameSettings& frameSettings)
{
    if (!composer_.GetState().suppressPostEffectDebugUi &&
        DrawPostEffectPanel(param_, options_, {camera_.GetJitter(), camera_.GetMatrixDelta(), temporal_.IsValid()})) {
        ResetTemporalHistory();
    }

    ApplyPostEffectOptions(options_, param_);
    ApplyWaterSettings(frameSettings.water, param_);
    PostEffectCamera::ApplyProjection(param_);
    if (!options_.temporalAccumulation) {
        temporal_.Invalidate();
    }

    // ピラミッドBloomの表示比較（オフ / 1レベル / Bloomのみ / すべて）。
    const BloomViewSettings& bloomView = frameSettings.bloomView;
    BloomPyramid::SetPresentationView(bloomView.view == 1, bloomView.view == 2 ? bloomView.level : -1);
    if (bloomView.view == 3 && param_.renderDebugMode < 0.5f) {
        param_.renderDebugMode = 2.0f; // Bloomのみ: トーンマップ後のBloomバッファ単体。
    }

    composer_.SetArenaLook(frameSettings.arenaLook);
    if (!composer_.GetState().active) {
        composer_.CaptureBase(param_);
    }
    Recompose();
    timer_ += frameSettings.deltaTime;
    param_.timer = timer_;
}

void Bloom::Recompose()
{
    composer_.Compose(options_, param_);
    constants_.Update(param_);
}

void Bloom::ResetTemporalHistory()
{
    temporal_.Invalidate();
    camera_.ResetJitter(param_);
    param_.temporalHistoryValid = 0.0f;
}

void Bloom::SetGrayscaleEnabled(bool enabled)
{
    composer_.SetGrayscale(enabled);
    Recompose();
}

void Bloom::SetGaussianOverride(float intensity)
{
    composer_.SetGaussianOverride(intensity);
    Recompose();
}

void Bloom::SetTransientPulse(float bloomBoost, float chromAbAmount, const Vector2& center, float radius, float width, float strength)
{
    composer_.SetPulse(bloomBoost, chromAbAmount, center, radius, width, strength);
    Recompose();
}

void Bloom::SetScreenEffectState(const ScreenEffectState& state)
{
    const bool wasActive = composer_.GetState().active;
    if (state.suppressTemporal != composer_.GetState().suppressTemporal) {
        ResetTemporalHistory();
        camera_.ForgetPrevious();
    }
    if (!wasActive) {
        composer_.CaptureBase(param_);
    }
    composer_.SetState(state);
    composer_.Compose(options_, param_);
    if (state.suppressTemporal) {
        param_.temporalEnabled = param_.temporalHistoryValid = param_.temporalJitterEnabled = 0.0f;
        param_.temporalJitter = param_.temporalPreviousJitter = {};
    }
    if (wasActive && !state.active) {
        composer_.CaptureBase(param_);
    }
    constants_.Update(param_);
}

void Bloom::SetDeveloperShowcaseState(const DeveloperShowcaseState& state)
{
    if (showcase_.active != state.active || showcase_.comparisonFreeze != state.comparisonFreeze) {
        ResetTemporalHistory();
        camera_.ForgetPrevious();
    }
    showcase_ = state;
    // シーンのキャプチャ前に設定し、局所エフェクトと最終シーンで同じモードを使う。
    BloomPyramid::SetModeOverride(state.bloomComparisonMode);
}

bool Bloom::IsHistorySuppressed() const
{
    return showcase_.comparisonFreeze || composer_.GetState().suppressTemporal;
}

void Bloom::PreDraw()
{
    if (!showcase_.active) {
        const bool allowed = options_.temporalJitter && !IsHistorySuppressed();
        camera_.ApplyJitter(allowed && options_.temporalAccumulation && options_.HasUsableMotion(param_), options_.temporalJitterScale,
                            param_);
        param_.temporalJitterEnabled = allowed ? 1.0f : 0.0f;
    }
    scene_.Begin();
}

void Bloom::PostDraw()
{
    scene_.End();

    BloomParam frame = MakeFrameParam();
    if (camera_.Update(showcase_.active ? showcase_.camera : nullptr, frame)) {
        ResetTemporalHistory();
        frame.temporalJitter = frame.temporalPreviousJitter = {};
        frame.temporalHistoryValid = 0.0f;
    }
    if (showcase_.comparisonFreeze) {
        frame.temporalEnabled = frame.temporalHistoryValid = frame.temporalJitterEnabled = 0.0f;
    }
    constants_.Update(frame);

    // 以下の解決・フィルタ描画はすべて、深度とブレンドを無効にして描画先全体を上書きする。
    // 解決処理を飛ばしたときだけ、代わりのクリアが必要になる。
    FrameImages images;
    images.scene = scene_.Color();
    images.sceneSrvIndex = scene_.ColorSrvIndex();
    RenderRandom(frame, images);
    RenderMotionVector(frame);
    RenderTemporal(frame, images);
    RenderPhosphor(frame, images);
    RenderOcclusion(frame, images);
    RenderReflection(frame, images);
    RenderBloom(frame, images);
    Composite(frame, images);
}

BloomParam Bloom::MakeFrameParam() const
{
    BloomParam param = param_;
    if (showcase_.active) {
        ApplyShowcase(param);
    } else {
        if (showcase_.renderDebugOverride >= 0) {
            param.renderDebugMode = static_cast<float>((std::clamp)(showcase_.renderDebugOverride, 0, 16));
        }
        if (showcase_.ssaoOverride >= 0) {
            param.ssaoEnabled = showcase_.ssaoOverride != 0 ? 1.0f : 0.0f;
        }
        if (showcase_.ssrOverride >= 0) {
            param.ssrEnabled = showcase_.ssrOverride != 0 ? 1.0f : 0.0f;
        }
        if (showcase_.toneMappingMode >= 0) {
            param.toneMappingMode = static_cast<float>(showcase_.toneMappingMode);
        }
        // 既存のゲームプレイの明滅は、リニア経路では相対的な強調のまま扱う。
        param.bloomGain =
            (std::clamp)(BloomPyramid::GetPresentationGainScale(param.bloomScatter) * param.bloomGain * composer_.GetBloomGainScale(), 0.0f,
                         4.0f);
    }
    param.bloomMode = static_cast<uint32_t>(BloomPyramid::EffectiveMode(param));
    return param;
}

void Bloom::ApplyShowcase(BloomParam& param) const
{
    param.threshold = showcase_.threshold;
    param.intensity = showcase_.intensity;
    param.exposure = showcase_.exposure;
    param.toneMappingMode = showcase_.toneMappingMode < 0 ? 1.0f : static_cast<float>(showcase_.toneMappingMode);
    param.renderDebugMode = static_cast<float>(showcase_.diagnostic == 3 ? 2 : showcase_.diagnostic);
    param.isGrayscale = param.isInverted = 0.0f;
    param.vignetteIntensity = param.distortionAmount = param.chromAbAmount = 0.0f;
    param.noiseIntensity = param.scanlineIntensity = param.curvature = param.glitchAmount = 0.0f;
    param.gaussianIntensity = param.fullScreenBoxBlurBlend = param.boxBlurIntensity = 0.0f;
    param.outlineWidth = param.outlineBloomIntensity = param.depthOutlineEnabled = 0.0f;
    param.shockwaveStrength = param.radialBlurIntensity = param.dissolveThreshold = 0.0f;
    param.randomIntensity = param.randomGrayscalePreview = 0.0f;
    param.ssaoEnabled = param.ssrEnabled = param.depthFogEnabled = 0.0f;
    param.temporalEnabled = param.temporalHistoryValid = param.motionVectorEnabled = 0.0f;
    param.temporalJitterEnabled = 0.0f;
    param.bloomSoftKnee = showcase_.bloomSoftKnee;
    param.bloomScatter = showcase_.bloomScatter;
    param.bloomRadius = showcase_.bloomRadius;
    param.bloomGain = showcase_.bloomGain;
}

void Bloom::RenderRandom(const BloomParam& param, FrameImages& images)
{
    if (param.randomGrayscalePreview <= 0.5f && param.randomIntensity <= 0.0f) {
        return;
    }
    RenderTo(*dxCommon_, random_, [&] {
        postEffect_.Draw(PipelineId::RandomHdr, images.scene);
    });
    images.SetScene(random_);
}

void Bloom::RenderMotionVector(const BloomParam& param)
{
    if (param.motionVectorEnabled < 0.5f) {
        ClearTexture(*dxCommon_, motionVector_);
        return;
    }
    RenderTo(*dxCommon_, motionVector_, [&] {
        postEffect_.DrawMotionVectorResolve(scene_.Depth());
    });
}

void Bloom::RenderTemporal(BloomParam& param, FrameImages& images)
{
    const bool enabled = !showcase_.active && !IsHistorySuppressed() && options_.temporalAccumulation && options_.HasUsableMotion(param_);
    if (!enabled) {
        temporal_.Invalidate();
        param.temporalHistoryValid = 0.0f;
        constants_.Update(param);
        return;
    }
    param.temporalHistoryValid = temporal_.IsValid() ? 1.0f : 0.0f;
    constants_.Update(param);
    images.SetScene(temporal_.Render(images.scene, [&](D3D12_GPU_DESCRIPTOR_HANDLE history) {
        postEffect_.DrawTemporalResolve(images.scene, history, scene_.Depth(), scene_.Normal(), scene_.Material(),
                                        motionVector_.GetGPUHandle());
    }));
    param.temporalHistoryValid = 1.0f;
    constants_.Update(param);
}

void Bloom::RenderPhosphor(const BloomParam& param, FrameImages& images)
{
    if (param.arenaPhosphorDecay <= 0.0f || showcase_.active || showcase_.comparisonFreeze || !options_.motionVector) {
        phosphor_.Invalidate();
        return;
    }
    images.SetScene(phosphor_.Render(images.scene, [&](D3D12_GPU_DESCRIPTOR_HANDLE history) {
        postEffect_.DrawPhosphorPersistence(images.scene, history, motionVector_.GetGPUHandle());
    }));
}

void Bloom::RenderOcclusion(const BloomParam& param, FrameImages& images)
{
    images.occlusion = occlusion_.Render(
        param.ssaoEnabled > 0.5f, options_.ssaoDenoise,
        [&] {
            postEffect_.DrawSSAOResolve(scene_.Depth(), scene_.Normal(), scene_.Material());
        },
        [&](D3D12_GPU_DESCRIPTOR_HANDLE resolved) {
            postEffect_.DrawSSAODenoise(resolved, scene_.Depth(), scene_.Normal(), scene_.Material());
        });
}

void Bloom::RenderReflection(const BloomParam& param, FrameImages& images)
{
    images.reflection = reflection_.Render(
        param.ssrEnabled > 0.5f, options_.ssrDenoise,
        [&] {
            postEffect_.DrawSSRResolve(images.scene, scene_.Depth(), scene_.Normal(), scene_.Material());
        },
        [&](D3D12_GPU_DESCRIPTOR_HANDLE resolved) {
            postEffect_.DrawSSRDenoise(resolved, scene_.Depth(), scene_.Normal(), scene_.Material());
        });
}

void Bloom::RenderBloom(const BloomParam& param, FrameImages& images)
{
    constexpr uint32_t kLegacyMode = 1;
    const bool wholeScreen = param.gaussianIntensity > 0.0f || param.fullScreenBoxBlurBlend > 0.0f;
    if (param.bloomMode > kLegacyMode && !wholeScreen) {
        images.bloom = srvManager_->GetGPUDescriptorHandle(pyramid_.Render(images.sceneSrvIndex, param, scene_.MaterialSrvIndex()));
        images.bloomSource = srvManager_->GetGPUDescriptorHandle(pyramid_.GetExtractSrvIndex());
        return;
    }
    images.bloom = blur_.GetResult();
    if (param.bloomMode == kLegacyMode || wholeScreen) {
        // 旧方式（Legacy）と、ブルームとは別の画面全体のぼかしでは、従来のフィルターを使う。
        blur_.Render(images.scene, scene_.Material(), wholeScreen);
        images.bloomSource = blur_.GetSource();
    } else {
        blur_.Clear();
        images.bloomSource = images.bloom;
    }
}

void Bloom::Composite(const BloomParam& param, const FrameImages& images)
{
    // 以後のUI描画もこの中間画像へ重ね、PresentToBackBufferで画面全体へブラウン管処理をかける。
    TransitionResource(dxCommon_->GetList().Get(), present_.GetResource(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                       D3D12_RESOURCE_STATE_RENDER_TARGET);
    dxCommon_->SetPresentTarget(present_.GetRTVHandle());
    dxCommon_->ClearRenderTarget(present_.GetRTVHandle(), present_.GetClearColor().data());
    dxCommon_->SetViewport(present_.GetWidth(), present_.GetHeight());
    presentTargetActive_ = true;

    lastCompositeParams_ = param;
    const bool showBloomSource = showcase_.active && showcase_.diagnostic == 3;
    postEffect_.DrawComposite(images.scene, showBloomSource ? images.bloomSource : images.bloom, scene_.Depth(), scene_.Normal(),
                              images.reflection, scene_.Material(), images.occlusion, motionVector_.GetGPUHandle());
}

void Bloom::PresentToBackBuffer()
{
    if (!presentTargetActive_) {
        return;
    }
    presentTargetActive_ = false;
    TransitionResource(dxCommon_->GetList().Get(), present_.GetResource(), D3D12_RESOURCE_STATE_RENDER_TARGET,
                       D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    dxCommon_->SetBackBuffer();
    dxCommon_->SetViewport(WinApp::kRenderWidth, WinApp::kRenderHeight);
    constants_.Update(lastCompositeParams_);
    postEffect_.DrawCrtPresent(present_.GetGPUHandle());
}

} // namespace myEngine
