#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/hero/HeroAbilityCore.h"
#include "game/run/session/SurvivorHeroBuild.h"
#include <functional>
#include <string>

namespace gameplay {
class SurvivorRival;
struct SurvivorRunState;

/// @brief 無限の場の自機の機体：設定から選んで主武器を構え、組み立て（強化・パーク）を値に効かせる。技を動かすのは HeroAbilityCore。
/// @note 体力の決まり（1回の被弾の上限・傷など）もここで自機に渡す。どの機体を使えるかは SurvivorHeroRoster。
class SurvivorHero final : public HeroAbilityCore {
public:
    SurvivorHero(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state, const SurvivorRival& rival)
        : HeroAbilityCore(world), world_(world), config_(config), state_(state), rival_(rival), build_(config, *this)
    {
    }

    // 部品の位置と色は、欠片の引き寄せ・見た目が使う。
    using HeroAbilityCore::Companions;
    using HeroAbilityCore::HeroColor;

    /// @brief 設定の index 番目の機体を選び、組み立てを空にする。主武器が見つからなければ偽（機体を使わない）。
    bool Select(size_t index);
    /// @brief 選んだ機体の主武器を構え、最大HP（満タン）と体力の決まりを自機に入れる。
    void Deploy();
    /// @brief 選んだ機体に、強化の段とパークを効かせ直す。heal なら HP を満タンにする。
    void Rebuild(bool heal);
    /// @brief 札を1枚選ぶ：段を上げ（埋め草なら効かせ）、機体の値を作り直す。
    void Take(const SurvivorOffer& offer);
    /// @brief 主武器を自機に入れ直す。keepHeat なら今の熱を控えて戻し、偽なら熱を0にする。
    void EquipPrimary(bool keepHeat);
    /// @brief 調整パネルで変えた設定から、主武器と固有の能力を入れ直す（熱は控えて戻す）。
    void ReloadNumbers();
    /// @brief 体力の決まり（被弾の上限・傷・間隔）を自機に入れる。
    void ApplyHealthRules();

    /// @brief 機体を選び終えているか。
    bool IsReady() const
    {
        return index_ >= 0;
    }

    /// @brief 設定の heroes の何番目か。選んでいなければ -1。
    int GetIndex() const
    {
        return index_;
    }

    /// @brief 主武器の値（強化を効かせた後）。機体を選ぶ前は nullptr。
    const survivor::WeaponDefinition* ActiveWeapon() const
    {
        return weapon_ >= 0 ? &weaponDef_ : nullptr;
    }

    /// @brief 主武器の名前（記録に書く）。
    const std::string& GetWeaponKey() const
    {
        return weaponKey_;
    }

    /// @brief 主武器が上がりきった区画の時刻（秒）。まだなら負。
    float GetMainMaxedAt() const
    {
        return mainMaxedAt_;
    }

    /// @brief 操作の案内の一行（機体の技の名前から作る）。
    std::string ControlsText() const;

    SurvivorHeroBuild& Build()
    {
        return build_;
    }

    const SurvivorHeroBuild& Build() const
    {
        return build_;
    }

    /// @brief 予備の動力で立ち直ったときの知らせ方を替える。入れた関数が偽を返したら、土台の知らせ（文字）を出す。
    void SetRevivedNotice(std::function<bool()> notice)
    {
        revivedNotice_ = std::move(notice);
    }

private:
    // 土台（HeroAbilityCore）へ渡す、無限の場での答え。
    bool HeroActive() const override
    {
        return IsReady();
    }

    bool HeroBossTargetActive() const override;
    float HeroClock() const override;
    float HeroBaseMoveScale() const override;

    int UpgradeTier(int target) const override
    {
        return build_.UpgradeTier(target);
    }

    bool HasPerkStat(survivor::PerkStat stat) const override
    {
        return build_.HasPerkStat(stat);
    }

    float PerkSum(survivor::PerkStat stat) const override
    {
        return build_.PerkSum(stat);
    }

    int HeroSkillTier(survivor::HeroSkill skill) const override
    {
        return build_.SkillTier(skill);
    }

    float HeroPowerScale() const override
    {
        return 1.0f + build_.GetFillerPower();
    }

    float SubWeaponPower() const override
    {
        return config_.heroes.subWeaponPower;
    }

    /// @brief 調整パネルで変えた値がその場で効くよう、写さずに設定をそのまま渡す。
    const survivor::SubWeaponConfig& SubNumbers() const override
    {
        return config_.subWeapons;
    }

    void ShowHeroRevived() override;

    /// @brief 主武器の値を作り直す（機体の熱の倍率・強化の威力と爆発を効かせる）。
    void SyncPrimaryWeapon();
    /// @brief 形態の数値を自機に入れる（砲塔・倍率・ため撃ち・弾の色）。
    void ApplyForm(const survivor::FormDefinition& form);
    /// @brief 形態の固有の能力・誘導・爆発・熱の設定を、自機と弾に渡し直す。
    void ApplyWeaponEffects();

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    const SurvivorRival& rival_;
    SurvivorHeroBuild build_;
    std::function<bool()> revivedNotice_;
    int index_ = -1;
    // 主武器（設定の weapons の番号、-1 はまだ無し）と、機体と強化を効かせた値・入れたか・借りる形態・名前。
    int weapon_ = -1;
    survivor::WeaponDefinition weaponDef_{};
    bool weaponEquipped_ = false;
    survivor::FormId form_ = survivor::FormId::Count;
    std::string weaponKey_ = "basic";
    float mainMaxedAt_ = -1.0f;
};
} // namespace gameplay
