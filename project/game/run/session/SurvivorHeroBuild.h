#pragma once
#include "game/run/SurvivorHeroSkills.h"
#include "game/run/SurvivorShop.h"
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/SurvivorSubWeapons.h"
#include "game/run/session/SurvivorOffer.h"
#include <array>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace gameplay {
class HeroAbilityCore;

/// @brief 機体の組み立て：技の強化・パーク・専用スキルの段と、埋め草で増えた分を持ち、次に選べる札を決める。
/// @note 副武器の段は、動かす側の HeroAbilityCore が持つ（ここは読んで、選んだときに上げるだけ）。機体の値に効かせるのは SurvivorHero。
class SurvivorHeroBuild {
public:
    SurvivorHeroBuild(const survivor::SpawnConfig& config, HeroAbilityCore& core) : config_(config), core_(core) {}

    /// @brief 何も選んでいない状態へ戻す（機体を選んだとき）。
    void Reset();

    // ---- 段 ----
    /// @brief 技の強化の段（0 主武器、1 Q）。
    int UpgradeTier(int target) const
    {
        return upgradeTiers_[static_cast<size_t>(target)];
    }

    void SetUpgradeTier(int target, int tier)
    {
        upgradeTiers_[static_cast<size_t>(target)] = tier;
    }

    const std::array<int, survivor::kUpgradeTargets>& GetUpgradeTiers() const
    {
        return upgradeTiers_;
    }

    int SkillTier(survivor::HeroSkill skill) const
    {
        return skillTiers_[static_cast<size_t>(skill)];
    }

    void SetSkillTier(survivor::HeroSkill skill, int tier)
    {
        skillTiers_[static_cast<size_t>(skill)] = tier;
    }

    const std::array<int, survivor::kHeroSkillCount>& GetSkillTiers() const
    {
        return skillTiers_;
    }

    // ---- パーク ----
    /// @brief パークの一覧（設定の shop.perks）と、その i 番目。範囲の外（調整パネルで一覧が減った直後など）なら、効き目の無い空のパーク。
    const std::vector<survivor::PerkDefinition>& Perks() const
    {
        return config_.shop.perks;
    }

    const survivor::PerkDefinition& PerkAt(size_t index) const;
    /// @brief i 番目のパークの段（0 は持っていない）と、その上限。
    int PerkTier(size_t index) const;
    int PerkMaxTier(size_t index) const;
    void SetPerkTier(size_t index, int tier);

    void ClearPerks()
    {
        perkTiers_.clear();
    }

    /// @brief パークの効き目は、すべてこの2つで決まる：選んだ段に、機体の固有パッシブの段を足して合計する。
    bool HasPerkStat(survivor::PerkStat stat) const;
    float PerkSum(survivor::PerkStat stat) const;
    /// @brief 自動確認で先に選ぶパークの始まり（会心の照準）の番号。
    size_t FirstNewPerk() const;

    // ---- 数と記録 ----
    int CountPerks() const;

    /// @brief 埋め草で増えた最大HP・威力と、選んだ回数。
    int GetFillerMaxHp() const
    {
        return fillerMaxHp_;
    }

    float GetFillerPower() const
    {
        return fillerPower_;
    }

    int GetFillersTaken() const
    {
        return fillersTaken_;
    }

    /// @brief 札を並べた回数と、主武器の札が出た回数。
    int GetLevelUpsOpened() const
    {
        return levelUpsOpened_;
    }

    int GetMainOffers() const
    {
        return mainOffers_;
    }

    // ---- 札 ----
    /// @brief 強化の対象の技の部品。
    const survivor::AbilityDefinition& UpgradeAbility(int target) const;
    /// @brief 並べられる物：上がりきっていない技の強化・パーク・専用スキル。withSubWeapons なら副武器も入れる。
    std::vector<SurvivorOffer> OfferPool(bool withSubWeapons) const;
    /// @brief レベルアップの3枚を引く。選ぶ物が何も無ければ空。
    std::vector<SurvivorOffer> RollLevelUp(std::mt19937& random);
    /// @brief 覚醒（最後の段）の手前か（優先して並べ、金色にする）。
    bool Awakens(const SurvivorOffer& offer) const;
    std::string OfferName(const SurvivorOffer& offer) const;
    std::string OfferText(const SurvivorOffer& offer) const;
    /// @brief 選んだ物の段を上げる。機体の値を作り直す必要があれば真。
    bool Take(const SurvivorOffer& offer);

private:
    std::string PerkOfferText(size_t index) const;
    std::string FillerText(const SurvivorOffer& offer) const;
    /// @brief 段のある物の、今の段と上限（埋め草は 0 と 0）。
    int OfferTier(const SurvivorOffer& offer) const;
    int OfferMaxTier(const SurvivorOffer& offer) const;

    const survivor::SpawnConfig& config_;
    HeroAbilityCore& core_;
    std::array<int, survivor::kUpgradeTargets> upgradeTiers_{};
    std::array<int, survivor::kHeroSkillCount> skillTiers_{};
    /// @brief パークの段。調整パネルで一覧の順や数が変わっても付いていくよう、パークの名前（key）で覚える。
    std::map<std::string, int> perkTiers_;
    int fillerMaxHp_ = 0;
    float fillerPower_ = 0.0f;
    int fillersTaken_ = 0;
    /// @brief 主武器の札が出なかった続きの回数（-1 は、まだ1回も並べていない）。
    int mainOfferMissed_ = -1;
    int mainOffers_ = 0;
    int levelUpsOpened_ = 0;
};
} // namespace gameplay
