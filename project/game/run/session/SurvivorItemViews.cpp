#include "game/run/session/SurvivorItemViews.h"
#include "game/player/actor/Player.h"
#include "game/run/session/SurvivorHero.h"
#include <algorithm>
#include <cmath>

namespace gameplay::itemviews {

using Card = SurvivorItemScreen::WeaponCard;
using Item = SurvivorItemScreen::Item;
using View = SurvivorItemScreen::View;
using Filler = SurvivorOffer::Filler;
using Kind = SurvivorOffer::Kind;

namespace {
constexpr myEngine::Vector4 kPlain{0.7f, 0.95f, 1.0f, 1.0f};
constexpr myEngine::Vector4 kPointColor{1.0f, 0.85f, 0.35f, 1.0f};
constexpr std::array<const char*, 8> kWeaponIcons{"cannon", "machineGun", "grenade", "beam", "shotgun", "sniper", "homing", "ricochet"};
// 技の強化の絵：主武器、Q。
constexpr std::array<const char*, survivor::kUpgradeTargets> kUpgradeIcons{"chip_warhead", "chip_chainLightning"};

/// @brief 「名前　段2」の一行。
std::string UpgradeLine(const SurvivorHero& hero, int target)
{
    const survivor::AbilityDefinition& ability = hero.Build().UpgradeAbility(target);
    const std::string name = target == 0 && ability.kind == survivor::AbilityKind::None ? std::string("主武器") : ability.name;
    return name + "　段" + std::to_string(hero.Build().UpgradeTier(target));
}

/// @brief 主武器の段と、持っている専用スキル。
std::string MainText(const SurvivorHero& hero)
{
    std::string skills;
    for (size_t i = 0; i < survivor::kHeroSkillCount; ++i) {
        const auto skill = static_cast<survivor::HeroSkill>(i);
        if (const int tier = hero.Build().SkillTier(skill); tier > 0) {
            skills += (skills.empty() ? "\n専用 " : "・") + std::string(survivor::GetHeroSkillInfo(skill).name) + std::to_string(tier);
        }
    }
    return UpgradeLine(hero, 0) + skills;
}

/// @brief 持っている副武器を、短い名前と段で。
std::string SubWeaponText(const survivor::SpawnConfig& config, const SurvivorHero& hero)
{
    const int slots = config.heroes.subWeaponSlots;
    const std::string title =
        "副武器" + (slots > 0 ? std::to_string(hero.CountOwnedSubWeapons()) + "/" + std::to_string(slots) : std::string()) + " ";
    std::string subs;
    for (size_t i = 0; i < survivor::kSubWeaponCount; ++i) {
        const auto weapon = static_cast<survivor::SubWeapon>(i);
        if (const int tier = hero.SubWeaponTier(weapon); tier > 0) {
            subs += (subs.empty() ? title : "・") + std::string(survivor::GetSubWeaponInfo(weapon).shortName) + std::to_string(tier);
        }
    }
    return subs.empty() ? std::string("副武器なし") : subs;
}

/// @brief Q の段・持っているパーク・埋め草で増えた分。
std::string PerkText(const survivor::SpawnConfig& config, const SurvivorHero& hero)
{
    const SurvivorHeroBuild& build = hero.Build();
    // 札の右端からはみ出さないように改行する（段のあるパークは Lv を付けるので2つごと、無ければ3つごと）。
    const bool tiers = config.heroes.perkMaxTier > 1;
    const int columns = tiers ? 2 : 3;
    std::string perks;
    int owned = 0;
    for (size_t i = 0; i < build.Perks().size(); ++i) {
        if (build.PerkTier(i) > 0) {
            perks += (owned == 0             ? ""
                      : owned % columns == 0 ? "\n"
                                             : "・") +
                     build.Perks()[i].name + (tiers ? std::to_string(build.PerkTier(i)) : std::string());
            ++owned;
        }
    }
    const std::string title = config.heroes.perkSlots > 0
                                  ? "パーク" + std::to_string(build.CountPerks()) + "/" + std::to_string(config.heroes.perkSlots) + "\n"
                                  : std::string();
    std::string text = UpgradeLine(hero, survivor::kUltimateTarget) + "\n" + title + (perks.empty() ? std::string("パークなし") : perks);
    if (build.GetFillersTaken() > 0) {
        text += "\n埋め草 HP+" + std::to_string(build.GetFillerMaxHp()) + "・威力+" +
                std::to_string(static_cast<int>(std::round(build.GetFillerPower() * 100.0f))) + "%";
    }
    return text;
}
} // namespace

std::string Icon(const std::string& name)
{
    return "resources/survivor_icons/" + name + ".png";
}

std::string WeaponIcon(const std::string& key)
{
    const bool known = std::find(kWeaponIcons.begin(), kWeaponIcons.end(), key) != kWeaponIcons.end();
    return Icon("weapon_" + (known ? key : std::string("cannon")));
}

std::vector<std::string> IconPaths()
{
    std::vector<std::string> icons;
    for (const char* weapon : kWeaponIcons) {
        icons.push_back(WeaponIcon(weapon));
    }
    for (const char* name :
         {"money", "chip_armor", "chip_ram", "chip_warhead", "chip_loader", "chip_thruster", "chip_collector", "chip_cooler", "chip_pierce",
          "chip_chainLightning", "chip_killBurst", "chip_heavyWarhead", "chip_residualHeat", "chip_morale", "chip_default"}) {
        icons.push_back(Icon(name));
    }
    return icons;
}

View BuildBase(const std::string& pointTitle, const std::string& pointText, int points)
{
    View view;
    Item coin;
    coin.icon = Icon("money");
    coin.color = kPointColor;
    coin.count = points;
    coin.title = pointTitle;
    coin.body = pointText;
    view.header.push_back(coin);
    return view;
}

View BuildHero(const survivor::SpawnConfig& config, const SurvivorHero& hero, const Player& player, int points)
{
    View view = BuildBase("レベルポイント", "敵を倒すと入る。ショップで技の強化・パーク・修理・引き直しに使う。", points);
    view.showEmptyCells = false;
    const std::array<std::array<std::string, 3>, SurvivorItemScreen::kWeaponCards> cards{
        {{"主武器", WeaponIcon(hero.Hero().primary), MainText(hero)},
         {"副武器", Icon("chip_thruster"), SubWeaponText(config, hero)},
         {"Q・パーク", Icon("chip_morale"), PerkText(config, hero)}}};
    for (size_t i = 0; i < cards.size(); ++i) {
        Card& card = view.cards[i];
        card.empty = false;
        card.name = cards[i][0];
        card.stats = cards[i][2];
        card.item.icon = cards[i][1];
        card.item.color = kPlain;
        card.item.title = hero.Hero().name;
        card.item.body = card.stats;
    }
    // 左下の2つ：HP と傷、Q のゲージ。
    const bool wounded = player.GetVitality().GetWound() > 0;
    view.shield.icon = Icon("chip_armor");
    view.shield.color = wounded ? myEngine::Vector4{1.0f, 0.75f, 0.6f, 1.0f} : myEngine::Vector4{0.6f, 1.0f, 0.7f, 1.0f};
    view.shield.title = "HP " + std::to_string(player.GetHp()) + "/" + std::to_string(player.GetMaxHp()) + "　傷 " +
                        std::to_string(player.GetVitality().GetWound());
    view.shield.body = "傷は治すまで HP がそこまでしか戻らない。波の間に HP は戻らず、修理で傷を全部と HP を治す。";
    const float charge = (std::min)(1.0f, hero.GetUltimateCharge() / hero.Hero().ultimateCharge);
    view.support.icon = Icon("chip_morale");
    view.support.color = kPointColor;
    view.support.title = "Q " + std::to_string(static_cast<int>(charge * 100.0f)) + "%";
    view.support.body = "Q のゲージは、与えたダメージと回復した量で溜まる。満タンで " + hero.Ultimate().name + " を使える。";
    return view;
}

Item OfferItem(const SurvivorHero& hero, const SurvivorOffer& offer, int id)
{
    Item item;
    switch (offer.kind) {
    case Kind::Upgrade:
        item.icon = Icon(kUpgradeIcons[static_cast<size_t>(offer.index)]);
        item.color = {0.55f, 0.95f, 1.0f, 1.0f};
        break;
    case Kind::SubWeapon:
        item.icon = Icon(survivor::GetSubWeaponInfo(static_cast<survivor::SubWeapon>(offer.index)).icon);
        item.color = {0.5f, 1.4f, 0.75f, 1.0f};
        break;
    case Kind::Skill:
        item.icon = Icon(survivor::GetHeroSkillInfo(static_cast<survivor::HeroSkill>(offer.index)).icon);
        item.color = {1.0f, 0.6f, 1.4f, 1.0f};
        break;
    case Kind::Perk:
        item.icon = Icon("chip_default");
        item.color = {1.0f, 0.75f, 0.35f, 1.0f};
        break;
    case Kind::Filler:
        item.icon = Icon(offer.Is(Filler::Power) ? "chip_warhead" : "chip_armor");
        item.color = {0.85f, 0.85f, 0.9f, 1.0f};
        break;
    }
    item.kind = kOfferKind;
    item.id = id;
    item.title = hero.Build().OfferName(offer);
    item.body = hero.Build().OfferText(offer);
    return item;
}

} // namespace gameplay::itemviews
