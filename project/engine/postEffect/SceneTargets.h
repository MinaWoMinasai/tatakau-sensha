#pragma once
#include "RenderTexture.h"

namespace myEngine {

/// @brief 場面を描く先の組（色・法線・材質・深度）。
class SceneTargets {
public:
    void Initialize(DirectXCommon& dxCommon, SrvManager& srvManager, RtvManager& rtvManager);
    /// @brief 描画先にして、すべて消す。
    void Begin();
    /// @brief 描き終え、画面効果が読める状態にする。
    void End();

    D3D12_GPU_DESCRIPTOR_HANDLE Color()
    {
        return color_.GetGPUHandle();
    }

    uint32_t ColorSrvIndex() const
    {
        return color_.GetSrvIndex();
    }

    D3D12_GPU_DESCRIPTOR_HANDLE Depth()
    {
        return color_.GetDepthGPUHandle();
    }

    D3D12_GPU_DESCRIPTOR_HANDLE Normal()
    {
        return normal_.GetGPUHandle();
    }

    D3D12_GPU_DESCRIPTOR_HANDLE Material()
    {
        return material_.GetGPUHandle();
    }

    uint32_t MaterialSrvIndex() const
    {
        return material_.GetSrvIndex();
    }

private:
    DirectXCommon* dxCommon_ = nullptr;
    RenderTexture color_; // 深度も持つ
    RenderTexture normal_;
    RenderTexture material_;
};

} // namespace myEngine
