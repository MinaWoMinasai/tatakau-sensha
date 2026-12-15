#pragma once
#include "Calculation.h"
#include "Struct.h"
#include <algorithm>
#include <cmath>

namespace gameplay {

/// @brief 色相（0〜1 で1周）と濃さ（0 で白、1 で原色）から、一番強い成分が 1 の色を作る。
/// 時間や場所で色相を流すと、虹色がうねって見える（カラーサイクル）。
inline myEngine::Vector3 RainbowColor(float hue, float saturation)
{
    hue -= std::floor(hue);
    const auto channel = [hue](float offset) {
        const float h = std::fmod(hue * 6.0f + offset, 6.0f);
        return (std::clamp)(std::abs(h - 3.0f) - 1.0f, 0.0f, 1.0f);
    };
    const myEngine::Vector3 pure{channel(0.0f), channel(4.0f), channel(2.0f)};
    return pure * saturation + myEngine::Vector3{1.0f, 1.0f, 1.0f} * (1.0f - saturation);
}

} // namespace gameplay
