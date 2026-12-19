#include "SceneTargets.h"
#include "DirectXCommon.h"
#include "ResourceTransition.h"
#include "WinApp.h"

namespace myEngine {

void SceneTargets::Initialize(DirectXCommon& dxCommon, SrvManager& srvManager, RtvManager& rtvManager)
{
    dxCommon_ = &dxCommon;
    constexpr uint32_t kWidth = WinApp::kRenderWidth;
    constexpr uint32_t kHeight = WinApp::kRenderHeight;
    color_.Initialize(&dxCommon, &srvManager, &rtvManager, kWidth, kHeight, {0.0f, 0.0f, 0.0f, 1.0f}, true,
                      DirectXCommon::kSceneRenderTargetFormat);
    normal_.Initialize(&dxCommon, &srvManager, &rtvManager, kWidth, kHeight, {0.5f, 0.5f, 1.0f, 0.0f}, false,
                       DirectXCommon::kNormalBufferFormat);
    material_.Initialize(&dxCommon, &srvManager, &rtvManager, kWidth, kHeight, {1.0f, 0.0f, 1.0f, 0.0f}, false,
                         DirectXCommon::kMaterialBufferFormat);
}

void SceneTargets::Begin()
{
    auto commandList = dxCommon_->GetList();
    TransitionResource(commandList.Get(), color_.GetDepthResource(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                       D3D12_RESOURCE_STATE_DEPTH_WRITE);
    for (RenderTexture* target : {&color_, &normal_, &material_}) {
        TransitionResource(commandList.Get(), target->GetResource(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                           D3D12_RESOURCE_STATE_RENDER_TARGET);
    }

    dxCommon_->SetRenderTargets(color_.GetRTVHandle(), normal_.GetRTVHandle(), material_.GetRTVHandle(), color_.GetDSVHandle());
    commandList->ClearDepthStencilView(color_.GetDSVHandle(), D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
    for (RenderTexture* target : {&color_, &normal_, &material_}) {
        dxCommon_->ClearRenderTarget(target->GetRTVHandle(), target->GetClearColor().data());
    }
    dxCommon_->SetViewport(color_.GetWidth(), color_.GetHeight());
}

void SceneTargets::End()
{
    auto commandList = dxCommon_->GetList();
    for (RenderTexture* target : {&color_, &normal_, &material_}) {
        TransitionResource(commandList.Get(), target->GetResource(), D3D12_RESOURCE_STATE_RENDER_TARGET,
                           D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    }
    TransitionResource(commandList.Get(), color_.GetDepthResource(), D3D12_RESOURCE_STATE_DEPTH_WRITE,
                       D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}

} // namespace myEngine
