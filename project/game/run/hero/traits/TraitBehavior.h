#pragma once
#include "game/run/SurvivorTraitInfo.h"
#include "game/run/hero/HeroHost.h"
#include <array>
#include <memory>
#include <ostream>

// 機体の固有の働き（戦いの様子で変わる固有パッシブ。計画書 p16 の3章）の共通の型。1種1ファイル。
// 決まった値を足すだけの固有パッシブは、パーク（HeroDefinition::innatePerk）で付ける。
// 新しい働きを足すとき：SurvivorHeroes.h の TraitKind と名前の表に1つずつ、このフォルダーに1ファイル、TraitRegistry.cpp の一覧に1行。
namespace gameplay::trait {

class TraitBehavior {
public:
    virtual ~TraitBehavior() = default;

    virtual const survivor::TraitInfo& Info() const = 0;
    /// @brief 区画（ステージ）の始めの状態にする。
    virtual void Reset() {}
    /// @brief 動かす。機体に付いている間は毎回呼ぶ。dt は区画の時間（止まっている間は0）。
    virtual void Update(HeroHost& host, const survivor::TraitDefinition& trait, float dt)
    {
        (void)host;
        (void)trait;
        (void)dt;
    }
    /// @brief 自機が敵を倒した。
    virtual void OnKill(const survivor::TraitDefinition& trait)
    {
        (void)trait;
    }
    /// @brief 移動の速さの倍率。
    virtual float MoveScale(const survivor::TraitDefinition& trait) const
    {
        (void)trait;
        return 1.0f;
    }
    /// @brief 受けるダメージの倍率。
    virtual float DamageTakenScale(const survivor::TraitDefinition& trait) const
    {
        (void)trait;
        return 1.0f;
    }
    /// @brief ドローンのまわりで経験値の欠片を引き寄せる範囲（0 なら引き寄せない）。
    virtual float GatherRadius(const survivor::TraitDefinition& trait) const
    {
        (void)trait;
        return 0.0f;
    }
    /// @brief 見た目を積む。
    virtual void Draw(const HeroHost& host, const survivor::TraitDefinition& trait, const HeroPartDraw& draw) const
    {
        (void)host;
        (void)trait;
        (void)draw;
    }
    /// @brief 自動確認の記録を `,"名前":値` の形で書き足す。
    virtual void AppendRecord(std::ostream& out) const = 0;
};

using TraitList = std::array<std::unique_ptr<TraitBehavior>, static_cast<size_t>(survivor::TraitKind::Count)>;
/// @brief 固有の働きを列挙の順に全部作る（TraitRegistry.cpp）。None は何もしない物。
TraitList CreateAll();

std::unique_ptr<TraitBehavior> MakeKillRush();
std::unique_ptr<TraitBehavior> MakeCornered();
std::unique_ptr<TraitBehavior> MakeDroneGuard();
std::unique_ptr<TraitBehavior> MakeDroneGather();

} // namespace gameplay::trait
