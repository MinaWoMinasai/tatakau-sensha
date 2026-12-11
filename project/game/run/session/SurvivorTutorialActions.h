#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/SurvivorTutorial.h"
#include <random>

namespace gameplay {
class SurvivorAudio;
class SurvivorHealPickups;
class SurvivorHero;
class SurvivorLevelUp;
class SurvivorRunRecorder;
class SurvivorSpawner;
struct SurvivorRunState;

/// @brief はじめての説明（SurvivorTutorial）から頼まれたことを、今の出撃に行う。
class SurvivorTutorialActions final : public SurvivorTutorialHost {
public:
    /// @brief 動かす部品。
    struct Targets {
        GameWorld& world;
        const survivor::SpawnConfig& config;
        SurvivorRunState& state;
        SurvivorHero& hero;
        SurvivorSpawner& spawner;
        SurvivorPickups& pickups;
        SurvivorHealPickups& heals;
        SurvivorLevelUp& levelUp;
        SurvivorAudio& audio;
        SurvivorRunRecorder& recorder;
        std::mt19937& random;
    };

    explicit SurvivorTutorialActions(const Targets& targets) : run_(targets) {}

    void SpawnTutorialEnemy(size_t shape, const myEngine::Vector3& at, float chaseScale, int hp) override;
    int CountTutorialEnemies() const override;
    void PlayTutorialSound(const char* name) override;

    SurvivorPickups& TutorialPickups() override
    {
        return run_.pickups;
    }

    void DropTutorialShards(const std::vector<myEngine::Vector3>& places) override;
    void SetTutorialExp(int collected) override;
    void StartTutorialLevelUp() override;
    bool IsTutorialLevelUpDone() const override;
    void SetTutorialUltimate(bool full) override;
    bool IsTutorialUltimateActive() const override;
    void StartMainRun() override;

private:
    Targets run_;
};
} // namespace gameplay
