#pragma once
#include "game/exp/ExpEnemyStats.h"
#include "MathTypes.h"

class AttackController;
class Enemy;
class Player;
class Stage;

namespace expenemy {
/// @brief 動かずに撃つ敵の砲。標的を選び、向きを合わせ、予告してから撃つ。
class Turret {
public:
    /// @brief 標的の候補と、撃つのに使う物。player・boss は無くてもよい。
    struct Context {
        const Stage& stage;
        const Player* player;
        const Enemy* boss; ///< 敵対しないときは nullptr。
        AttackController& attack;
        const AuthoredStats& authored;
        const Balance& balance;
    };

    /// @brief origin から標的を狙って撃つ。標的がいれば aimDirection を向ける。
    /// @return 標的がいれば true。
    bool Update(const Context& context, const myEngine::Vector3& origin, myEngine::Vector3& aimDirection, float deltaTime);

    /// @brief 撃つ前の予告の進み（0〜1）。
    float GetWarningRatio() const;
    /// @brief 撃った直後の光の残り（0〜1）。
    float GetMuzzleFlashRatio() const;

private:
    float cooldown_ = 0.0f;
    float warningRatio_ = 0.0f;
    float muzzleFlashTimer_ = 0.0f;
    bool hadVisibleTarget_ = false;
};
} // namespace expenemy
