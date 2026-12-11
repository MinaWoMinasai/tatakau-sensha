#pragma once
#include <span>
#include <string>
#include "externals/DirectXTex/DirectXTex.h"

/// @brief ファイルを読まずに、エンジンが始めから持つテクスチャ。材質に画像がないときの代わりと、環境の光に使う。
namespace myEngine::builtInTexture {

/// @brief 名前と、画像の作り方。
struct Entry {
    const std::string& (*path)();
    bool (*build)(DirectX::ScratchImage& image);
};

/// @brief 平らな面の法線。
const std::string& FlatNormalPath();
/// @brief 光のない水面の模様。
const std::string& BlackCausticsPath();
/// @brief 反射の強さの表。
const std::string& BrdfLutPath();
/// @brief 拡散の環境光。
const std::string& IrradiancePath();
/// @brief 粗さごとにぼかした反射の環境。
const std::string& PrefilteredEnvironmentPath();

/// @brief すべての画像。起動のときに、この順に作る。
std::span<const Entry> GetAll();

} // namespace myEngine::builtInTexture
