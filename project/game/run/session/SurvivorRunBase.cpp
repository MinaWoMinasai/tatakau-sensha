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

void SurvivorRunController::SyncPrimaryWeapon()
{
    if (primaryWeapon_ < 0 || static_cast<size_t>(primaryWeapon_) >= config_.weapons.size()) {
        primaryDef_ = {};
        return;
    }
    primaryDef_ = config_.weapons[static_cast<size_t>(primaryWeapon_)];
    // 機体の主武器は、機体の熱の倍率で上書きする（弾を数えないので、撃ち続けられる長さをここで決める）。
    if (Hero().primaryHeatScale > 0.0f) {
        primaryDef_.heatScale = Hero().primaryHeatScale;
    }
    // ショップの強化とパーク（K4）：主武器の威力、3段目の小さな爆発。
    primaryDef_.damageScale *= heroPrimaryDamage_;
    if (heroPrimaryBlast_ > 0.0f && primaryDef_.blastRadius <= 0.0f) {
        primaryDef_.blastRadius = heroPrimaryBlast_;
        primaryDef_.blastCenter = 1.0f;
        primaryDef_.blastSplash = 0.5f;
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
