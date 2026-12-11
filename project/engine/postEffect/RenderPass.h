#pragma once
#include "DirectXCommon.h"
#include "RenderTexture.h"
#include "ResourceTransition.h"

namespace myEngine {

/// @brief texture を描画先にして draw を呼び、終わったら読み取れる状態へ戻す。
template <typename Draw> void RenderTo(DirectXCommon& dxCommon, RenderTexture& texture, Draw&& draw)
{
    TransitionResource(dxCommon.GetList().Get(), texture.GetResource(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                       D3D12_RESOURCE_STATE_RENDER_TARGET);
    dxCommon.SetRenderTargetNoDepth(texture.GetRTVHandle());
    dxCommon.SetViewport(texture.GetWidth(), texture.GetHeight());
    draw();
    TransitionResource(dxCommon.GetList().Get(), texture.GetResource(), D3D12_RESOURCE_STATE_RENDER_TARGET,
                       D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}

/// @brief texture を、決めてある色で消す。描く処理を飛ばしたときに使う。
inline void ClearTexture(DirectXCommon& dxCommon, RenderTexture& texture)
{
    RenderTo(dxCommon, texture, [&] {
        dxCommon.ClearRenderTarget(texture.GetRTVHandle(), texture.GetClearColor().data());
    });
}

} // namespace myEngine
