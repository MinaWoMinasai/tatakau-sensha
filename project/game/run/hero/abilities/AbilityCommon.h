#pragma once
// 技の1種1ファイル（BurstGun.cpp など）が共通で使う物（敵・弾・自機・描き方）。
#include "game/enemy/actor/Enemy.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/run/hero/abilities/AbilityBehavior.h"
#include "game/session/GameWorld.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace gameplay::ability {
/// @brief 生きている敵（とボス）に f(相手, ボスか, 位置, 半径) を呼ぶ。
template <class F>
void ForEachTarget(const HeroHost& host, F f)
{
    GameWorld& world = host.HostWorld();
    for (ExpEnemy* enemy : world.resources.enemyManager_->GetEnemyPtrs()) {
        if (enemy && !enemy->IsDead() && !enemy->IsRunResource()) {
            f(static_cast<Collider*>(enemy), false, enemy->GetWorldPosition(), enemy->GetRadius());
        }
    }
    if (host.BossTarget()) {
        Enemy* rival = world.resources.enemy_.get();
        f(static_cast<Collider*>(rival), true, rival->GetWorldPosition(), rival->GetRadius());
    }
}
} // namespace gameplay::ability
