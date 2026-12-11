#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/SurvivorItemPages.h"
#include <functional>

namespace gameplay {
class SurvivorHero;
class SurvivorHeroRoster;

/// @brief 出撃前の拠点の画面：札から機体を選ぶ・解放ポイントで解放する・出撃する。開いている間は止まる。
/// @note 1台だけの版（設定の heroes.single）では画面を出さず、そのまま出撃する。
class SurvivorHeroSelect final : private SurvivorItemPage {
public:
    /// @brief 使える機体（設定の heroes の番号）を選んだ。進行の側が、その機体で出撃の準備をし直す。
    using ChosenFunction = std::function<void(size_t index)>;

    SurvivorHeroSelect(const survivor::SpawnConfig& config, const SurvivorHero& hero, SurvivorHeroRoster& roster, SurvivorItemPages& pages,
                       ChosenFunction onChosen)
        : config_(config), hero_(hero), roster_(roster), pages_(pages), onChosen_(std::move(onChosen))
    {
    }

    void Open();

    bool IsOpen() const
    {
        return pages_.IsOpen(*this);
    }

private:
    SurvivorItemScreen::View BuildView() const override;
    void HandleEvent(const SurvivorItemScreen::Event& event, const SurvivorItemScreen::Item* source) override;
    bool HandleKeys(myEngine::Input& input) override;
    /// @brief 出撃する：閉じて、出撃の回数を足して保存する。
    void StartSortie();
    /// @brief index の機体に替える（今の機体か、負なら何もしない）。
    void Choose(int index);
    void FillCard(SurvivorItemScreen::WeaponCard& card, size_t index) const;

    const survivor::SpawnConfig& config_;
    const SurvivorHero& hero_;
    SurvivorHeroRoster& roster_;
    SurvivorItemPages& pages_;
    ChosenFunction onChosen_;
};
} // namespace gameplay
