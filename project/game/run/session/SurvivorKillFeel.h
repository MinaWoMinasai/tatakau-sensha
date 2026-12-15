#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"
#include <cstdint>

namespace gameplay {

/// @brief 敵を倒したときの手ごたえ：小さいカメラのゆれとコントローラーの振動を出す。
/// 戦闘の処理には手を入れず、毎フレームの「倒した数」の増え方から出す。続けて倒しても出し過ぎないよう、間をあける。
class SurvivorKillFeel {
public:
    SurvivorKillFeel(GameWorld& world, const survivor::SpawnConfig& config) : world_(world), config_(config) {}

    /// @brief 前の更新から倒した数が増えていれば、ゆれと振動を出す。
    /// @param dt 実時間の経過秒（スロー中も間隔は実時間で数える）。
    void Update(float dt);

private:
    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    uint64_t before_ = 0;
    bool ready_ = false;
    float cooldown_ = 0.0f;
};
} // namespace gameplay
