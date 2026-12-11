#pragma once
#include <memory>
#include "Sprite.h"

namespace gameplay {

/// @brief 1色で塗る板に使う、真っ白な画像。
inline constexpr const char* kSolidTexture = "resources/white512x512.png";

/// @brief 1色で塗った板を作る。
std::unique_ptr<myEngine::Sprite> MakeSolidSprite(const myEngine::Vector2& position, const myEngine::Vector2& size,
                                                  const myEngine::Vector4& color);

/// @brief 板の位置・大きさ・色を変える。大きさがほとんど無いときは見えなくする。
void SetSolidSprite(myEngine::Sprite* sprite, const myEngine::Vector2& position, const myEngine::Vector2& size,
                    const myEngine::Vector4& color);

} // namespace gameplay
