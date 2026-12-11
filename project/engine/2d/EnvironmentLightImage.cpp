#include "EnvironmentLightImage.h"
#include "Calculation.h"
#include "GeneratedTextureCache.h"
#include "StartupTrace.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <functional>

namespace myEngine::environmentLight {
namespace {
/// @brief テクスチャ生成用の2成分の計算値を表す。
struct Float2 {
    float x;
    float y;
};

/// @brief テクスチャ生成用の3成分の計算値を表す。
struct Float3 {
    float x;
    float y;
    float z;
};

constexpr size_t kCubeFaces = 6;
constexpr size_t kIrradianceSize = 32; // 拡散の環境光はなだらかなので、小さくてよい
constexpr size_t kPrefilterSize = 128;
constexpr size_t kPrefilterMipLevels = 8;
constexpr float kMinimumRoughness = 0.04f;
constexpr float kBlurriestSky = 7.0f; // 計算で作る空の、一番ぼかしたときの段

/// @brief 入力値を0〜1の範囲へ制限する。
float Saturate(float value)
{
    return (std::min)((std::max)(value, 0.0f), 1.0f);
}

Float3 operator+(const Float3& lhs, const Float3& rhs)
{
    return {lhs.x + rhs.x, lhs.y + rhs.y, lhs.z + rhs.z};
}

Float3 operator-(const Float3& lhs, const Float3& rhs)
{
    return {lhs.x - rhs.x, lhs.y - rhs.y, lhs.z - rhs.z};
}

Float3 operator*(const Float3& value, float scale)
{
    return {value.x * scale, value.y * scale, value.z * scale};
}

Float3 operator/(const Float3& value, float scale)
{
    if (std::abs(scale) <= 0.00001f) {
        return {};
    }
    const float invScale = 1.0f / scale;
    return value * invScale;
}

Float3 Lerp(const Float3& a, const Float3& b, float t)
{
    return a * (1.0f - t) + b * t;
}

float Dot(const Float3& lhs, const Float3& rhs)
{
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
}

Float3 Cross(const Float3& lhs, const Float3& rhs)
{
    return {lhs.y * rhs.z - lhs.z * rhs.y, lhs.z * rhs.x - lhs.x * rhs.z, lhs.x * rhs.y - lhs.y * rhs.x};
}

Float3 Normalize(const Float3& value)
{
    const float length = std::sqrt((std::max)(Dot(value, value), 0.0f));
    if (length <= 0.00001f) {
        return {0.0f, 0.0f, 1.0f};
    }
    const float invLength = 1.0f / length;
    return value * invLength;
}

/// @brief 接空間の方向を指定した法線のワールド空間へ変換する。
Float3 TangentToWorld(const Float3& localDirection, const Float3& normal)
{
    const Float3 up = std::fabs(normal.z) < 0.999f ? Float3{0.0f, 0.0f, 1.0f} : Float3{1.0f, 0.0f, 0.0f};
    const Float3 tangent = Normalize(Cross(up, normal));
    const Float3 bitangent = Cross(normal, tangent);
    return Normalize(tangent * localDirection.x + bitangent * localDirection.y + normal * localDirection.z);
}

/// @brief ビットを反転してVan der Corput列の値を求める。
float RadicalInverseVdc(uint32_t bits)
{
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
    return static_cast<float>(bits) * 2.3283064365386963e-10f;
}

/// @brief 低偏差の2次元サンプル点を求める。
Float2 Hammersley(uint32_t index, uint32_t sampleCount)
{
    return {static_cast<float>(index) / static_cast<float>(sampleCount), RadicalInverseVdc(index)};
}

/// @brief anceサンプルGGXを取り込む。
Float3 ImportanceSampleGGX(const Float2& xi, const Float3& normal, float roughness)
{
    const float a = roughness * roughness;
    const float a2 = a * a;
    const float phi = 2.0f * kPi * xi.x;
    const float cosTheta = std::sqrt((1.0f - xi.y) / (1.0f + (a2 - 1.0f) * xi.y));
    const float sinTheta = std::sqrt((std::max)(1.0f - cosTheta * cosTheta, 0.0f));

    const Float3 halfVector = {std::cos(phi) * sinTheta, std::sin(phi) * sinTheta, cosTheta};

    return TangentToWorld(halfVector, normal);
}

/// @brief 余弦で重み付けした半球方向をサンプリングする。
Float3 CosineSampleHemisphere(const Float2& xi, const Float3& normal)
{
    const float radius = std::sqrt(xi.x);
    const float phi = 2.0f * kPi * xi.y;
    const Float3 localDirection = {std::cos(phi) * radius, std::sin(phi) * radius, std::sqrt((std::max)(1.0f - xi.x, 0.0f))};
    return TangentToWorld(localDirection, normal);
}

/// @brief キューブマップの面と画素位置を方向ベクトルへ変換する。
Float3 TexelDirectionForCubeFace(size_t face, size_t x, size_t y, size_t width, size_t height)
{
    const float u = (2.0f * (static_cast<float>(x) + 0.5f) / static_cast<float>(width)) - 1.0f;
    const float v = (2.0f * (static_cast<float>(y) + 0.5f) / static_cast<float>(height)) - 1.0f;

    switch (face) {
    case 0:
        return Normalize({1.0f, -v, -u});
    case 1:
        return Normalize({-1.0f, -v, u});
    case 2:
        return Normalize({u, 1.0f, v});
    case 3:
        return Normalize({u, -1.0f, -v});
    case 4:
        return Normalize({u, -v, 1.0f});
    case 5:
    default:
        return Normalize({-u, -v, -1.0f});
    }
}

/// @brief ProceduralPBR環境をサンプリングする。
Float3 SampleProceduralPbrEnvironment(const Float3& direction, float lod)
{
    const Float3 dir = Normalize(direction);
    const float horizon = Saturate(dir.y * 0.5f + 0.5f);
    const Float3 sunDir = Normalize({0.36f, 0.30f, 0.88f});
    const float sunDot = Saturate(Dot(dir, sunDir));
    const float sun = std::pow(sunDot, 380.0f);
    const float sunGlow = std::pow(sunDot, 14.0f);
    const float sharpLightFade = 1.0f - Saturate((lod - 0.8f) / (4.2f - 0.8f));
    const float broadLightFade = 1.0f - Saturate((lod - 2.0f) / (7.0f - 2.0f));
    const float lowMist = std::pow(1.0f - horizon, 2.8f);
    const float zenithFade = std::pow(horizon, 1.25f);

    auto lerpFloat3 = [](const Float3& a, const Float3& b, float t) {
        return a * (1.0f - t) + b * t;
    };
    auto smoothstep = [](float edge0, float edge1, float value) {
        const float t = Saturate((value - edge0) / (edge1 - edge0));
        return t * t * (3.0f - 2.0f * t);
    };

    const Float3 zenith = {0.065f, 0.155f, 0.300f};
    const Float3 midSky = {0.170f, 0.430f, 0.620f};
    const Float3 horizonSky = {0.700f, 0.760f, 0.720f};
    const Float3 waterBelow = {0.045f, 0.260f, 0.340f};
    Float3 color = lerpFloat3(waterBelow, horizonSky, smoothstep(0.0f, 0.42f, horizon));
    color = lerpFloat3(color, midSky, smoothstep(0.16f, 0.70f, horizon));
    color = lerpFloat3(color, zenith, zenithFade * 0.72f);
    color = color + Float3{1.0f, 0.76f, 0.48f} * sunGlow * 0.42f * broadLightFade;
    color = color + Float3{1.0f, 0.92f, 0.66f} * sun * 5.2f * sharpLightFade;
    color = lerpFloat3(color, {0.43f, 0.56f, 0.58f}, lowMist * 0.13f);
    return {(std::max)(color.x, 0.0f), (std::max)(color.y, 0.0f), (std::max)(color.z, 0.0f)};
}

/// @brief キューブマップの指定画素へ浮動小数の色を書き込む。
void StoreFloatCubePixel(const DirectX::Image* imageData, size_t x, size_t y, const Float3& color)
{
    assert(imageData != nullptr);
    uint8_t* row = imageData->pixels + imageData->rowPitch * y;
    float* pixel = reinterpret_cast<float*>(row + x * sizeof(float) * 4);
    pixel[0] = color.x;
    pixel[1] = color.y;
    pixel[2] = color.z;
    pixel[3] = 1.0f;
}

/// @brief 向き（と粗さ）から、その方向の光の色を返す関数。
using SampleLight = std::function<Float3(const Float3& direction, float roughness)>;

/// @brief 拡散の環境光のキューブマップを作る。向きごとに、半球から来る光を平均する。
bool BuildIrradianceCube(size_t size, uint32_t sampleCount, const SampleLight& sampleLight, DirectX::ScratchImage& outCube)
{
    if (FAILED(outCube.InitializeCube(DXGI_FORMAT_R32G32B32A32_FLOAT, size, size, 1, 1))) {
        return false;
    }
    for (size_t face = 0; face < kCubeFaces; ++face) {
        const DirectX::Image* imageData = outCube.GetImage(0, face, 0);
        for (size_t y = 0; y < size; ++y) {
            for (size_t x = 0; x < size; ++x) {
                const Float3 normal = TexelDirectionForCubeFace(face, x, y, size, size);
                Float3 color{};
                for (uint32_t sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex) {
                    color = color + sampleLight(CosineSampleHemisphere(Hammersley(sampleIndex, sampleCount), normal), 1.0f);
                }
                StoreFloatCubePixel(imageData, x, y, color / static_cast<float>(sampleCount));
            }
        }
    }
    return true;
}

/// @brief 鏡面の環境光の1画素を計算する。粗いほど、広い範囲の光を混ぜる。
Float3 PrefilterReflection(const Float3& reflection, float roughness, uint32_t sampleCount, const SampleLight& sampleLight)
{
    Float3 color{};
    float totalWeight = 0.0f;
    for (uint32_t sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex) {
        const Float3 halfVector =
            ImportanceSampleGGX(Hammersley(sampleIndex, sampleCount), reflection, (std::max)(roughness, kMinimumRoughness));
        const Float3 light = Normalize(halfVector * (2.0f * Dot(reflection, halfVector)) - reflection);
        const float nDotL = Saturate(Dot(reflection, light));
        if (nDotL > 0.0f) {
            color = color + sampleLight(light, roughness) * nDotL;
            totalWeight += nDotL;
        }
    }
    return totalWeight > 0.00001f ? color / totalWeight : color;
}

/// @brief 鏡面の環境光のキューブマップを作る。ミップが小さいほど粗い面の分になる。
bool BuildPrefilteredCube(size_t size, size_t mipLevels, uint32_t sampleCount, const SampleLight& sampleLight,
                          DirectX::ScratchImage& outCube)
{
    if (FAILED(outCube.InitializeCube(DXGI_FORMAT_R32G32B32A32_FLOAT, size, size, 1, mipLevels))) {
        return false;
    }
    for (size_t mip = 0; mip < mipLevels; ++mip) {
        const float roughness = static_cast<float>(mip) / static_cast<float>(mipLevels - 1);
        for (size_t face = 0; face < kCubeFaces; ++face) {
            const DirectX::Image* imageData = outCube.GetImage(mip, face, 0);
            for (size_t y = 0; y < imageData->height; ++y) {
                for (size_t x = 0; x < imageData->width; ++x) {
                    const Float3 reflection = TexelDirectionForCubeFace(face, x, y, imageData->width, imageData->height);
                    StoreFloatCubePixel(imageData, x, y, PrefilterReflection(reflection, roughness, sampleCount, sampleLight));
                }
            }
        }
    }
    return true;
}

/// @brief 環境光用のSchlick-GGXによる幾何減衰を求める。
float GeometrySchlickGGXForIBL(float nDotV, float roughness)
{
    const float a = roughness;
    const float k = (a * a) * 0.5f;
    return nDotV / (nDotV * (1.0f - k) + k);
}

/// @brief 環境光用のSmithによる遮蔽・マスキング項を求める。
float GeometrySmithForIBL(const Float3& normal, const Float3& view, const Float3& light, float roughness)
{
    const float nDotV = Saturate(Dot(normal, view));
    const float nDotL = Saturate(Dot(normal, light));
    return GeometrySchlickGGXForIBL(nDotV, roughness) * GeometrySchlickGGXForIBL(nDotL, roughness);
}

/// @brief PBR環境光で使うBRDFの積分値をサンプルから求める。
Float2 IntegrateBrdf(float nDotV, float roughness)
{
    nDotV = (std::max)(nDotV, 0.001f);
    roughness = (std::max)(roughness, 0.04f);

    const Float3 normal = {0.0f, 0.0f, 1.0f};
    const Float3 view = {std::sqrt((std::max)(1.0f - nDotV * nDotV, 0.0f)), 0.0f, nDotV};

    constexpr uint32_t kSampleCount = 256;
    float scale = 0.0f;
    float bias = 0.0f;
    for (uint32_t i = 0; i < kSampleCount; ++i) {
        const Float2 xi = Hammersley(i, kSampleCount);
        const Float3 halfVector = ImportanceSampleGGX(xi, normal, roughness);
        const Float3 light = Normalize(halfVector * (2.0f * Dot(view, halfVector)) - view);

        const float nDotL = Saturate(light.z);
        const float nDotH = Saturate(halfVector.z);
        const float vDotH = Saturate(Dot(view, halfVector));

        if (nDotL > 0.0f) {
            const float geometry = GeometrySmithForIBL(normal, view, light, roughness);
            const float geometryVisibility = geometry * vDotH / (nDotH * nDotV + 0.0001f);
            const float fresnel = std::pow(1.0f - vDotH, 5.0f);
            scale += (1.0f - fresnel) * geometryVisibility;
            bias += fresnel * geometryVisibility;
        }
    }

    return {scale / static_cast<float>(kSampleCount), bias / static_cast<float>(kSampleCount)};
}

constexpr size_t kBrdfLutSize = 128;
constexpr uint32_t kSkySampleCount = 96;

/// @brief 残してあれば読み、なければ build で作って残す。
template <typename Build>
bool LoadOrBuild(const wchar_t* name, size_t size, size_t mipLevels, bool cube, DirectX::ScratchImage& image, Build&& build)
{
    if (GeneratedTextureCache::Load(name, size, mipLevels, cube, image)) {
        return true;
    }
    StartupTrace::Count("Textures.GeneratedCache.Generated");
    if (!build()) {
        return false;
    }
    GeneratedTextureCache::Store(name, image);
    return true;
}

bool FillBrdfLut(DirectX::ScratchImage& image)
{
    if (FAILED(image.Initialize2D(DXGI_FORMAT_R32G32B32A32_FLOAT, kBrdfLutSize, kBrdfLutSize, 1, 1))) {
        return false;
    }
    const DirectX::Image* imageData = image.GetImage(0, 0, 0);
    assert(imageData != nullptr);
    for (size_t y = 0; y < kBrdfLutSize; ++y) {
        const float roughness = (static_cast<float>(y) + 0.5f) / static_cast<float>(kBrdfLutSize);
        uint8_t* row = imageData->pixels + imageData->rowPitch * y;
        for (size_t x = 0; x < kBrdfLutSize; ++x) {
            const float nDotV = (static_cast<float>(x) + 0.5f) / static_cast<float>(kBrdfLutSize);
            const Float2 integratedBrdf = IntegrateBrdf(nDotV, roughness);
            float* pixel = reinterpret_cast<float*>(row + x * sizeof(float) * 4);
            pixel[0] = integratedBrdf.x;
            pixel[1] = integratedBrdf.y;
            pixel[2] = 0.0f;
            pixel[3] = 1.0f;
        }
    }
    return true;
}
} // namespace

bool BuildBrdfLut(DirectX::ScratchImage& image)
{
    StartupTrace::Scope startupScope("Textures.BrdfLut");
    return LoadOrBuild(L"brdf-lut", kBrdfLutSize, 1, false, image, [&] {
        return FillBrdfLut(image);
    });
}

bool BuildIrradiance(DirectX::ScratchImage& image)
{
    StartupTrace::Scope startupScope("Textures.Irradiance");
    const auto sampleSky = [](const Float3& direction, float) {
        return SampleProceduralPbrEnvironment(direction, kBlurriestSky);
    };
    return LoadOrBuild(L"irradiance", kIrradianceSize, 1, true, image, [&] {
        return BuildIrradianceCube(kIrradianceSize, kSkySampleCount, sampleSky, image);
    });
}

bool BuildPrefiltered(DirectX::ScratchImage& image)
{
    StartupTrace::Scope startupScope("Textures.PrefilteredEnvironment");
    const auto sampleSky = [](const Float3& direction, float roughness) {
        return SampleProceduralPbrEnvironment(direction, roughness * kBlurriestSky);
    };
    return LoadOrBuild(L"prefiltered-environment", kPrefilterSize, kPrefilterMipLevels, true, image, [&] {
        return BuildPrefilteredCube(kPrefilterSize, kPrefilterMipLevels, kSkySampleCount, sampleSky, image);
    });
}

bool BuildSkyCube(size_t cubeSize, DirectX::ScratchImage& outCube)
{
    cubeSize = (std::max)(cubeSize, size_t{1});
    DirectX::ScratchImage baseCube{};
    HRESULT hr = baseCube.InitializeCube(DXGI_FORMAT_R32G32B32A32_FLOAT, cubeSize, cubeSize, 1, 1);
    if (FAILED(hr)) {
        return false;
    }

    for (size_t face = 0; face < kCubeFaces; ++face) {
        const DirectX::Image* imageData = baseCube.GetImage(0, face, 0);
        assert(imageData != nullptr);
        for (size_t y = 0; y < cubeSize; ++y) {
            for (size_t x = 0; x < cubeSize; ++x) {
                const Float3 direction = TexelDirectionForCubeFace(face, x, y, cubeSize, cubeSize);
                StoreFloatCubePixel(imageData, x, y, SampleProceduralPbrEnvironment(direction, 0.0f));
            }
        }
    }

    DirectX::ScratchImage mipCube{};
    hr = DirectX::GenerateMipMaps(baseCube.GetImages(), baseCube.GetImageCount(), baseCube.GetMetadata(), DirectX::TEX_FILTER_DEFAULT, 0,
                                  mipCube);
    outCube = SUCCEEDED(hr) ? std::move(mipCube) : std::move(baseCube);
    return true;
}

} // namespace myEngine::environmentLight
