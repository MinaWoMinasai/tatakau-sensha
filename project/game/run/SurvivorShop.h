#pragma once
#include "game/run/SurvivorAbilityInfo.h"
#include "game/run/SurvivorHeroes.h"
#include "game/run/SurvivorPerks.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace survivor {
/// @brief 技の強化の対象：0 が主武器、1 が Q。
inline constexpr size_t kUpgradeTargets = 2;
inline constexpr int kUltimateTarget = 1;
/// @brief ショップの値段の段の数（これより上の段は、最後の値段のまま）。
inline constexpr int kMaxUpgradeTier = 3;

/// @brief ショップの設定（計画書 p4 の K4）。
/// @note 並ぶ数は offerCount（修理はいつも別に並ぶ）。引き直しは rerollCost で、引くたびに rerollStep 高くなる（波ごとに戻る）。
/// 技の強化の値段は段ごとに upgradePrices。perks はパークの一覧（SurvivorPerks.h。設定にだけある）。
struct ShopConfig {
    int offerCount = 5;
    int rerollCost = 50;
    int rerollStep = 25;
    std::array<int, kMaxUpgradeTier> upgradePrices{120, 250, 400};
    std::vector<PerkDefinition> perks;
};
// 技の強化（計画書 p4 の K4）。段ごとに変わることと文は、技の種類ごとに AbilityInfo（game/run/hero/abilities/）に書く。

/// @brief 強化の対象の技（0 は主武器の技、1 は Q）。
inline const AbilityDefinition& UpgradeTargetAbility(const HeroDefinition& hero, int target)
{
    return target == 0 ? hero.primaryAbility : hero.ultimate;
}

/// @brief 強化の段の上限（技の種類ごと。AbilityInfo::tiers の数）。
inline int MaxUpgradeTier(const HeroDefinition& hero, int target)
{
    return static_cast<int>(GetAbilityInfo(UpgradeTargetAbility(hero, target).kind).tiers.size());
}

/// @brief 強化の段を機体の技の数値に効かせる（AbilityInfo::applyTiers）。挙動が変わる分は、技の側が段を見て変える。
inline void ApplyUpgradeTiers(HeroDefinition& hero, const std::array<int, kUpgradeTargets>& tiers)
{
    auto apply = [](AbilityDefinition& ability, int tier) {
        if (const auto applyTiers = GetAbilityInfo(ability.kind).applyTiers) {
            applyTiers(ability, tier);
        }
    };
    apply(hero.primaryAbility, tiers[0]);
    apply(hero.ultimate, tiers[kUltimateTarget]);
}

/// @brief 主武器が武器のときの威力の倍率（1段ごとに ×1.15、2段まで）。
inline float PrimaryWeaponDamageScale(int tier)
{
    return std::pow(1.15f, static_cast<float>((std::min)(2, tier)));
}

/// @brief 主武器が武器のときの、3段目の小さな爆発の半径（無ければ0）。
inline float PrimaryWeaponBlastRadius(int tier)
{
    return tier >= 3 ? 1.3f : 0.0f;
}

/// @brief 主武器が技の部品か（Lv で数え、札の文も「主武器を強くする」にする）。
inline bool IsPrimaryAbility(const HeroDefinition& hero, int target)
{
    return target == 0 && hero.primaryAbility.kind != AbilityKind::None;
}

/// @brief 技の今の段から次の段へ上げたときの文。
inline const AbilityTierText& NextTierText(const HeroDefinition& hero, int target, int tier)
{
    const auto& tiers = GetAbilityInfo(UpgradeTargetAbility(hero, target).kind).tiers;
    static constexpr AbilityTierText kNone{"", ""};
    return tiers.empty() ? kNone : tiers[static_cast<size_t>((std::clamp)(tier, 0, static_cast<int>(tiers.size()) - 1))];
}

/// @brief 強化の名前（「弾幕 2段」など）。tier は今の段（買うと tier+1 段になる）。
inline std::string UpgradeOfferName(const HeroDefinition& hero, int target, int tier)
{
    const AbilityDefinition& ability = UpgradeTargetAbility(hero, target);
    // 主武器の技は Lv で数える（Lv1 が段0）。
    if (IsPrimaryAbility(hero, target)) {
        return ability.name + " Lv" + std::to_string(tier + 2);
    }
    return (target == 0 ? std::string("主武器") : ability.name) + " " + std::to_string(tier + 1) + "段";
}

/// @brief 強化の説明（ボタンと、次の段で変わること）。tier は今の段。
inline std::string UpgradeOfferText(const HeroDefinition& hero, int target, int tier)
{
    const std::string effect = NextTierText(hero, target, tier).full;
    if (IsPrimaryAbility(hero, target)) {
        return "主武器を強くする。\n" + effect;
    }
    return (target == 0 ? std::string("左クリック") : std::string("Q")) + " の技を強くする。\n" + effect;
}
} // namespace survivor
