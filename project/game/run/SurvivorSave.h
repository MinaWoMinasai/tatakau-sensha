#pragma once
#include "game/run/SurvivorLoot.h"
#include <string>
#include <vector>

namespace survivor {
/// @brief 枠に入れる武器1つ（武器の設定での名前と、レア度）。
struct BaseWeapon {
    std::string key;
    Rarity rarity = Rarity::Common;
    /// @brief 付けているチップ（休憩部屋で付ける。数は ChipSlots まで）。
    std::vector<LootBag::Chip> chips;

    bool operator==(const BaseWeapon&) const = default;
};

} // namespace survivor
