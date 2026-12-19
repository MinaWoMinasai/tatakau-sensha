#include "Object3dRootSlots.h"
#include "BuiltInTextures.h"
#include "TextureManager.h"

namespace myEngine {

void BindMaterial(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS material)
{
    commandList->SetGraphicsRootConstantBufferView(kRootMaterial, material);
    commandList->SetGraphicsRootConstantBufferView(kRootSurfaceMaterial, material);
}

void BindSurfaceTextures(ID3D12GraphicsCommandList* commandList, const std::string& normal, const std::string& metallicRoughness,
                         const std::string& occlusion)
{
    const auto bind = [&](Object3dRootSlot slot, const std::string& path) {
        commandList->SetGraphicsRootDescriptorTable(
            slot, TextureManager::GetInstance()->GetSrvHandleGPU(path, TextureManager::TextureColorSpace::LinearData));
    };
    bind(kRootNormalMap, normal);
    bind(kRootMetallicRoughness, metallicRoughness);
    bind(kRootOcclusion, occlusion);
    bind(kRootBrdfLut, builtInTexture::BrdfLutPath());
    bind(kRootIrradiance, builtInTexture::IrradiancePath());
    bind(kRootPrefilteredEnvironment, builtInTexture::PrefilteredEnvironmentPath());
}

void BindFlatSurfaceTextures(ID3D12GraphicsCommandList* commandList)
{
    const std::string& flat = builtInTexture::FlatNormalPath();
    BindSurfaceTextures(commandList, flat, flat, flat);
}

} // namespace myEngine
