#pragma once
#include "game/run/autotest/SurvivorEvadingBot.h"

namespace gameplay {
class SurvivorSpawner;
struct SurvivorRunState;

/// @brief タイトルの後ろで、戦車が自動で戦う見本。敵がほどよく出る時刻を行き来させ、自機は倒れない。
class SurvivorTitleDemo {
public:
    SurvivorTitleDemo(GameWorld& world, survivor::SpawnConfig& config, SurvivorRunState& state, SurvivorSpawner& spawner,
                      SurvivorHero& hero, const SurvivorRival& rival, const SurvivorPickups& pickups, const SurvivorHealPickups& heals,
                      SurvivorTestOptions& options)
        : world_(world), config_(config), state_(state), spawner_(spawner), hero_(hero), options_(options),
          bot_(world, config, rival, hero, pickups, heals, options)
    {
    }

    /// @brief 設定を読んだ直後に、湧き方と必殺技のたまり方を見本の値に替える。
    void ApplyConfig();
    void Update(float dt);

private:
    GameWorld& world_;
    survivor::SpawnConfig& config_;
    SurvivorRunState& state_;
    SurvivorSpawner& spawner_;
    SurvivorHero& hero_;
    SurvivorTestOptions& options_;
    SurvivorEvadingBot bot_;
};
} // namespace gameplay
