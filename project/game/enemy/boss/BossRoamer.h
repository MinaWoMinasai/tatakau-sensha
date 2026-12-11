#pragma once
#include "MathTypes.h"
#include <optional>

class BulletManager;
class EnemyManager;
class Player;

namespace boss {
struct GrowthConfig;
class Navigator;

/// @brief 宿敵でないボスの動き。自機（遠ければ獲物）へ寄り、弾を避け、少し迷いながら進む。
class Roamer {
public:
    /// @brief 動きを決めるのに見る物。prey は無くてもよい。
    struct Context {
        const Navigator& navigator;
        const Player& player;
        const BulletManager& bullets;
        EnemyManager* prey;
        const GrowthConfig& growth;
        myEngine::Vector3 position;
    };

    /// @brief 向きと速度（60FPS基準の1フレームあたり）を進める。
    void Update(const Context& context, myEngine::Vector3& velocity, float& rotation, float deltaTime);

    /// @brief 今向かっている位置。
    const myEngine::Vector3& GetTarget() const
    {
        return target_;
    }
    /// @brief 自機ではなく獲物を追っているか。
    bool IsHunting() const
    {
        return hunting_;
    }
    void StopHunting()
    {
        hunting_ = false;
    }

private:
    myEngine::Vector3 ChooseTarget(const Context& context);
    myEngine::Vector3 Steer(const myEngine::Vector3& desired, bool usingPath, float deltaTime);

    bool hunting_ = false;
    myEngine::Vector3 target_{};
    float wanderTimer_ = 1.0f;
    myEngine::Vector3 wander_{};
    // 人が動かしているような、向きの揺れと迷い。
    myEngine::Vector3 steering_{1.0f, 0.0f, 0.0f};
    myEngine::Vector3 noise_{};
    float noiseTimer_ = 0.0f;
    float hesitationTimer_ = 0.0f;
    float hesitationCooldown_ = 1.0f;
};
} // namespace boss
