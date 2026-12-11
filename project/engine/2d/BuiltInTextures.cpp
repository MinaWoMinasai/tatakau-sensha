#include "BuiltInTextures.h"
#include "EnvironmentLightImage.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace myEngine::builtInTexture {
namespace {
/// @brief 1色で塗った画像を作る。
bool BuildSolid(size_t size, const std::array<uint8_t, 4>& color, DirectX::ScratchImage& image)
{
    if (FAILED(image.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, size, size, 1, 1))) {
        return false;
    }
    const DirectX::Image* pixels = image.GetImage(0, 0, 0);
    for (size_t y = 0; y < size; ++y) {
        uint8_t* row = pixels->pixels + pixels->rowPitch * y;
        for (size_t x = 0; x < size; ++x) {
            std::copy(color.begin(), color.end(), row + x * color.size());
        }
    }
    return true;
}

bool BuildFlatNormal(DirectX::ScratchImage& image)
{
    return BuildSolid(4, {128, 128, 255, 255}, image);
}

bool BuildBlack(DirectX::ScratchImage& image)
{
    return BuildSolid(1, {0, 0, 0, 255}, image);
}
} // namespace

const std::string& FlatNormalPath()
{
    static const std::string kPath = "__engine/flat_normal";
    return kPath;
}

const std::string& BlackCausticsPath()
{
    static const std::string kPath = "__engine/black_caustics";
    return kPath;
}

const std::string& BrdfLutPath()
{
    static const std::string kPath = "__engine/brdf_lut";
    return kPath;
}

const std::string& IrradiancePath()
{
    static const std::string kPath = "__engine/pbr_irradiance";
    return kPath;
}

const std::string& PrefilteredEnvironmentPath()
{
    static const std::string kPath = "__engine/pbr_prefiltered_environment";
    return kPath;
}

std::span<const Entry> GetAll()
{
    static constexpr Entry kEntries[] = {
        {&BlackCausticsPath, &BuildBlack},
        {&FlatNormalPath, &BuildFlatNormal},
        {&BrdfLutPath, &environmentLight::BuildBrdfLut},
        {&IrradiancePath, &environmentLight::BuildIrradiance},
        {&PrefilteredEnvironmentPath, &environmentLight::BuildPrefiltered},
    };
    return kEntries;
}

} // namespace myEngine::builtInTexture
