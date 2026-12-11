#include "game/run/session/SurvivorEliteKinds.h"
#include "Calculation.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

namespace gameplay {
namespace {
using Role = ExpEnemy::SurvivorRole;
using Numbers = survivor::SpawnConfig::EliteConfig;

constexpr myEngine::Vector4 kMineColor{1.0f, 0.3f, 0.12f, 1.0f};

float Distance2D(const myEngine::Vector3& a, const myEngine::Vector3& b)
{
    return myEngine::Length(myEngine::Vector3{a.x - b.x, a.y - b.y, 0.0f});
}

/// @brief 緑の四角。まわりの傷ついた味方を、一定の間隔で回復する。
class HealerElite final : public SurvivorEliteUnit {
public:
    Role GetRole() const override
    {
        return Role::Healer;
    }

    Schedule GetSchedule(const Numbers& numbers) const override
    {
        return {numbers.healerFirst, numbers.healerInterval, numbers.healerMaxAlive};
    }

    Body GetBody(const Numbers& numbers) const override
    {
        return {"Square", "味方を回復する敵", kColor, numbers.healerHpScale, numbers.healerSpeed * 0.5f, numbers.healerSpeed};
    }

    void Act(SurvivorEliteScene& scene, ExpEnemy& enemy, float timer) const override
    {
        if (timer < scene.numbers.healInterval) {
            return;
        }
        enemy.SetRoleTimer(0.0f);
        const myEngine::Vector3 position = enemy.GetWorldPosition();
        bool healed = false;
        for (ExpEnemy* other : scene.enemies) {
            if (!other || other == &enemy || other->IsDead() || other->GetSurvivorRole() == Role::Mine ||
                other->GetHp() >= other->GetMaxHp() || Distance2D(other->GetWorldPosition(), position) > scene.numbers.healRadius) {
                continue;
            }
            const int amount =
                (std::max)(1, static_cast<int>(std::lround(static_cast<float>(other->GetMaxHp()) * scene.numbers.healRatio)));
            scene.stats.healedHp += other->HealHp(amount);
            healed = true;
        }
        // 回復した波の輪を見せる（いないときも、回復する敵だと分かるように出す）。
        scene.rings.push_back({position, 0.0f, scene.numbers.healRadius, kColor});
        if (healed) {
            ++scene.stats.heals;
        }
    }

private:
    static constexpr myEngine::Vector4 kColor{0.35f, 1.0f, 0.55f, 1.0f};
};

/// @brief 紫の五角（線をディゾルブで消せる形）。消えていき、自機のまわりの別の所へ現れる。
class WarperElite final : public SurvivorEliteUnit {
public:
    Role GetRole() const override
    {
        return Role::Warper;
    }

    Schedule GetSchedule(const Numbers& numbers) const override
    {
        return {numbers.warperFirst, numbers.warperInterval, numbers.warperMaxAlive};
    }

    Body GetBody(const Numbers& numbers) const override
    {
        return {"Pentagon", "ワープする敵", {0.85f, 0.4f, 1.0f, 1.0f}, numbers.warperHpScale, 5.0f, 4.5f};
    }

    void Act(SurvivorEliteScene& scene, ExpEnemy& enemy, float timer) const override
    {
        // 周期の終わりに消えていき、周期の頭で移って現れる。
        const float left = scene.numbers.warpInterval - timer;
        if (left <= 0.0f) {
            Warp(scene, enemy);
            enemy.SetRoleTimer(0.0f);
            enemy.SetWarpDissolve(kGone);
        } else if (left < kFadeSeconds) {
            enemy.SetWarpDissolve((1.0f - left / kFadeSeconds) * kGone);
        } else {
            enemy.SetWarpDissolve((std::max)(0.0f, (1.0f - timer / kFadeSeconds) * kGone));
        }
    }

private:
    static constexpr float kFadeSeconds = 0.5f;
    /// @brief 線が全部消えるディゾルブの値。
    static constexpr float kGone = 1.12f;

    /// @brief 自機から決まった距離の、壁でない所へ移す。見つからなければ動かさない。
    static void Warp(SurvivorEliteScene& scene, ExpEnemy& enemy)
    {
        const float z = enemy.GetWorldPosition().z;
        std::uniform_real_distribution<float> angle(0.0f, myEngine::kTwoPi);
        for (int attempt = 0; attempt < 8; ++attempt) {
            const float a = angle(scene.random);
            const myEngine::Vector3 target{scene.player.x + std::cos(a) * scene.numbers.warpDistance,
                                           scene.player.y + std::sin(a) * scene.numbers.warpDistance, z};
            if (target.x > survivorrun::kSpawnMinX && target.x < survivorrun::kSpawnMaxX && target.y > survivorrun::kSpawnMinY &&
                target.y < survivorrun::kSpawnMaxY && !scene.world.resources.stage_->IsCollisionWithAnyBlock(target, enemy.GetRadius())) {
                enemy.SetWorldPosition(target);
                ++scene.stats.warps;
                return;
            }
        }
    }
};

/// @brief 橙の三角。一定の間隔で、足元に地雷を置く。
class MineLayerElite final : public SurvivorEliteUnit {
public:
    Role GetRole() const override
    {
        return Role::MineLayer;
    }

    Schedule GetSchedule(const Numbers& numbers) const override
    {
        return {numbers.mineLayerFirst, numbers.mineLayerInterval, numbers.mineLayerMaxAlive};
    }

    Body GetBody(const Numbers& numbers) const override
    {
        return {"Triangle", "地雷をまく敵", {1.0f, 0.55f, 0.15f, 1.0f}, numbers.mineLayerHpScale, 5.0f, 3.5f};
    }

    void Act(SurvivorEliteScene& scene, ExpEnemy& enemy, float timer) const override
    {
        if (timer >= scene.numbers.layInterval) {
            enemy.SetRoleTimer(0.0f);
            scene.newMines.push_back(enemy.GetWorldPosition());
        }
    }
};

/// @brief 置かれた地雷（小さな赤い五角）。置かれてすぐは反応せず、自機が近づくか、時間切れで爆発する。
class PlacedMine final : public SurvivorEliteAction {
public:
    Role GetRole() const override
    {
        return Role::Mine;
    }

    void Act(SurvivorEliteScene& scene, ExpEnemy& mine, float timer) const override
    {
        const bool armed = timer >= scene.numbers.mineArmSeconds;
        if ((armed && Distance2D(mine.GetWorldPosition(), scene.player) <= scene.numbers.mineTriggerRadius) ||
            timer >= scene.numbers.mineLifeSeconds) {
            Explode(scene, mine);
        }
    }

private:
    static void Explode(SurvivorEliteScene& scene, ExpEnemy& mine)
    {
        const myEngine::Vector3 position = mine.GetWorldPosition();
        auto& player = *scene.world.resources.player_;
        if (Distance2D(position, player.GetWorldPosition()) <= scene.numbers.mineBlastRadius) {
            player.TakeDamage({.amount = static_cast<uint32_t>((std::max)(0, scene.numbers.mineDamage))});
            ++scene.stats.mineHits;
        }
        scene.rings.push_back({position, 0.0f, scene.numbers.mineBlastRadius, kMineColor});
        scene.world.combatEffects->TriggerDeathPostPulse(position, 0.8f);
        mine.DespawnWithoutReward();
        ++scene.stats.mineExplosions;
    }
};

std::vector<std::unique_ptr<SurvivorEliteUnit>> MakeEliteUnits()
{
    std::vector<std::unique_ptr<SurvivorEliteUnit>> units;
    units.push_back(std::make_unique<HealerElite>());
    units.push_back(std::make_unique<WarperElite>());
    units.push_back(std::make_unique<MineLayerElite>());
    return units;
}
} // namespace

const std::vector<std::unique_ptr<SurvivorEliteUnit>>& EliteUnits()
{
    static const auto units = MakeEliteUnits();
    return units;
}

const SurvivorEliteAction* FindEliteAction(ExpEnemy::SurvivorRole role)
{
    static const PlacedMine mine;
    if (role == mine.GetRole()) {
        return &mine;
    }
    for (const auto& unit : EliteUnits()) {
        if (unit->GetRole() == role) {
            return unit.get();
        }
    }
    return nullptr;
}

myEngine::Vector4 EliteMineColor()
{
    return kMineColor;
}

} // namespace gameplay
