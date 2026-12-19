#pragma once
#include "TextLabel.h"
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"
#include <array>
#include <memory>

namespace myEngine {
class NeonGridRenderer;
}

namespace gameplay {
class SurvivorSpawner;
struct SurvivorRunState;

/// @brief 湧く前の知らせを描く：群れの「！」と、群れ・輪の赤い破線の円、切れ目のある輪の点の輪。いつ・どこに湧くかは SurvivorSpawner が決める。
class SurvivorSpawnWarnings {
public:
    SurvivorSpawnWarnings(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state, const SurvivorSpawner& spawner)
        : world_(world), config_(config), state_(state), spawner_(spawner)
    {
    }

    /// @brief 「！」の文字を作る。
    void CreateUi();
    /// @brief 床の線を積む。
    void Queue(myEngine::NeonGridRenderer& renderer) const;
    /// @brief 「！」を、湧く群れの方向の画面の端（画面の中なら、その場所）に描く。
    void Draw();

private:
    void QueueGapRing(myEngine::NeonGridRenderer& renderer) const;
    void QueueWaves(myEngine::NeonGridRenderer& renderer) const;

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    const SurvivorSpawner& spawner_;
    /// @brief 同時に出す「！」。群れの数だけ使う。
    std::array<std::unique_ptr<myEngine::TextLabel>, 4> marks_;
};
} // namespace gameplay
