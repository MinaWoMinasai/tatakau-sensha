#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"
#include <random>

class ExpEnemy;

namespace gameplay {
class SurvivorHealPickups;
class SurvivorHero;
class SurvivorPickups;
class SurvivorRunHud;
class SurvivorSpawner;
class SurvivorTutorial;
struct SurvivorRunState;

/// @brief 敵に当てた・倒したときに起きること：ダメージの数字・割れて飛ぶ管・Q のゲージ・吸い取る装甲の回復と、落とす欠片・スパナ。
/// @note 敵の通知は衝突処理の途中から呼ばれる。ここでは、数を足すか、後で動かす列に足すだけにすること。
class SurvivorHitRewards {
public:
    /// @brief 動かす部品。
    struct Targets {
        GameWorld& world;
        const survivor::SpawnConfig& config;
        SurvivorRunState& state;
        SurvivorHero& hero;
        const SurvivorSpawner& spawner;
        SurvivorPickups& pickups;
        SurvivorHealPickups& heals;
        SurvivorRunHud& hud;
        const SurvivorTutorial& tutorial;
        std::mt19937& random;
    };

    explicit SurvivorHitRewards(const Targets& targets) : run_(targets) {}

    /// @brief 敵を倒した通知を受けるようにする。
    void ConnectKills();
    /// @brief 敵と宿敵に当てた通知を受けるようにする。
    void ConnectHits();

private:
    void OnKill(const ExpEnemy& enemy);
    void OnHit(uint32_t amount);
    /// @brief 大きい数字にするダメージの境目。
    float BigDamage() const;
    /// @brief 倒した敵の種類で決まる、欠片の量。
    int PointsOf(const ExpEnemy& enemy) const;

    Targets run_;
    /// @brief 吸い取る装甲の、1 に届かない回復の端数。
    float lifestealRemainder_ = 0.0f;
};
} // namespace gameplay
