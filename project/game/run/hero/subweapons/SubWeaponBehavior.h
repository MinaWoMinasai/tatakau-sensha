#pragma once
#include "game/run/SurvivorSubWeaponConfig.h"
#include "game/run/hero/HeroHost.h"
#include <array>
#include <memory>
#include <ostream>

// 副武器の共通の型（計画書 p15 の S1）。副武器は1種1ファイル（このフォルダーの Orbit.cpp など）で、
// 機体の技の土台（HeroAbilityCore）は一覧を回して呼ぶだけにする。
// 新しい副武器を足すとき：SurvivorSubWeapons.h の列挙と名前の表に1行ずつ、SurvivorSubWeaponConfig.h に数値の構造体と一覧の1行、
// 設定の subWeapons に説明文、このフォルダーに1ファイル、SubWeaponRegistry.cpp の一覧に1行。
namespace gameplay::subweapon {

/// @brief 副武器1種の動きと見た目。段（tier）は 0（持っていない）〜kMaxSubWeaponTier（覚醒）。
class SubWeaponBehavior {
public:
    virtual ~SubWeaponBehavior() = default;

    /// @brief 区画（ステージ）の始めの状態にする。
    virtual void Reset() {}
    /// @brief 動かす。持っていない（tier が 0）ときも呼ぶ（落ちている砲弾など、持たなくなっても続く物のため）。dt は区画の時間で正。
    virtual void Update(HeroHost& host, int tier, float dt) = 0;
    /// @brief 見た目を積む。tier が 0 のときも呼ぶ。
    virtual void Draw(const HeroHost& host, int tier, const HeroPartDraw& draw) const
    {
        (void)host;
        (void)tier;
        (void)draw;
    }
    /// @brief 自動確認の記録を `,"名前":値` の形で書き足す。
    virtual void AppendRecord(std::ostream& out) const = 0;
};

/// @brief 副武器を列挙の順に全部作る（SubWeaponRegistry.cpp）。
std::array<std::unique_ptr<SubWeaponBehavior>, survivor::kSubWeaponCount> CreateAll();

/// @brief 段ごとの表から、今の段の値を取る（tier は 1 以上）。
template <class Tier>
const Tier& TierOf(const std::array<Tier, survivor::kMaxSubWeaponTier>& table, int tier)
{
    return table[static_cast<size_t>(tier - 1)];
}

/// @brief 覚醒（最後の段）か。
inline bool IsAwakened(int tier)
{
    return tier >= survivor::kMaxSubWeaponTier;
}

std::unique_ptr<SubWeaponBehavior> MakeOrbit();
std::unique_ptr<SubWeaponBehavior> MakeTurret();
std::unique_ptr<SubWeaponBehavior> MakeMine();
std::unique_ptr<SubWeaponBehavior> MakeMortar();
std::unique_ptr<SubWeaponBehavior> MakeDrone();
std::unique_ptr<SubWeaponBehavior> MakeFlame();
std::unique_ptr<SubWeaponBehavior> MakePulse();

} // namespace gameplay::subweapon
