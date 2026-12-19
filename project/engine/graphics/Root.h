#pragma once
#include <d3d12.h>
#include <wrl.h>
#include <array>
#include <cassert>
#include <cstdint>
#include "LogWrite.h"

namespace myEngine {

/// @brief ルートパラメーターと静的サンプラーの配置を保持する。
class Root {
public:
    /// @brief 3Dモデル（Object3d・スキニング）用の配置にする。
    void InitializeForObject();
    /// @brief モデルを使うパーティクル用の配置にする。
    void InitializeForModelParticle();
    /// @brief 全画面のポストエフェクト用の配置にする。
    void InitializeForPostEffect();
    /// @brief シャドウマップへの描画用の配置にする。
    void InitializeForShadow();
    /// @brief スキニングモデルのシャドウマップ描画用の配置にする。
    void InitializeForSkinningShadow();
    /// @brief 色・変換行列・テクスチャ1枚だけの配置にする。軌跡（トレイル）とスカイボックスで使う。
    void InitializeForWorldTexture();
    /// @brief GPUパーティクルのコンピュートシェーダー用の配置にする。
    void InitializeForComputeParticle();

    /// @brief InitializeFor〜で決めた配置から、ルートシグネチャを作る。
    void Create(const Microsoft::WRL::ComPtr<ID3D12Device>& device);

    /// @brief ルートシグネチャを返す。
    Microsoft::WRL::ComPtr<ID3D12RootSignature> GetSignature() const
    {
        return signature_;
    }

    /// @brief 全画面のポストエフェクトで読む画像の数。
    static constexpr uint32_t kPostEffectTextureCount = 8;

private:
    static constexpr uint32_t kParticleBufferCount = 6;
    static constexpr float kTopMipOnly = 0.0f; // 一番細かい画像だけを使う

    /// @brief 配置を空にして決め始める。この後の Add〜 は、呼んだ順に番号が付く。
    void Begin(D3D12_ROOT_SIGNATURE_FLAGS flags);
    /// @brief 定数バッファ（b レジスタ）を足す。
    void AddConstantBuffer(D3D12_SHADER_VISIBILITY visibility, uint32_t shaderRegister);
    /// @brief 読むだけのテクスチャかバッファ（t レジスタ）を足す。
    void AddTexture(D3D12_SHADER_VISIBILITY visibility, uint32_t shaderRegister);
    /// @brief 読み書きするバッファ（u レジスタ）を足す。
    void AddReadWriteBuffer(D3D12_SHADER_VISIBILITY visibility, uint32_t shaderRegister);
    void AddDescriptorTable(D3D12_SHADER_VISIBILITY visibility, D3D12_DESCRIPTOR_RANGE_TYPE type, uint32_t shaderRegister);
    D3D12_ROOT_PARAMETER& AddParameter(D3D12_SHADER_VISIBILITY visibility);
    /// @brief なめらかに読むサンプラー（s レジスタ）を足す。
    void AddLinearSampler(D3D12_TEXTURE_ADDRESS_MODE address, float maxLod);
    /// @brief 影の深度を比べるサンプラーを足す。
    void AddShadowSampler();
    D3D12_STATIC_SAMPLER_DESC& AddSampler(D3D12_FILTER filter, D3D12_TEXTURE_ADDRESS_MODE address);
    /// @brief 決めた配置をシリアライズして、signatureBlob_ に入れる。
    /// @note 失敗したら、エラーの内容があればログへ出して assert で止める。
    void Serialize();

    // rootDescription_ は、下の配列を指す。
    D3D12_ROOT_SIGNATURE_DESC rootDescription_{};
    std::array<D3D12_ROOT_PARAMETER, 19> parameters_{};
    std::array<D3D12_DESCRIPTOR_RANGE, 14> ranges_{};
    std::array<D3D12_STATIC_SAMPLER_DESC, 2> samplers_{};
    size_t rangeCount_ = 0;
    Microsoft::WRL::ComPtr<ID3DBlob> signatureBlob_;
    Microsoft::WRL::ComPtr<ID3DBlob> errorBlob_;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> signature_ = nullptr;
};

} // namespace myEngine
