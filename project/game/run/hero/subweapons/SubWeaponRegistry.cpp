#include "game/run/hero/subweapons/SubWeaponBehavior.h"

// 副武器の一覧。SurvivorSubWeapons.h の列挙と同じ番号に置く（段の表 subWeaponTiers_ と同じ番号で引く）。
// 動かす順と描く順もこの番号の順。

namespace gameplay::subweapon {

std::array<std::unique_ptr<SubWeaponBehavior>, survivor::kSubWeaponCount> CreateAll()
{
    using survivor::SubWeapon;
    std::array<std::unique_ptr<SubWeaponBehavior>, survivor::kSubWeaponCount> all;
    all[static_cast<size_t>(SubWeapon::Orbit)] = MakeOrbit();
    all[static_cast<size_t>(SubWeapon::Turret)] = MakeTurret();
    all[static_cast<size_t>(SubWeapon::Mine)] = MakeMine();
    all[static_cast<size_t>(SubWeapon::Mortar)] = MakeMortar();
    all[static_cast<size_t>(SubWeapon::Drone)] = MakeDrone();
    all[static_cast<size_t>(SubWeapon::Flame)] = MakeFlame();
    all[static_cast<size_t>(SubWeapon::Pulse)] = MakePulse();
    return all;
}

} // namespace gameplay::subweapon
