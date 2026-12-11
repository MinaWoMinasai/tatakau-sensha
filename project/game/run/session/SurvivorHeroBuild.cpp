#include "game/run/session/SurvivorHeroBuild.h"
#include "game/run/hero/HeroAbilityCore.h"
#include <algorithm>
#include <cmath>

// 機体の組み立て：段とパークの効き目、選べる札の引き方・名前・文。

namespace gameplay {

using survivor::PerkStat;
using Kind = SurvivorOffer::Kind;
using Filler = SurvivorOffer::Filler;

namespace {
/// @brief レベルアップで並べる札の数。
constexpr size_t kLevelUpOffers = 3;

/// @brief 札の種類ごとの上限を決める分け方：技の強化・パーク・副武器・専用スキル・主武器のほかの技の強化。
enum class Group : size_t {
    Upgrade,
    Perk,
    SubWeapon,
    Skill,
    OtherUpgrade,
    Count
};

/// @brief splitUpgrades なら、主武器とほかの技の強化を別の種類に数える。
Group GroupOf(const SurvivorOffer& offer, bool splitUpgrades)
{
    switch (offer.kind) {
    case Kind::Upgrade:
        return splitUpgrades && !offer.IsMainWeapon() ? Group::OtherUpgrade : Group::Upgrade;
    case Kind::SubWeapon:
        return Group::SubWeapon;
    case Kind::Skill:
        return Group::Skill;
    default:
        return Group::Perk;
    }
}

std::string Percent(float ratio)
{
    return std::to_string(static_cast<int>(std::round(ratio * 100.0f)));
}
} // namespace

void SurvivorHeroBuild::Reset()
{
    upgradeTiers_.fill(0);
    skillTiers_.fill(0);
    perkTiers_.clear();
    fillerMaxHp_ = 0;
    fillerPower_ = 0.0f;
    fillersTaken_ = 0;
    mainOfferMissed_ = -1;
    mainOffers_ = 0;
    levelUpsOpened_ = 0;
}

const survivor::AbilityDefinition& SurvivorHeroBuild::UpgradeAbility(int target) const
{
    return survivor::UpgradeTargetAbility(core_.Hero(), target);
}

const survivor::PerkDefinition& SurvivorHeroBuild::PerkAt(size_t index) const
{
    static const survivor::PerkDefinition kNone;
    return index < Perks().size() ? Perks()[index] : kNone;
}

int SurvivorHeroBuild::PerkTier(size_t index) const
{
    const auto it = perkTiers_.find(PerkAt(index).key);
    return it != perkTiers_.end() ? it->second : 0;
}

int SurvivorHeroBuild::PerkMaxTier(size_t index) const
{
    // 1回きりの物（予備の動力など）は、パークの maxTier まで。
    const int own = PerkAt(index).maxTier;
    return own > 0 ? (std::min)(own, config_.heroes.perkMaxTier) : config_.heroes.perkMaxTier;
}

void SurvivorHeroBuild::SetPerkTier(size_t index, int tier)
{
    if (index < Perks().size()) {
        perkTiers_[Perks()[index].key] = (std::clamp)(tier, 0, PerkMaxTier(index));
    }
}

size_t SurvivorHeroBuild::FirstNewPerk() const
{
    const auto it = std::find_if(Perks().begin(), Perks().end(), [](const survivor::PerkDefinition& perk) {
        return perk.key == "crit";
    });
    return static_cast<size_t>(it - Perks().begin());
}

bool SurvivorHeroBuild::HasPerkStat(PerkStat stat) const
{
    const survivor::HeroDefinition& hero = core_.Hero();
    for (size_t i = 0; i < Perks().size(); ++i) {
        if (Perks()[i].Changes(stat) && (PerkTier(i) > 0 || (hero.innatePerk == Perks()[i].key && hero.innatePerkTier > 0))) {
            return true;
        }
    }
    return false;
}

float SurvivorHeroBuild::PerkSum(PerkStat stat) const
{
    const survivor::HeroDefinition& hero = core_.Hero();
    float sum = 0.0f;
    for (size_t i = 0; i < Perks().size(); ++i) {
        for (const survivor::PerkEffect& effect : Perks()[i].effects) {
            if (effect.stat == stat) {
                const int innate = hero.innatePerk == Perks()[i].key ? hero.innatePerkTier : 0;
                sum += effect.value * static_cast<float>(PerkTier(i) + innate);
            }
        }
    }
    return sum;
}

int SurvivorHeroBuild::CountPerks() const
{
    int owned = 0;
    for (size_t i = 0; i < Perks().size(); ++i) {
        owned += PerkTier(i) > 0 ? 1 : 0;
    }
    return owned;
}

int SurvivorHeroBuild::OfferTier(const SurvivorOffer& offer) const
{
    const size_t index = static_cast<size_t>(offer.index);
    switch (offer.kind) {
    case Kind::Upgrade:
        return UpgradeTier(offer.index);
    case Kind::Perk:
        return PerkTier(index);
    case Kind::SubWeapon:
        return core_.GetSubWeaponTiers()[index];
    case Kind::Skill:
        return skillTiers_[index];
    default:
        return 0;
    }
}

int SurvivorHeroBuild::OfferMaxTier(const SurvivorOffer& offer) const
{
    switch (offer.kind) {
    case Kind::Upgrade:
        return survivor::MaxUpgradeTier(core_.Hero(), offer.index);
    case Kind::Perk:
        return PerkMaxTier(static_cast<size_t>(offer.index));
    case Kind::SubWeapon:
        return survivor::kMaxSubWeaponTier;
    case Kind::Skill:
        return survivor::kHeroSkillMaxTier;
    default:
        return 0;
    }
}

std::vector<SurvivorOffer> SurvivorHeroBuild::OfferPool(bool withSubWeapons) const
{
    std::vector<SurvivorOffer> pool;
    const auto add = [&](const SurvivorOffer& offer) {
        if (OfferTier(offer) < OfferMaxTier(offer)) {
            pool.push_back(offer);
        }
    };
    for (int target = 0; target < static_cast<int>(survivor::kUpgradeTargets); ++target) {
        if (target == 0 || UpgradeAbility(target).kind != survivor::AbilityKind::None) {
            add({Kind::Upgrade, target});
        }
    }
    // 枠：持っている数が枠に届いたら、持っていない物は並べない（持っている物の段上げだけ）。
    const auto& heroes = config_.heroes;
    const bool perksFull = heroes.perkSlots > 0 && CountPerks() >= heroes.perkSlots;
    // 今の設定で効く効き目が1つも無いパークは並べない（スパナの落ちない設定の、整備の手配など）。
    const bool healDrops = heroes.healDropChance > 0.0f && heroes.healDropHeal > 0.0f;
    const auto works = [healDrops](const survivor::PerkEffect& effect) {
        return effect.stat != PerkStat::HealDrop || healDrops;
    };
    for (size_t i = 0; i < Perks().size(); ++i) {
        const auto& effects = Perks()[i].effects;
        if ((PerkTier(i) > 0 || !perksFull) && std::any_of(effects.begin(), effects.end(), works)) {
            add({Kind::Perk, static_cast<int>(i)});
        }
    }
    // 専用スキルは、この機体の物だけ。
    if (heroes.heroSkills && heroes.levelUps) {
        for (size_t i = 0; i < survivor::kHeroSkillCount; ++i) {
            if (core_.Hero().key == survivor::GetHeroSkillInfo(static_cast<survivor::HeroSkill>(i)).hero) {
                add({Kind::Skill, static_cast<int>(i)});
            }
        }
    }
    if (withSubWeapons) {
        const bool subsFull = heroes.subWeaponSlots > 0 && core_.CountOwnedSubWeapons() >= heroes.subWeaponSlots;
        for (size_t i = 0; i < survivor::kSubWeaponCount; ++i) {
            if (core_.GetSubWeaponTiers()[i] > 0 || !subsFull) {
                add({Kind::SubWeapon, static_cast<int>(i)});
            }
        }
    }
    return pool;
}

std::vector<SurvivorOffer> SurvivorHeroBuild::RollLevelUp(std::mt19937& random)
{
    const auto& heroes = config_.heroes;
    std::vector<SurvivorOffer> pool = OfferPool(heroes.subWeapons);
    const std::array<std::pair<Filler, bool>, 3> fillers{
        {{Filler::Heal, heroes.fillerHeal > 0.0f}, {Filler::MaxHp, heroes.fillerMaxHp > 0}, {Filler::Power, heroes.fillerPower > 0.0f}}};
    if (pool.empty() && std::none_of(fillers.begin(), fillers.end(), [](const auto& filler) {
            return filler.second;
        })) {
        return {};
    }
    // 覚醒の手前の物は優先して並べる。
    std::shuffle(pool.begin(), pool.end(), random);
    std::stable_sort(pool.begin(), pool.end(), [this](const SurvivorOffer& a, const SurvivorOffer& b) {
        return Awakens(a) && !Awakens(b);
    });
    // 主武器の札：最初と、続けて出なかったときは、必ず並べる（上がりきっていれば候補に無い）。
    const int pity = heroes.mainOfferPity;
    const auto isMain = [](const SurvivorOffer& offer) {
        return offer.IsMainWeapon();
    };
    if (pity > 0 && (mainOfferMissed_ < 0 || mainOfferMissed_ >= pity - 1)) {
        if (const auto main = std::find_if(pool.begin(), pool.end(), isMain); main != pool.end()) {
            std::rotate(pool.begin(), main, main + 1);
        }
    }
    // 種類ごとの上限まで、並べた順に取り、足りなければ残りから足す。副武器が無いときは技の強化2つ・パーク1つまで。
    constexpr size_t kGroups = static_cast<size_t>(Group::Count);
    const std::array<int, kGroups> limits =
        heroes.subWeapons ? std::array<int, kGroups>{1, 1, 1, 1, 1} : std::array<int, kGroups>{2, 1, 0, 1, 1};
    std::array<int, kGroups> taken{};
    std::vector<SurvivorOffer> offers;
    for (const SurvivorOffer& offer : pool) {
        const size_t group = static_cast<size_t>(GroupOf(offer, pity > 0));
        if (offers.size() < kLevelUpOffers && taken[group] < limits[group]) {
            offers.push_back(offer);
            ++taken[group];
        }
    }
    for (const SurvivorOffer& offer : pool) {
        if (offers.size() < kLevelUpOffers && std::find(offers.begin(), offers.end(), offer) == offers.end()) {
            offers.push_back(offer);
        }
    }
    for (const auto& [filler, on] : fillers) {
        if (on && offers.size() < kLevelUpOffers) {
            offers.push_back(SurvivorOffer::MakeFiller(filler));
        }
    }
    const bool mainOffered = std::any_of(offers.begin(), offers.end(), isMain);
    mainOfferMissed_ = mainOffered ? 0 : (std::max)(0, mainOfferMissed_) + 1;
    mainOffers_ += mainOffered ? 1 : 0;
    ++levelUpsOpened_;
    return offers;
}

bool SurvivorHeroBuild::Awakens(const SurvivorOffer& offer) const
{
    const bool awakening = offer.kind == Kind::Upgrade || offer.kind == Kind::SubWeapon || offer.kind == Kind::Skill;
    return awakening && OfferTier(offer) == OfferMaxTier(offer) - 1;
}

std::string SurvivorHeroBuild::OfferName(const SurvivorOffer& offer) const
{
    const int tier = OfferTier(offer);
    switch (offer.kind) {
    case Kind::Upgrade:
        return survivor::UpgradeOfferName(core_.Hero(), offer.index, tier);
    case Kind::Perk: {
        // 段のあるパークは、上げた後の Lv を付ける。
        const std::string& name = PerkAt(static_cast<size_t>(offer.index)).name;
        return OfferMaxTier(offer) > 1 ? name + " Lv" + std::to_string(tier + 1) : name;
    }
    case Kind::SubWeapon:
        return survivor::SubWeaponOfferName(static_cast<survivor::SubWeapon>(offer.index), tier);
    case Kind::Skill:
        return survivor::HeroSkillOfferName(static_cast<survivor::HeroSkill>(offer.index), tier);
    case Kind::Filler:
        break;
    }
    static constexpr std::array<const char*, 3> kFillerNames{"修理キット", "装甲の継ぎ足し", "火薬の増量"};
    return kFillerNames[static_cast<size_t>(offer.index)];
}

std::string SurvivorHeroBuild::OfferText(const SurvivorOffer& offer) const
{
    const int tier = OfferTier(offer);
    switch (offer.kind) {
    case Kind::Upgrade:
        return survivor::UpgradeOfferText(core_.Hero(), offer.index, tier);
    case Kind::Perk:
        return PerkOfferText(static_cast<size_t>(offer.index));
    case Kind::SubWeapon:
        return survivor::SubWeaponOfferText(config_.subWeapons, static_cast<survivor::SubWeapon>(offer.index), tier);
    case Kind::Skill:
        return survivor::HeroSkillOfferText(static_cast<survivor::HeroSkill>(offer.index), tier);
    default:
        return FillerText(offer) + "\n（選ぶ物が残っていないときに並ぶ）";
    }
}

std::string SurvivorHeroBuild::PerkOfferText(size_t index) const
{
    const survivor::PerkDefinition& perk = PerkAt(index);
    if (PerkMaxTier(index) <= 1) {
        return perk.text;
    }
    const int next = PerkTier(index) + 1;
    return perk.text + "\nLv" + std::to_string(next) + "/" + std::to_string(PerkMaxTier(index)) + "：" +
           survivor::PerkTotalText(perk, next);
}

std::string SurvivorHeroBuild::FillerText(const SurvivorOffer& offer) const
{
    switch (static_cast<Filler>(offer.index)) {
    case Filler::Heal:
        return "HP を最大HPの " + Percent(config_.heroes.fillerHeal) + "% 回復する（傷も同じだけ治る）";
    case Filler::MaxHp:
        return "最大HP +" + std::to_string(config_.heroes.fillerMaxHp) + "（今 +" + std::to_string(fillerMaxHp_) + "）";
    default:
        return "すべての威力 +" + Percent(config_.heroes.fillerPower) + "%（今 +" + Percent(fillerPower_) + "%）";
    }
}

bool SurvivorHeroBuild::Take(const SurvivorOffer& offer)
{
    const size_t index = static_cast<size_t>(offer.index);
    switch (offer.kind) {
    case Kind::Upgrade:
        upgradeTiers_[index] = (std::min)(OfferMaxTier(offer), upgradeTiers_[index] + 1);
        return true;
    case Kind::Perk:
        SetPerkTier(index, PerkTier(index) + 1);
        return true;
    case Kind::SubWeapon:
        core_.SetSubWeaponTier(index, core_.GetSubWeaponTiers()[index] + 1);
        return false;
    case Kind::Skill:
        skillTiers_[index] = (std::min)(survivor::kHeroSkillMaxTier, skillTiers_[index] + 1);
        return false;
    case Kind::Filler:
        break;
    }
    ++fillersTaken_;
    if (offer.Is(Filler::MaxHp)) {
        fillerMaxHp_ += config_.heroes.fillerMaxHp;
        return true;
    }
    if (offer.Is(Filler::Power)) {
        fillerPower_ += config_.heroes.fillerPower;
    }
    return false;
}

} // namespace gameplay
