#pragma once
#include "RenderPass.h"
#include <array>

namespace myEngine {

class PostEffect;

/// @brief 前のフレームの結果を読みながら、今のフレームの結果を書く2枚組の画像。
class HistoryBuffer {
public:
    void Initialize(DirectXCommon& dxCommon, SrvManager& srvManager, RtvManager& rtvManager);

    /// @brief 前の結果を渡して draw を呼び、今の結果を書く。前の結果がなければ、代わりに current を渡す。
    /// @return 今の結果。
    template <typename Draw> RenderTexture& Render(D3D12_GPU_DESCRIPTOR_HANDLE current, Draw&& draw)
    {
        const D3D12_GPU_DESCRIPTOR_HANDLE history = valid_ ? textures_[latest_].GetGPUHandle() : current;
        latest_ = 1 - latest_;
        RenderTo(*dxCommon_, textures_[latest_], [&] {
            draw(history);
        });
        valid_ = true;
        return textures_[latest_];
    }

    /// @brief 前の結果を捨てる。
    void Invalidate()
    {
        valid_ = false;
    }

    bool IsValid() const
    {
        return valid_;
    }

private:
    DirectXCommon* dxCommon_ = nullptr;
    std::array<RenderTexture, 2> textures_;
    size_t latest_ = 0;
    bool valid_ = false;
};

/// @brief 計算した画像と、そのざらつきを取った画像の組（環境遮蔽と画面内の反射で使う）。
class DenoisedPass {
public:
    void Initialize(DirectXCommon& dxCommon, SrvManager& srvManager, RtvManager& rtvManager, const std::array<float, 4>& clearColor,
                    DXGI_FORMAT format);

    /// @brief resolve で計算し、denoised なら denoise でざらつきを取る。enabled でなければ、効果のない色で消すだけにする。
    /// @return 合成で使う画像。
    template <typename Resolve, typename Denoise>
    D3D12_GPU_DESCRIPTOR_HANDLE Render(bool enabled, bool denoised, Resolve&& resolve, Denoise&& denoise)
    {
        if (!enabled) {
            ClearTexture(*dxCommon_, resolved_);
            return resolved_.GetGPUHandle();
        }
        RenderTo(*dxCommon_, resolved_, resolve);
        if (!denoised) {
            return resolved_.GetGPUHandle();
        }
        RenderTo(*dxCommon_, denoised_, [&] {
            denoise(resolved_.GetGPUHandle());
        });
        return denoised_.GetGPUHandle();
    }

private:
    DirectXCommon* dxCommon_ = nullptr;
    RenderTexture resolved_;
    RenderTexture denoised_;
};

/// @brief 半分の大きさで縦横にぼかす、旧方式のブルームと、画面全体のぼかし。
class HalfSizeBlur {
public:
    void Initialize(DirectXCommon& dxCommon, SrvManager& srvManager, RtvManager& rtvManager, PostEffect& postEffect);
    /// @brief 場面をぼかす。
    /// @param wholeScreen true なら場面全体を、false なら明るい所だけをぼかす。
    void Render(D3D12_GPU_DESCRIPTOR_HANDLE scene, D3D12_GPU_DESCRIPTOR_HANDLE material, bool wholeScreen);

    /// @brief 光のない結果にする。
    void Clear()
    {
        ClearTexture(*dxCommon_, result_);
    }

    D3D12_GPU_DESCRIPTOR_HANDLE GetResult()
    {
        return result_.GetGPUHandle();
    }

    /// @brief ぼかす前の画像を返す。
    D3D12_GPU_DESCRIPTOR_HANDLE GetSource()
    {
        return source_.GetGPUHandle();
    }

private:
    DirectXCommon* dxCommon_ = nullptr;
    PostEffect* postEffect_ = nullptr;
    RenderTexture source_;
    RenderTexture result_;
    RenderTexture work_;
};

} // namespace myEngine
