#pragma once
#include <array>
#include <string>

// 副武器（計画書 p7 の E4、p8 の F3）：レベルアップの3択で手に入り、勝手に動く武器。主砲は自分で向けて撃つまま、副武器を集めて組み合わせる。
// 段は Lv1〜5 で、Lv5 で覚醒（挙動が変わる）。動かす処理は HeroSubWeapons.cpp（技の土台 HeroAbilityCore の一部）。

namespace survivor {

enum class SubWeapon {
    Orbit,  ///< まわる衛星：自機のまわりを球が回り、触れた敵を削る。
    Turret, ///< 見張りの砲：近い敵へ、決まった間隔で小さな弾を撃つ。
    Mine,   ///< 置き地雷：足元に地雷を置いていき、敵が近づくと爆発する。
    Mortar, ///< 迫撃砲：ときどき、敵の多い所に砲弾が落ちて爆発する（落ちる所に印が出る）。
    Drone,  ///< 随伴機：自機について来て、近い敵を撃つ。
    Flame,  ///< 火炎放射：向いている方へ短い扇の炎を出し、当たった敵を燃やす。
    Pulse,  ///< 衝撃の輪：一定時間ごとに、自機のまわりを押し返して削る。
    Count,
};

inline constexpr size_t kSubWeaponCount = static_cast<size_t>(SubWeapon::Count);
inline constexpr int kMaxSubWeaponTier = 5;

struct SubWeaponInfo {
    const char* key;
    const char* name;
    /// @brief 札の左の表示で使う短い名前。
    const char* shortName;
    const char* icon;
};

inline const SubWeaponInfo& GetSubWeaponInfo(SubWeapon weapon)
{
    static const std::array<SubWeaponInfo, kSubWeaponCount> kInfos{{
        {"orbit", "まわる衛星", "衛星", "chip_collector"},
        {"turret", "見張りの砲", "砲", "chip_loader"},
        {"mine", "置き地雷", "地雷", "chip_killBurst"},
        {"mortar", "迫撃砲", "迫撃", "chip_heavyWarhead"},
        {"drone", "随伴機", "随伴", "chip_thruster"},
        {"flame", "火炎放射", "火炎", "chip_residualHeat"},
        {"pulse", "衝撃の輪", "衝撃", "chip_ram"},
    }};
    return kInfos[static_cast<size_t>(weapon)];
}

} // namespace survivor
