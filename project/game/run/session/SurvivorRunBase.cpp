#include "game/run/session/SurvivorRunController.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <optional>
#include <sstream>

// 育つ戦車の試作の拠点：持ち物のセーブ、出撃前に武器を選ぶ画面、区画の終わりに持ち帰る（計画書 p3 の W5）。

namespace gameplay {

using namespace survivorrun;

void SurvivorRunController::SyncSlotWeapons()
{
    for (size_t i = 0; i < weaponSlots_.size(); ++i) {
        weaponSlots_[i] = runSlots_[i].weapon.key.empty() ? -1 : survivor::FindWeapon(config_.weapons, runSlots_[i].weapon.key);
        slotDefs_[i] = weaponSlots_[i] >= 0 ? survivor::ApplyRarity(config_.weapons[static_cast<size_t>(weaponSlots_[i])], runSlots_[i].weapon.rarity,
                                                                  config_.crafting)
                                            : survivor::WeaponDefinition{};
    }
    // 機体の主武器は、機体の熱の倍率で上書きする（弾を数えないので、撃ち続けられる長さをここで決める）。
    if (weaponSlots_[0] >= 0 && Hero().primaryHeatScale > 0.0f) {
        slotDefs_[0].heatScale = Hero().primaryHeatScale;
    }
    // ショップの強化とパーク（K4）：主武器の威力、3段目の小さな爆発、冷却材の熱。
    if (weaponSlots_[0] >= 0) {
        slotDefs_[0].damageScale *= heroPrimaryDamage_;
        if (heroPrimaryBlast_ > 0.0f && slotDefs_[0].blastRadius <= 0.0f) {
            slotDefs_[0].blastRadius = heroPrimaryBlast_;
            slotDefs_[0].blastCenter = 1.0f;
            slotDefs_[0].blastSplash = 0.5f;
        }
    }
}

void SurvivorRunController::OpenBaseScreen()
{
    // 1台だけの版（計画書 p11 の D1）は、機体を選ぶ画面を出さずに始める。
    if (config_.heroes.single) {
        StartSortie();
        return;
    }
    baseScreenOpen_ = true;
    // 機体の遊び方：機体を選ぶ・解放する画面（K6）。
    const std::vector<int> order = HeroCardOrder();
    const auto selected = std::find(order.begin(), order.end(), hero_);
    heroCard_ = selected != order.end() ? static_cast<int>(selected - order.begin()) : 0;
    RefreshHeroSelect();
}

void SurvivorRunController::StartSortie()
{
    baseScreenOpen_ = false;
    heroSave_.selected = Hero().key;
    ++heroSave_.sorties;
    SaveHeroSaveFile();
}

} // namespace gameplay
