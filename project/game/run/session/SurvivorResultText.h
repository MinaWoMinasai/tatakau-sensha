#pragma once
#include "Sprite.h"
#include "TextLabel.h"
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/session/GameWorld.h"
#include <memory>

namespace gameplay {
class SurvivorHero;
class SurvivorHeroRoster;
class SurvivorWaveShop;

/// @brief 文字だけの結果画面：機体・死因・組み立て・スコアの内訳・解放ポイント。機体を選んで出撃する版と、自動確認で使う（ふだんは SurvivorResultScreen）。
class SurvivorResultText {
public:
    SurvivorResultText(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state, const SurvivorHero& hero,
                       const SurvivorHeroRoster& roster, const SurvivorWaveShop& shop)
        : world_(world), config_(config), state_(state), hero_(hero), roster_(roster), shop_(shop)
    {
    }

    void CreateUi();
    /// @param selection 0 なら「もう1回」、1 なら「タイトルへ」を選んでいる。
    void Refresh(int selection, const SurvivorScore& score);
    void Draw();

private:
    std::string PerkNames() const;

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    const SurvivorHero& hero_;
    const SurvivorHeroRoster& roster_;
    const SurvivorWaveShop& shop_;
    std::unique_ptr<myEngine::Sprite> panel_;
    std::unique_ptr<myEngine::TextLabel> text_;
    std::unique_ptr<myEngine::TextLabel> menu_;
};
} // namespace gameplay
