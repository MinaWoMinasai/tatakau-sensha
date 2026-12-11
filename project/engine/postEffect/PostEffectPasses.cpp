#include "PostEffectPasses.h"
#include "PostEffect.h"
#include "WinApp.h"

namespace myEngine {

void HistoryBuffer::Initialize(DirectXCommon& dxCommon, SrvManager& srvManager, RtvManager& rtvManager)
{
    dxCommon_ = &dxCommon;
    for (RenderTexture& texture : textures_) {
        texture.Initialize(&dxCommon, &srvManager, &rtvManager, WinApp::kRenderWidth, WinApp::kRenderHeight, {0.0f, 0.0f, 0.0f, 1.0f},
                           false, DirectXCommon::kSceneRenderTargetFormat);
    }
}

void DenoisedPass::Initialize(DirectXCommon& dxCommon, SrvManager& srvManager, RtvManager& rtvManager,
                              const std::array<float, 4>& clearColor, DXGI_FORMAT format)
{
    dxCommon_ = &dxCommon;
    for (RenderTexture* texture : {&resolved_, &denoised_}) {
        texture->Initialize(&dxCommon, &srvManager, &rtvManager, WinApp::kRenderWidth, WinApp::kRenderHeight, clearColor, false, format);
    }
}

void HalfSizeBlur::Initialize(DirectXCommon& dxCommon, SrvManager& srvManager, RtvManager& rtvManager, PostEffect& postEffect)
{
    dxCommon_ = &dxCommon;
    postEffect_ = &postEffect;
    for (RenderTexture* texture : {&source_, &result_, &work_}) {
        texture->Initialize(&dxCommon, &srvManager, &rtvManager, WinApp::kRenderWidth / 2, WinApp::kRenderHeight / 2,
                            {0.0f, 0.0f, 0.0f, 1.0f}, false, DirectXCommon::kSceneRenderTargetFormat);
    }
}

void HalfSizeBlur::Render(D3D12_GPU_DESCRIPTOR_HANDLE scene, D3D12_GPU_DESCRIPTOR_HANDLE material, bool wholeScreen)
{
    RenderTo(*dxCommon_, source_, [&] {
        if (wholeScreen) {
            postEffect_->Draw(PipelineId::BloomDownsampleHdr, scene);
        } else {
            postEffect_->DrawBloomExtract(scene, material);
        }
    });
    RenderTo(*dxCommon_, result_, [&] {
        postEffect_->Draw(PipelineId::BloomDownsampleHdr, source_.GetGPUHandle());
    });
    RenderTo(*dxCommon_, work_, [&] {
        postEffect_->Draw(PipelineId::BloomBlurHHdr, result_.GetGPUHandle());
    });
    RenderTo(*dxCommon_, result_, [&] {
        postEffect_->Draw(PipelineId::BloomBlurVHdr, work_.GetGPUHandle());
    });
}

} // namespace myEngine
