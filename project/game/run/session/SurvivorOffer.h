#pragma once

namespace gameplay {
/// @brief 強化の札1枚・ショップに並ぶ物1つ。index の意味は種類ごとに決まる。
struct SurvivorOffer {
    enum class Kind {
        Upgrade,   // 技の強化。index は対象（0 主武器、1 Q）
        Perk,      // パーク。index は設定の shop.perks の順
        SubWeapon, // 副武器。index は survivor::SubWeapon（レベルアップだけで並ぶ）
        Skill,     // 機体専用スキル。index は survivor::HeroSkill
        Filler     // 選ぶ物が無くなったときの埋め草。index は Filler
    };
    enum class Filler {
        Heal,
        MaxHp,
        Power
    };

    Kind kind = Kind::Upgrade;
    int index = 0;

    static constexpr SurvivorOffer MakeFiller(Filler filler)
    {
        return {Kind::Filler, static_cast<int>(filler)};
    }

    bool Is(Filler filler) const
    {
        return kind == Kind::Filler && index == static_cast<int>(filler);
    }

    /// @brief 主武器の強化か。
    bool IsMainWeapon() const
    {
        return kind == Kind::Upgrade && index == 0;
    }

    bool operator==(const SurvivorOffer&) const = default;
};
} // namespace gameplay
