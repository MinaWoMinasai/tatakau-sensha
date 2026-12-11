#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include "externals/DirectXTex/DirectXTex.h"

namespace myEngine {

/// @brief テクスチャをsRGBとして扱うか、リニアなデータとして扱うかを表す。
enum class TextureColorSpace {
    SRGB,
    LinearData,
};

/// @brief 画像ファイルとメモリ上の画像を読み、GPU へ送る形にする処理。どのスレッドからでも呼べる。
namespace textureImage {
/// @brief 画像ファイルを読む。DDS とそれ以外で読み方が違う。
HRESULT LoadFile(const std::string& filePath, TextureColorSpace colorSpace, DirectX::ScratchImage& image);
/// @brief 2D の画像ファイルを、計算に使う浮動小数の形で読む。
bool LoadFileAsFloat(const std::string& filePath, DirectX::ScratchImage& image);
/// @brief ミップマップを作る。圧縮形式の画像はそのまま使う。
HRESULT GenerateMips(DirectX::ScratchImage image, TextureColorSpace colorSpace, DirectX::ScratchImage& mips);
/// @brief メモリ上の PNG や JPEG を読む。
HRESULT LoadMemory(const void* data, size_t size, TextureColorSpace colorSpace, DirectX::ScratchImage& image);
/// @brief 画像ファイルを読み、ミップマップを付ける。読めなければ例外を投げる。
std::shared_ptr<DirectX::ScratchImage> DecodeFile(const std::string& filePath, TextureColorSpace colorSpace);
/// @brief メモリ上の画像を読み、ミップマップを付ける。読めなければ例外を投げる。
std::shared_ptr<DirectX::ScratchImage> DecodeMemory(const void* data, size_t size, TextureColorSpace colorSpace);
} // namespace textureImage

} // namespace myEngine
