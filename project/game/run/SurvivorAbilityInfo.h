#pragma once
#include "game/run/SurvivorHeroes.h"
#include <vector>

namespace survivor {
/// @brief 技を付ける場所。
enum class AbilitySlot {
    Primary, // 主武器（左クリック）
    Ultimate // 必殺技（Q・B）
};

/// @brief 強化の1段の文。full は持ち物とショップの説明、brief は強化の札の1行。
struct AbilityTierText {
    const char* full;
    const char* brief;
};

/// @brief 技の数値の1つ（調整パネル F2 と機体の表 F3 に出す）。その種類が使う値だけを並べる。
struct AbilityNumber {
    const char* label;
    float AbilityDefinition::* value;
    float step;
    float low;
    float high;
    const char* format;
};

/// @brief 技の種類ごとの、動き以外の決まり（名前・強化の段・調整できる数値）。技のファイル（game/run/hero/abilities/）に動きと一緒に書く。
struct AbilityInfo {
    /// @brief 機体の表に出す、種類の名前。
    const char* label;
    AbilitySlot slot;
    /// @brief 強化の札のアイコン（resources/endless_ui）。左の試し見せもこの名前で選ぶ。
    const char* icon;
    /// @brief 強化の段。並んでいる数が段の上限になる。
    std::vector<AbilityTierText> tiers;
    std::vector<AbilityNumber> numbers;
    /// @brief 段を技の数値に効かせる（無ければ、技の側が段を見て変える）。
    void (*applyTiers)(AbilityDefinition& ability, int tier) = nullptr;
};

/// @brief 種類の決まりを返す（game/run/hero/abilities/AbilityRegistry.cpp）。None は「主武器を武器のまま使う」ときの決まり。
const AbilityInfo& GetAbilityInfo(AbilityKind kind);
} // namespace survivor
