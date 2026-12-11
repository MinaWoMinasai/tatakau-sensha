#pragma once
#include "game/run/session/SurvivorItemPages.h"
#include "game/run/session/SurvivorUpgradeCards.h"
#include "game/run/session/SurvivorUpgradeScreen.h"

namespace gameplay {
struct SurvivorRunState;

/// @brief Tab の持ち物の画面：今の組み立てを見るだけ。開いている間は止まる。
class SurvivorInventory final : private SurvivorItemPage {
public:
    SurvivorInventory(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state, const SurvivorHero& hero,
                      SurvivorUpgradeScreen& screen, SurvivorItemPages& pages)
        : world_(world), config_(config), state_(state), hero_(hero), screen_(screen), pages_(pages), cards_(config, hero)
    {
    }

    void Open();
    void Close();
    void Update(float dt);

    bool IsOpen() const
    {
        return open_;
    }

    /// @brief 開いた回数（記録）。
    int GetOpens() const
    {
        return opens_;
    }

private:
    SurvivorItemScreen::View BuildView() const override;
    void HandleEvent(const SurvivorItemScreen::Event& event, const SurvivorItemScreen::Item* source) override;

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    const SurvivorHero& hero_;
    SurvivorUpgradeScreen& screen_;
    SurvivorItemPages& pages_;
    SurvivorUpgradeCards cards_;
    bool open_ = false;
    int opens_ = 0;
};
} // namespace gameplay
