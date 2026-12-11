#pragma once
#include <string>

namespace myEngine {

class TextureManager;

/// @brief 材質の値を1つ持つ画像と、読む成分。画像がなければ fallback を使う。
struct PackedMaterialSource {
    std::string path;
    float channel = 0.0f;
    float fallback = 1.0f;
};

/// @brief 環境遮蔽・粗さ・金属らしさを、赤・緑・青の成分に入れた1枚の画像を作って登録する。
/// @return 登録した名前。3つとも画像がなければ空。
std::string CreatePackedMaterialTexture(TextureManager& textures, const PackedMaterialSource& metallic,
                                        const PackedMaterialSource& roughness, const PackedMaterialSource& occlusion);

} // namespace myEngine
