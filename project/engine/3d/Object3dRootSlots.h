#pragma once
#include <d3d12.h>
#include <string>

namespace myEngine {

/// @brief 3D・スプライトの共通ルートシグネチャ（RootSignature::InitializeForObject3d）の番号。並びを変えるときは両方を直す。
enum Object3dRootSlot : UINT {
    kRootMaterial = 0,
    kRootTransform = 1,
    kRootBaseColor = 2,
    kRootDirectionalLight = 3,
    kRootCamera = 4,
    kRootPointLight = 5,
    kRootShadowData = 6,
    kRootShadowMap = 7,
    kRootEnvironmentMap = 8,
    kRootSkinningPalette = 9,
    /// 頂点シェーダーも読む材質（b2）。kRootMaterial と同じ物を渡す。
    kRootSurfaceMaterial = 10,
    kRootNormalMap = 11,
    kRootMetallicRoughness = 12,
    kRootOcclusion = 13,
    kRootBrdfLut = 14,
    kRootIrradiance = 15,
    kRootPrefilteredEnvironment = 16,
    kRootOceanWake = 17,
    kRootCaustics = 18
};

/// @brief 影だけを描くルートシグネチャで、行列を渡す番号。
inline constexpr UINT kShadowRootTransform = 0;

/// @brief 材質の定数バッファーを、ピクセル用と頂点用の両方へ結び付ける。
void BindMaterial(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS material);

/// @brief 法線・金属と粗さ・遮蔽と、環境光の共通の画像を結び付ける。
void BindSurfaceTextures(ID3D12GraphicsCommandList* commandList, const std::string& normal, const std::string& metallicRoughness,
                         const std::string& occlusion);

/// @brief 共通シェーダーが読むが、光を当てない描画では使わない画像を結び付ける。
void BindFlatSurfaceTextures(ID3D12GraphicsCommandList* commandList);

} // namespace myEngine
