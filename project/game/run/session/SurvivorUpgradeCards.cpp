#include "game/run/session/SurvivorUpgradeCards.h"
#include "game/run/SurvivorUpgradeEffects.h"
#include "game/run/session/SurvivorHero.h"
#include "game/ui/session/NeonMenuKit.h"
#include <algorithm>
#include <cmath>

// 強化の札と持ち物の枠の中身。1行の効果の文は SurvivorUpgradeEffects.h。

namespace gameplay {

using survivor::HeroSkill;
using survivor::SubWeapon;
using Filler = SurvivorOffer::Filler;
using Kind = SurvivorOffer::Kind;

namespace {
// 種類ごとの色：副武器は緑、パークは水色、専用スキルは紫、主武器・技は橙、埋め草は白に近い色。
constexpr myEngine::Vector4 kSubColor{0.24f, 1.0f, 0.66f, 1.0f};
constexpr myEngine::Vector4 kPerkColor{0.37f, 0.78f, 1.0f, 1.0f};
constexpr myEngine::Vector4 kSkillColor{0.75f, 0.48f, 1.0f, 1.0f};
constexpr myEngine::Vector4 kMainColor{1.0f, 0.70f, 0.28f, 1.0f};
constexpr myEngine::Vector4 kFillerColor{0.82f, 0.80f, 0.92f, 1.0f};
// 技の強化の対象のうち、画面に出す物：主武器と Q。
constexpr std::array<int, 2> kShownTargets{0, survivor::kUltimateTarget};
// 札の左上の小見出し。持ち物の欄の名前（主武器・Q、副武器、パーク）とそろえる。
constexpr const char* kSubCategory = "副武器";
constexpr const char* kPerkCategory = "パーク";
constexpr const char* kSkillCategory = "専用スキル";
constexpr const char* kFillerCategory = "おまけ";

const char* UpgradeCategory(int target)
{
    return target == survivor::kUltimateTarget ? "必殺技（Q）" : "主武器";
}

std::string LevelChange(int before)
{
    return before <= 0 ? std::string("Lv 1") : "Lv " + std::to_string(before) + " → " + std::to_string(before + 1);
}

std::string Percent(float ratio)
{
    return std::to_string(static_cast<int>(std::round(ratio * 100.0f))) + "%";
}

std::string UpgradeIcon(const survivor::HeroDefinition& hero, int target)
{
    return survivor::GetAbilityInfo(survivor::UpgradeTargetAbility(hero, target).kind).icon;
}

std::string UpgradeName(const survivor::HeroDefinition& hero, int target)
{
    const survivor::AbilityDefinition& ability = survivor::UpgradeTargetAbility(hero, target);
    return ability.kind != survivor::AbilityKind::None ? ability.name : std::string("主武器");
}

/// @brief 技の強化の対象になっているか（技の部品でない主武器は、いつもある）。
bool HasTarget(const survivor::HeroDefinition& hero, int target)
{
    return target == 0 || survivor::UpgradeTargetAbility(hero, target).kind != survivor::AbilityKind::None;
}

std::string SubIcon(SubWeapon weapon)
{
    return std::string("sub_") + survivor::GetSubWeaponInfo(weapon).key;
}

std::string SkillIcon(HeroSkill skill)
{
    return std::string("skill_") + survivor::GetHeroSkillInfo(skill).key;
}
} // namespace

std::string SurvivorUpgradeCards::PrimaryIcon() const
{
    return UpgradeIcon(hero_.Hero(), 0);
}

SurvivorUpgradeCards::Card SurvivorUpgradeCards::FillerCard(const SurvivorOffer& offer) const
{
    Card card;
    card.color = kFillerColor;
    card.category = kFillerCategory;
    card.name = hero_.Build().OfferName(offer);
    switch (static_cast<Filler>(offer.index)) {
    case Filler::Heal:
        card.icon = "filler_heal";
        card.effect = "HP を " + Percent(config_.heroes.fillerHeal) + " 回復";
        break;
    case Filler::MaxHp:
        card.icon = "filler_maxHp";
        card.effect = "最大HP +" + std::to_string(config_.heroes.fillerMaxHp);
        break;
    case Filler::Power:
        card.icon = "filler_power";
        card.effect = "すべての威力 +" + Percent(config_.heroes.fillerPower);
        break;
    }
    return card;
}

SurvivorUpgradeCards::Card SurvivorUpgradeCards::OfferCard(const SurvivorOffer& offer) const
{
    if (offer.kind == Kind::Filler) {
        return FillerCard(offer);
    }
    const SurvivorHeroBuild& build = hero_.Build();
    const size_t index = static_cast<size_t>(offer.index);
    Card card;
    card.awaken = build.Awakens(offer);
    int before = 0;
    bool single = false;
    switch (offer.kind) {
    case Kind::Skill: {
        const auto skill = static_cast<HeroSkill>(offer.index);
        before = build.SkillTier(skill);
        card.icon = SkillIcon(skill);
        card.color = kSkillColor;
        card.category = kSkillCategory;
        card.name = survivor::GetHeroSkillInfo(skill).name;
        card.effect = survivor::HeroSkillEffect(skill, before);
        break;
    }
    case Kind::SubWeapon: {
        const auto weapon = static_cast<SubWeapon>(offer.index);
        before = hero_.SubWeaponTier(weapon);
        card.icon = SubIcon(weapon);
        card.color = kSubColor;
        card.category = kSubCategory;
        card.name = survivor::GetSubWeaponInfo(weapon).name;
        card.effect = survivor::SubWeaponEffect(config_.subWeapons, weapon, before);
        break;
    }
    case Kind::Upgrade:
        before = build.UpgradeTier(offer.index) + 1; // 技は始めから持っているので、Lv1 が段0
        card.icon = UpgradeIcon(hero_.Hero(), offer.index);
        card.color = kMainColor;
        card.category = UpgradeCategory(offer.index);
        card.name = UpgradeName(hero_.Hero(), offer.index);
        card.effect = survivor::UpgradeEffect(hero_.Hero(), offer.index, build.UpgradeTier(offer.index));
        break;
    default: {
        const survivor::PerkDefinition& perk = build.PerkAt(index);
        before = build.PerkTier(index);
        single = build.PerkMaxTier(index) <= 1;
        card.icon = perk.Icon();
        card.color = kPerkColor;
        card.category = kPerkCategory;
        card.name = perk.name;
        card.effect = survivor::PerkChangeText(perk, before);
        break;
    }
    }
    card.level = single ? std::string() : LevelChange(before);
    card.badge = card.awaken ? "覚醒" : before == 0 ? "NEW" : "";
    card.tier = before + 1;
    return card;
}

std::vector<SurvivorUpgradeCards::Card> SurvivorUpgradeCards::OwnedCards() const
{
    std::vector<Card> cards;
    // 今の効き目を出す：持っている段に上げたときの1行（始めからある主武器の Lv1 だけは名前のみ）。
    const auto add = [&cards](const std::string& icon, const myEngine::Vector4& color, const std::string& name, int tier, int maxTier,
                              const std::string& effect) {
        Card card;
        card.icon = icon;
        card.color = color;
        card.name = name;
        card.level = maxTier > 1 ? "Lv " + std::to_string(tier) + (tier >= maxTier ? "　MAX" : "") : std::string();
        card.effect = effect;
        card.tier = tier;
        card.awaken = maxTier > 1 && tier >= maxTier;
        cards.push_back(card);
    };
    const survivor::HeroDefinition& hero = hero_.Hero();
    const SurvivorHeroBuild& build = hero_.Build();
    for (const int target : kShownTargets) {
        if (HasTarget(hero, target)) {
            const int tier = build.UpgradeTier(target);
            add(UpgradeIcon(hero, target), kMainColor, UpgradeName(hero, target), tier + 1, survivor::MaxUpgradeTier(hero, target) + 1,
                tier > 0 ? survivor::UpgradeEffect(hero, target, tier - 1) : std::string(" "));
        }
    }
    for (size_t i = 0; i < survivor::kSubWeaponCount; ++i) {
        const auto weapon = static_cast<SubWeapon>(i);
        if (const int tier = hero_.SubWeaponTier(weapon); tier > 0) {
            add(SubIcon(weapon), kSubColor, survivor::GetSubWeaponInfo(weapon).name, tier, survivor::kMaxSubWeaponTier,
                survivor::SubWeaponEffect(config_.subWeapons, weapon, tier - 1));
        }
    }
    for (size_t i = 0; i < survivor::kHeroSkillCount; ++i) {
        const auto skill = static_cast<HeroSkill>(i);
        if (const int tier = build.SkillTier(skill); tier > 0) {
            add(SkillIcon(skill), kSkillColor, survivor::GetHeroSkillInfo(skill).name, tier, survivor::kHeroSkillMaxTier,
                survivor::HeroSkillEffect(skill, tier - 1));
        }
    }
    for (size_t i = 0; i < build.Perks().size(); ++i) {
        if (const int tier = build.PerkTier(i); tier > 0) {
            // パークは合計の値（段の無い物は説明）。
            const survivor::PerkDefinition& perk = build.Perks()[i];
            add(perk.Icon(), kPerkColor, perk.name, tier, build.PerkMaxTier(i),
                build.PerkMaxTier(i) > 1 ? survivor::PerkTotalText(perk, tier) : perk.text);
        }
    }
    return cards;
}

std::vector<SurvivorUpgradeCards::Group> SurvivorUpgradeCards::OwnedGroups() const
{
    using Slot = SurvivorLevelUpScreen::Slot;
    const survivor::HeroDefinition& hero = hero_.Hero();
    const SurvivorHeroBuild& build = hero_.Build();
    Group main{"主武器・Q", {}}, subs{"副武器", {}}, perks{"パーク", {}}, skills{"専用", {}};
    for (const int target : kShownTargets) {
        if (HasTarget(hero, target)) {
            main.slots.push_back(
                {UpgradeIcon(hero, target), kMainColor, build.UpgradeTier(target) + 1, survivor::MaxUpgradeTier(hero, target) + 1});
        }
    }
    for (size_t i = 0; i < survivor::kSubWeaponCount; ++i) {
        const auto weapon = static_cast<SubWeapon>(i);
        if (hero_.SubWeaponTier(weapon) > 0) {
            subs.slots.push_back({SubIcon(weapon), kSubColor, hero_.SubWeaponTier(weapon), survivor::kMaxSubWeaponTier});
        }
    }
    for (size_t i = 0; i < build.Perks().size(); ++i) {
        if (build.PerkTier(i) > 0) {
            perks.slots.push_back({build.Perks()[i].Icon(), kPerkColor, build.PerkTier(i), build.PerkMaxTier(i)});
        }
    }
    for (size_t i = 0; i < survivor::kHeroSkillCount; ++i) {
        const auto skill = static_cast<HeroSkill>(i);
        if (build.SkillTier(skill) > 0) {
            skills.slots.push_back({SkillIcon(skill), kSkillColor, build.SkillTier(skill), survivor::kHeroSkillMaxTier});
        }
    }
    // 空いている枠も出す（設定の枠の数まで）。
    const auto fill = [](Group& group, int slots) {
        while (static_cast<int>(group.slots.size()) < slots) {
            group.slots.push_back(Slot{});
        }
    };
    if (config_.heroes.subWeapons) {
        fill(subs, config_.heroes.subWeaponSlots);
    }
    fill(perks, config_.heroes.perkSlots);
    return {main, subs, perks, skills};
}

void SurvivorUpgradeCards::QueueGear(NeonMenuKit& kit, float top, bool oneRow) const
{
    // 主武器と Q（と専用スキル）・副武器・パークの順に、右寄せで並べる。
    const std::vector<Group> groups = OwnedGroups();
    std::vector<std::vector<SurvivorLevelUpScreen::Slot>> rows{groups[0].slots, groups[1].slots, groups[2].slots};
    rows[0].insert(rows[0].end(), groups[3].slots.begin(), groups[3].slots.end());
    if (oneRow) {
        for (auto& row : rows) {
            std::erase_if(row, [](const auto& slot) {
                return slot.icon.empty();
            });
        }
        rows[1].insert(rows[1].end(), rows[2].begin(), rows[2].end());
        rows.pop_back();
    }
    constexpr float kRight = 1203.2f, kStep = 76.8f, kRowStep = 89.6f;
    float y = top;
    for (const auto& row : rows) {
        float x = kRight - 32.0f - kStep * static_cast<float>(row.empty() ? 0 : row.size() - 1);
        for (const auto& slot : row) {
            kit.Cell(slot.icon, x, y, slot.color, slot.tier, slot.maxTier);
            x += kStep;
        }
        y += row.empty() ? 0.0f : kRowStep;
    }
}

} // namespace gameplay
