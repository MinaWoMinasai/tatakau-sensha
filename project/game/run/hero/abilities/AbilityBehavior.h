#pragma once
#include "game/run/SurvivorAbilityInfo.h"
#include "game/run/hero/HeroHost.h"
#include <array>
#include <memory>
#include <ostream>
#include <vector>

// 技（主武器の部品と必殺技）の共通の型（計画書 p16 の3章）。技は1種1ファイル（このフォルダーの BurstGun.cpp など）で、
// 機体の技の土台（HeroAbilityCore）は、機体に付いている種類の物を呼ぶだけにする。
// 新しい技を足すとき：SurvivorHeroes.h の列挙と名前の表に1つずつ、このフォルダーに1ファイル、AbilityRegistry.cpp の一覧に1行。
namespace gameplay::ability {

/// @brief 技1種の動きと見た目。段（tier）は強化の段（0 が始め）。数値（ability）は、段を効かせた後の値（AbilityInfo::applyTiers）。
class AbilityBehavior {
public:
    virtual ~AbilityBehavior() = default;

    /// @brief 名前・強化の段・調整できる数値。
    virtual const survivor::AbilityInfo& Info() const = 0;
    /// @brief 区画（ステージ）の始めの状態にする。
    virtual void Reset() {}
    /// @brief 必殺技として使う。使えたら真。主武器の技は使えない。
    virtual bool Use(HeroHost& host, const survivor::AbilityDefinition& ability, int tier)
    {
        (void)host;
        (void)ability;
        (void)tier;
        return false;
    }
    /// @brief 動かす。機体に付いている間は毎回呼ぶ。dt は区画の時間（止まっている間は0）。
    virtual void Update(HeroHost& host, const survivor::AbilityDefinition& ability, int tier, float dt) = 0;
    /// @brief 見た目を積む。
    virtual void Draw(const HeroHost& host, const survivor::AbilityDefinition& ability, int tier, const HeroPartDraw& draw) const
    {
        (void)host;
        (void)ability;
        (void)tier;
        (void)draw;
    }
    /// @brief 敵の線の上に描く見た目（斬撃など）。
    virtual void DrawFront(const HeroHost& host, const survivor::AbilityDefinition& ability, int tier, const HeroFrontDraw& draw) const
    {
        (void)host;
        (void)ability;
        (void)tier;
        (void)draw;
    }
    /// @brief 出ているドローンの位置を out に足す（固有の働きが、数や場所を使う）。
    virtual void AppendCompanions(std::vector<myEngine::Vector3>& out) const
    {
        (void)out;
    }
    /// @brief 必殺技の残りの秒（効いていなければ0）。この間は必殺技のゲージを溜めない。
    virtual float SecondsLeft() const
    {
        return 0.0f;
    }
    /// @brief 自機が敵を倒した。
    virtual void OnKill(const HeroHost& host)
    {
        (void)host;
    }
    /// @brief 自動確認の記録を `,"名前":値` の形で書き足す。
    virtual void AppendRecord(std::ostream& out) const = 0;

    /// @brief 撃った（振った）数。音と記録に使う。
    int GetShots() const
    {
        return shots_;
    }

protected:
    /// @brief 撃った（振った）数を1つ足す。
    void CountShot()
    {
        ++shots_;
    }

private:
    int shots_ = 0;
};

using AbilityList = std::array<std::unique_ptr<AbilityBehavior>, static_cast<size_t>(survivor::AbilityKind::Count)>;
/// @brief 技を列挙の順に全部作る（AbilityRegistry.cpp）。None は何もしない物。
AbilityList CreateAll();

std::unique_ptr<AbilityBehavior> MakeNone();
std::unique_ptr<AbilityBehavior> MakeBarrage();
std::unique_ptr<AbilityBehavior> MakeBurstGun();
std::unique_ptr<AbilityBehavior> MakeCrescentSlash();
std::unique_ptr<AbilityBehavior> MakeSpinSlash();
std::unique_ptr<AbilityBehavior> MakeDroneSquad();
std::unique_ptr<AbilityBehavior> MakeDroneSweep();

} // namespace gameplay::ability
