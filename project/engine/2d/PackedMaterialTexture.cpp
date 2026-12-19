#include "PackedMaterialTexture.h"
#include "TextureImage.h"
#include "TextureManager.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <functional>

namespace myEngine {
namespace {
/// @brief テクスチャ生成用の4成分の計算値を表す。
struct Float4 {
    float x;
    float y;
    float z;
    float w;
};

/// @brief 入力値を0〜1の範囲へ制限する。
float Saturate(float value)
{
    return (std::min)((std::max)(value, 0.0f), 1.0f);
}

Float4 Lerp(const Float4& a, const Float4& b, float t)
{
    return {a.x * (1.0f - t) + b.x * t, a.y * (1.0f - t) + b.y * t, a.z * (1.0f - t) + b.z * t, a.w * (1.0f - t) + b.w * t};
}

/// @brief 浮動小数の画像から1画素を読み取る。
Float4 ReadPixel(const DirectX::Image* imageData, size_t x, size_t y)
{
    assert(imageData != nullptr);
    const size_t safeX = (std::min)(x, imageData->width - 1);
    const size_t safeY = (std::min)(y, imageData->height - 1);
    const uint8_t* row = imageData->pixels + imageData->rowPitch * safeY;
    const float* pixel = reinterpret_cast<const float*>(row + safeX * sizeof(float) * 4);
    return {pixel[0], pixel[1], pixel[2], pixel[3]};
}

/// @brief 浮動小数の画像から、まわりの4画素をなめらかに混ぜた色を返す。
/// @param wrapU 横の端を反対側の端とつなげるか（全方位の画像で使う）。
Float4 SampleBilinear(const DirectX::Image* imageData, float u, float v, bool wrapU = false)
{
    assert(imageData != nullptr);
    if (imageData->width == 0 || imageData->height == 0) {
        return {};
    }

    const float texelX = (wrapU ? u - std::floor(u) : Saturate(u)) * static_cast<float>(imageData->width - 1);
    const float texelY = Saturate(v) * static_cast<float>(imageData->height - 1);
    const size_t x0 = static_cast<size_t>(std::floor(texelX));
    const size_t y0 = static_cast<size_t>(std::floor(texelY));
    const size_t x1 = wrapU ? (x0 + 1) % imageData->width : (std::min)(x0 + 1, imageData->width - 1);
    const size_t y1 = (std::min)(y0 + 1, imageData->height - 1);
    const float tx = texelX - static_cast<float>(x0);
    const float ty = texelY - static_cast<float>(y0);

    const Float4 c00 = ReadPixel(imageData, x0, y0);
    const Float4 c10 = ReadPixel(imageData, x1, y0);
    const Float4 c01 = ReadPixel(imageData, x0, y1);
    const Float4 c11 = ReadPixel(imageData, x1, y1);
    return Lerp(Lerp(c00, c10, tx), Lerp(c01, c11, tx), ty);
}

/// @brief チャンネルを選択する。
float SelectChannel(const Float4& value, float channel)
{
    if (channel < 0.5f) {
        return value.x;
    }
    if (channel < 1.5f) {
        return value.y;
    }
    if (channel < 2.5f) {
        return value.z;
    }
    return value.w;
}

/// @brief 浮動小数の色成分を8ビット値へ変換する。
uint8_t FloatToByte(float value)
{
    return static_cast<uint8_t>(std::lround(Saturate(value) * 255.0f));
}

/// @brief 読み込んだ画像と、その読み方。
struct LoadedSource {
    explicit LoadedSource(const PackedMaterialSource& source) : channel(source.channel), fallback(source.fallback)
    {
        if (textureImage::LoadFileAsFloat(source.path, image)) {
            pixels = image.GetImage(0, 0, 0);
        }
    }

    float Sample(float u, float v) const
    {
        return pixels ? SelectChannel(SampleBilinear(pixels, u, v), channel) : fallback;
    }

    DirectX::ScratchImage image;
    const DirectX::Image* pixels = nullptr;
    float channel;
    float fallback;
};

std::string MakeName(std::initializer_list<const PackedMaterialSource*> sources)
{
    std::string key;
    for (const PackedMaterialSource* source : sources) {
        key += source->path + "|" + std::to_string(source->channel) + "|" + std::to_string(source->fallback) + "|";
    }
    return "__engine/pbr_packed_material_" + std::to_string(std::hash<std::string>{}(key));
}
} // namespace

std::string CreatePackedMaterialTexture(TextureManager& textures, const PackedMaterialSource& metallic,
                                        const PackedMaterialSource& roughness, const PackedMaterialSource& occlusion)
{
    const std::string name = MakeName({&metallic, &roughness, &occlusion});
    if (textures.Contains(name, TextureColorSpace::LinearData)) {
        return name;
    }

    // 画像の成分の並び（赤：環境遮蔽、緑：粗さ、青：金属らしさ）。
    const std::array<LoadedSource, 3> sources{LoadedSource(occlusion), LoadedSource(roughness), LoadedSource(metallic)};
    size_t width = 0;
    size_t height = 0;
    for (const LoadedSource& source : sources) {
        if (source.pixels) {
            width = (std::max)(width, source.pixels->width);
            height = (std::max)(height, source.pixels->height);
        }
    }
    if (width == 0) {
        return {};
    }
    constexpr size_t kMinimumSize = 4;
    width = (std::max)(width, kMinimumSize);
    height = (std::max)(height, kMinimumSize);

    DirectX::ScratchImage packed{};
    if (FAILED(packed.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1))) {
        return {};
    }
    const DirectX::Image* output = packed.GetImage(0, 0, 0);
    assert(output != nullptr);
    for (size_t y = 0; y < height; ++y) {
        uint8_t* row = output->pixels + output->rowPitch * y;
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(height);
        for (size_t x = 0; x < width; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(width);
            uint8_t* pixel = row + x * 4;
            for (size_t i = 0; i < sources.size(); ++i) {
                pixel[i] = FloatToByte(sources[i].Sample(u, v));
            }
            pixel[3] = 255;
        }
    }

    DirectX::ScratchImage mips{};
    const HRESULT hr =
        DirectX::GenerateMipMaps(packed.GetImages(), packed.GetImageCount(), packed.GetMetadata(), DirectX::TEX_FILTER_DEFAULT, 0, mips);
    textures.RegisterPreparedTexture(name, TextureColorSpace::LinearData, SUCCEEDED(hr) ? mips : packed);
    return name;
}

} // namespace myEngine
