#include "TextureManager.h"
#include "BackgroundLoader.h"
#include "BuiltInTextures.h"
#include "EnvironmentLightImage.h"
#include "StartupTrace.h"
#include "Utf8Path.h"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <stdexcept>

namespace myEngine {
namespace {
/// @brief Optional背景テクスチャであるか判定する。
bool IsOptionalSkyboxTexture(const std::string& filePath)
{
    const std::string fileName = PathToUtf8(Utf8ToPath(filePath).filename());
    return fileName == "skybox.dds" || fileName == "skyboxSky.dds";
}
} // namespace

std::string TextureManager::MakeTextureKey(const std::string& filePath, TextureColorSpace colorSpace)
{
    if (colorSpace == TextureColorSpace::LinearData) {
        return filePath + "#linear";
    }
    return filePath;
}

TextureManager* TextureManager::GetInstance()
{
    static TextureManager instance;
    return &instance;
}

void TextureManager::Initialize(DirectXCommon* dxCommon, SrvManager* srvManager)
{
    StartupTrace::Scope startupScope("Textures.Initialize");
    dxCommon_ = dxCommon;
    srvManager_ = srvManager;
    textureDatas_.reserve(SrvManager::kMaxSrvCount);
    CreateBuiltInTextures();
}

void TextureManager::CreateBuiltInTextures()
{
    for (const builtInTexture::Entry& entry : builtInTexture::GetAll()) {
        DirectX::ScratchImage image{};
        const bool built = entry.build(image);
        assert(built);
        if (built) {
            RegisterPreparedTexture(entry.path(), TextureColorSpace::LinearData, image);
        }
    }
}

bool TextureManager::Contains(const std::string& filePath, TextureColorSpace colorSpace) const
{
    return textureDatas_.contains(MakeTextureKey(filePath, colorSpace));
}

void TextureManager::Finalize()
{
    pendingTextures_.clear();
    textureDatas_.clear();
    dxCommon_ = nullptr;
    srvManager_ = nullptr;
}

void TextureManager::PreloadTexture(const std::string& path, TextureColorSpace colorSpace)
{
    const auto key = MakeTextureKey(path, colorSpace);
    if (textureDatas_.contains(key) || pendingTextures_.contains(key)) {
        return;
    }
    std::error_code fileError;
    if (!std::filesystem::is_regular_file(Utf8ToPath(path), fileError)) {
        return; // 同期読み込みの代替経路を残す（任意のスカイボックスなど）。
    }
    auto result = BackgroundLoader::Get().Submit([path, colorSpace] {
        StartupTrace::Scope scope("FileThread.Texture." + path);
        return textureImage::DecodeFile(path, colorSpace);
    });
    pendingTextures_.emplace(key, PendingTexture{path, colorSpace, std::move(result)});
}

void TextureManager::RegisterPreparedTexture(const std::string& key, TextureColorSpace colorSpace, const DirectX::ScratchImage& image)
{
    if (!Contains(key, colorSpace)) {
        StoreTexture(MakeTextureKey(key, colorSpace), image);
    }
}

void TextureManager::PumpPreloads(unsigned maxUploads)
{
    for (auto it = pendingTextures_.begin(); it != pendingTextures_.end() && maxUploads > 0;) {
        if (it->second.result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            ++it;
            continue;
        }
        const auto path = it->second.path;
        const auto colorSpace = it->second.colorSpace;
        ++it; // LoadTextureは自分のエントリを消す。unordered_mapの削除は他のイテレータを無効化しない。
        LoadTexture(path, colorSpace);
        --maxUploads;
    }
}

bool TextureManager::ArePreloadsReady() const
{
    for (const auto& entry : pendingTextures_) {
        if (entry.second.result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            return false;
        }
    }
    return true;
}

void TextureManager::LoadTexture(const std::string& filePath, TextureColorSpace colorSpace)
{
    const std::string textureKey = MakeTextureKey(filePath, colorSpace);
    if (textureDatas_.contains(textureKey)) {
        return;
    }

    if (auto pending = pendingTextures_.find(textureKey); pending != pendingTextures_.end()) {
        auto result = pending->second.result;
        pendingTextures_.erase(pending);
        try {
            const auto image = result.get();
            RegisterPreparedTexture(filePath, colorSpace, *image);
            StartupTrace::Count("Textures.BackgroundUsed");
            return;
        }
        catch (const std::exception& error) {
            LogWrite().Log("[BackgroundLoader] Texture fallback: " + std::string(error.what()) + "\n");
        }
    }

    StartupTrace::Scope startupScope("Texture.Load." + filePath);
    StartupTrace::Count("Textures.LoadedFromFile");

    assert(textureDatas_.size() + kSRVIndexTop < SrvManager::kMaxSrvCount);

    DirectX::ScratchImage image{};
    HRESULT hr = textureImage::LoadFile(filePath, colorSpace, image);
    if (FAILED(hr) && IsOptionalSkyboxTexture(filePath)) {
        constexpr size_t kFallbackSkySize = 64;
        DirectX::ScratchImage fallbackCube{};
        if (environmentLight::BuildSkyCube(kFallbackSkySize, fallbackCube)) {
            StoreTexture(textureKey, fallbackCube);
            LogWrite().Log("[TextureManager] Optional skybox was not found; using a generated fallback cubemap: " + filePath + "\n");
            return;
        }
    }
    assert(SUCCEEDED(hr));
    if (FAILED(hr)) {
        return;
    }

    DirectX::ScratchImage mips{};
    hr = textureImage::GenerateMips(std::move(image), colorSpace, mips);
    assert(SUCCEEDED(hr));
    StoreTexture(textureKey, mips);
}

void TextureManager::StoreTexture(const std::string& textureKey, const DirectX::ScratchImage& image)
{
    auto it = textureDatas_.find(textureKey);
    if (it == textureDatas_.end()) {
        assert(textureDatas_.size() + kSRVIndexTop < SrvManager::kMaxSrvCount);
        TextureData textureData{};
        textureData.srvIndex = srvManager_->Allocate();
        textureData.srvHandleCPU = srvManager_->GetCPUDescriptorHandle(textureData.srvIndex);
        textureData.srvHandleGPU = srvManager_->GetGPUDescriptorHandle(textureData.srvIndex);
        it = textureDatas_.emplace(textureKey, textureData).first;
    }

    TextureData& textureData = it->second;
    textureData.metaData = image.GetMetadata();
    textureData.resource = texture_.CreateResource(dxCommon_->GetDevice(), textureData.metaData);
    const UINT mipLevels = static_cast<UINT>(textureData.metaData.mipLevels);
    if (textureData.metaData.IsCubemap()) {
        srvManager_->CreateSRVforTextureCube(textureData.srvIndex, textureData.resource.Get(), textureData.metaData.format, mipLevels);
    } else {
        srvManager_->CreateSRVforTexture2D(textureData.srvIndex, textureData.resource.Get(), textureData.metaData.format, mipLevels);
    }

    // GPU の完了を待つ。この関数が終わるまで intermediateResource は生きている。
    auto intermediateResource = texture_.UploadData(textureData.resource, image, dxCommon_->GetDevice(), dxCommon_->GetList());
    dxCommon_->ExecuteCommandListAndWait();
}

bool TextureManager::LoadTextureFromMemory(const std::string& textureKey, const void* data, size_t size, TextureColorSpace colorSpace)
{
    if (Contains(textureKey, colorSpace)) {
        return true;
    }
    if (data == nullptr || size == 0) {
        return false;
    }
    try {
        RegisterPreparedTexture(textureKey, colorSpace, *textureImage::DecodeMemory(data, size, colorSpace));
        return true;
    }
    catch (const std::runtime_error&) {
        return false;
    }
}

void TextureManager::PreDraw()
{
    if (srvManager_) {
        srvManager_->PreDraw();
    }
}

uint32_t TextureManager::GetTextureIndexByFilePath(const std::string& filePath, TextureColorSpace colorSpace)
{
    const std::string textureKey = MakeTextureKey(filePath, colorSpace);
    // 読み込み済みテクスチャを検索
    if (textureDatas_.contains(textureKey)) {
        return textureDatas_[textureKey].srvIndex;
    }

    assert(0);
    return false;
}

D3D12_GPU_DESCRIPTOR_HANDLE TextureManager::GetSrvHandleGPU(const std::string& filePath, TextureColorSpace colorSpace)
{
    const std::string textureKey = MakeTextureKey(filePath, colorSpace);
    // 範囲外指定違反チェック

    TextureData& textureData = textureDatas_[textureKey];
    return textureData.srvHandleGPU;
}

const DirectX::TexMetadata& TextureManager::GetMetaData(const std::string& filePath, TextureColorSpace colorSpace)
{
    const std::string textureKey = MakeTextureKey(filePath, colorSpace);

    TextureData& textureData = textureDatas_[textureKey];
    return textureData.metaData;
}

uint32_t TextureManager::GetSrvIndex(const std::string& filePath, TextureColorSpace colorSpace)
{
    const std::string textureKey = MakeTextureKey(filePath, colorSpace);
    return textureDatas_[textureKey].srvIndex;
}

} // namespace myEngine
