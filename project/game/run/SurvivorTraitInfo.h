#pragma once
#include "game/run/SurvivorHeroes.h"
#include <string>
#include <vector>

namespace survivor {
/// @brief 固有の働きの種類ごとの、動き以外の決まり（名前・調整できる数値・説明文）。働きのファイル（game/run/hero/traits/）に書く。
struct TraitInfo {
    /// @brief 機体の表に出す、種類の名前。
    const char* label;
    std::vector<PartNumber<TraitDefinition>> numbers;
    /// @brief 今の数値での1行の説明（機体を選ぶ画面に出す）。
    std::string (*describe)(const TraitDefinition& trait);
};

/// @brief 種類の決まりを返す（game/run/hero/traits/TraitRegistry.cpp）。
const TraitInfo& GetTraitInfo(TraitKind kind);

/// @brief 割合を「12」のような百分率の文字にする。
inline std::string PercentText(float ratio)
{
    return std::to_string(static_cast<int>(ratio * 100.0f + 0.5f));
}
} // namespace survivor
