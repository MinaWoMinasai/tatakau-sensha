#include "game/run/session/SurvivorHitRewards.h"
#include "game/run/session/SurvivorHealPickups.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorPickups.h"
#include "game/run/session/SurvivorRunHud.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTutorial.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>

namespace gameplay {

void SurvivorHitRewards::ConnectKills()
{
    // 敵が渡す経験値は使わず、種類ごとの量（PointsOf）の欠片を落とす。
    ExpEnemy::SetPlayerExpDropCallback([this](const ExpEnemy& enemy, uint32_t) {
        OnKill(enemy);
    });
}

void SurvivorHitRewards::ConnectHits()
{
    ExpEnemy::SetPlayerDamageCallback([this](const ExpEnemy& enemy, uint32_t amount) {
        run_.hud.DamageNumbers().Spawn(enemy.GetCollisionId(), enemy.GetWorldPosition(), amount, BigDamage(), ExpEnemy::IsHitCritical());
        // 倒れた敵は、管の辺がそのまま割れて飛ぶ。
        if (enemy.GetHp() <= 0) {
            run_.world.combatEffects->SpawnBrokenTube(enemy);
        }
        OnHit(amount);
        if (!run_.hero.Build().HasPerkStat(survivor::PerkStat::Lifesteal)) {
            return;
        }
        lifestealRemainder_ += static_cast<float>(amount) * run_.hero.Build().PerkSum(survivor::PerkStat::Lifesteal);
        if (const int heal = static_cast<int>(lifestealRemainder_); heal > 0) {
            lifestealRemainder_ -= static_cast<float>(heal);
            run_.world.resources.player_->GetVitality().Heal(heal);
        }
    });
    Enemy::SetDamageCallback([this](const myEngine::Vector3& position, uint32_t amount) {
        run_.hud.DamageNumbers().Spawn(0, position, amount, BigDamage());
        OnHit(amount);
    });
}

void SurvivorHitRewards::OnKill(const ExpEnemy& enemy)
{
    // 説明の敵は何も落とさない（欠片の段は、決めた場所に置く。必殺技の段で拾えない欠片を残さない）。
    if (run_.tutorial.IsActive()) {
        return;
    }
    const int value = (std::max)(0, PointsOf(enemy));
    run_.hero.OnHeroKill();
    run_.pickups.Drop(enemy.GetWorldPosition(), static_cast<uint32_t>(value), run_.random);
    run_.state.expDropped += value;
    run_.heals.Drop(enemy.GetWorldPosition(), run_.spawner.IsMidBoss(enemy.GetCollisionId()),
                    run_.hero.PerkScale(survivor::PerkStat::HealDrop));
}

void SurvivorHitRewards::OnHit(uint32_t amount)
{
    run_.hero.AddUltimateCharge(static_cast<float>(amount));
    run_.state.damageDealt += amount;
}

float SurvivorHitRewards::BigDamage() const
{
    return run_.world.resources.player_->GetStats().bulletDamage * run_.config.damageNumbers.bigRatio;
}

int SurvivorHitRewards::PointsOf(const ExpEnemy& enemy) const
{
    // 重い四角と大五角は、ふつうの形より大きく作られている（scale 1.7 ほど）。
    const auto& points = run_.config.waves;
    switch (enemy.GetType()) {
    case ExpEnemyType::Triangle:
        return points.triangle;
    case ExpEnemyType::Square:
        return enemy.IsLarge() ? points.heavySquare : points.square;
    case ExpEnemyType::Pentagon:
        return enemy.IsLarge() ? points.bigPentagon : points.pentagon;
    default:
        return points.tank;
    }
}

} // namespace gameplay
