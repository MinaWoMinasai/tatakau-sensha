#include "TextureImage.h"
#include "LogWrite.h"
#include "Utf8Path.h"
#include <stdexcept>
#include <utility>

namespace myEngine {
namespace {
/// @brief 色の画像は sRGB、数値の画像（法線など）はそのままの値として読む。
DirectX::WIC_FLAGS WicFlags(TextureColorSpace colorSpace)
{
    return colorSpace == TextureColorSpace::LinearData ? DirectX::WIC_FLAGS_NONE : DirectX::WIC_FLAGS_FORCE_SRGB;
}

/// @brief ミップマップを作るときの色の扱い。
DirectX::TEX_FILTER_FLAGS MipFilter(TextureColorSpace colorSpace)
{
    return colorSpace == TextureColorSpace::LinearData ? DirectX::TEX_FILTER_DEFAULT : DirectX::TEX_FILTER_SRGB;
}

std::shared_ptr<DirectX::ScratchImage> MakeMips(DirectX::ScratchImage image, TextureColorSpace colorSpace)
{
    auto mips = std::make_shared<DirectX::ScratchImage>();
    if (FAILED(textureImage::GenerateMips(std::move(image), colorSpace, *mips))) {
        throw std::runtime_error("Texture mip generation failed");
    }
    return mips;
}
} // namespace

namespace textureImage {
HRESULT LoadFile(const std::string& filePath, TextureColorSpace colorSpace, DirectX::ScratchImage& image)
{
    const std::wstring filePathW = LogWrite().ConvertString(filePath);
    if (Utf8ToPath(filePath).extension() == ".dds") {
        return DirectX::LoadFromDDSFile(filePathW.c_str(), DirectX::DDS_FLAGS_NONE, nullptr, image);
    }
    return DirectX::LoadFromWICFile(filePathW.c_str(), WicFlags(colorSpace), nullptr, image);
}

bool LoadFileAsFloat(const std::string& filePath, DirectX::ScratchImage& image)
{
    DirectX::ScratchImage working{};
    if (filePath.empty() || FAILED(LoadFile(filePath, TextureColorSpace::LinearData, working))) {
        return false;
    }
    if (DirectX::IsCompressed(working.GetMetadata().format)) {
        DirectX::ScratchImage decompressed{};
        if (FAILED(DirectX::Decompress(working.GetImages(), working.GetImageCount(), working.GetMetadata(), DXGI_FORMAT_R8G8B8A8_UNORM,
                                       decompressed))) {
            return false;
        }
        working = std::move(decompressed);
    }
    if (working.GetMetadata().format != DXGI_FORMAT_R32G32B32A32_FLOAT) {
        DirectX::ScratchImage converted{};
        if (FAILED(DirectX::Convert(working.GetImages(), working.GetImageCount(), working.GetMetadata(), DXGI_FORMAT_R32G32B32A32_FLOAT,
                                    DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, converted))) {
            return false;
        }
        working = std::move(converted);
    }
    image = std::move(working);
    const DirectX::TexMetadata& metadata = image.GetMetadata();
    return metadata.dimension == DirectX::TEX_DIMENSION_TEXTURE2D && metadata.arraySize > 0;
}

HRESULT GenerateMips(DirectX::ScratchImage image, TextureColorSpace colorSpace, DirectX::ScratchImage& mips)
{
    if (DirectX::IsCompressed(image.GetMetadata().format)) {
        mips = std::move(image);
        return S_OK;
    }
    return DirectX::GenerateMipMaps(image.GetImages(), image.GetImageCount(), image.GetMetadata(), MipFilter(colorSpace), 0, mips);
}

HRESULT LoadMemory(const void* data, size_t size, TextureColorSpace colorSpace, DirectX::ScratchImage& image)
{
    return DirectX::LoadFromWICMemory(static_cast<const uint8_t*>(data), size, WicFlags(colorSpace), nullptr, image);
}

std::shared_ptr<DirectX::ScratchImage> DecodeFile(const std::string& filePath, TextureColorSpace colorSpace)
{
    DirectX::ScratchImage image;
    if (FAILED(LoadFile(filePath, colorSpace, image))) {
        throw std::runtime_error("Cannot decode " + filePath);
    }
    return MakeMips(std::move(image), colorSpace);
}

std::shared_ptr<DirectX::ScratchImage> DecodeMemory(const void* data, size_t size, TextureColorSpace colorSpace)
{
    DirectX::ScratchImage image;
    if (FAILED(LoadMemory(data, size, colorSpace, image))) {
        throw std::runtime_error("Embedded texture decode failed");
    }
    return MakeMips(std::move(image), colorSpace);
}
} // namespace textureImage

} // namespace myEngine
