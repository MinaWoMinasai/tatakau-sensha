#include "game/run/session/SurvivorElites.h"
#include "Calculation.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

namespace gameplay {
namespace {
constexpr float kRingSeconds = 0.45f;
constexpr myEngine::Vector4 kErraticColor{0.45f, 0.85f, 1.0f, 1.0f};
} // namespace

void SurvivorElites::Reset(const Numbers& numbers)
{
    const auto& units = EliteUnits();
    for (size_t i = 0; i < units.size(); ++i) {
        next_[i] = units[i]->GetSchedule(numbers).first;
    }
    rings_.clear();
}

void SurvivorElites::MakeErratic(const Numbers& numbers, ExpEnemy& enemy)
{
    std::uniform_real_distribution<float> phase(0.0f, myEngine::kTwoPi);
    enemy.GetChase().SetWobble(numbers.erraticStrength, numbers.erraticFrequency, phase(random_));
    enemy.SetBaseColor(kErraticColor);
    ++stats_.erratic;
}

void SurvivorElites::UpdateRings(float dt)
{
    for (SurvivorEliteRing& ring : rings_) {
        ring.age += dt;
    }
    std::erase_if(rings_, [](const SurvivorEliteRing& ring) {
        return ring.age >= kRingSeconds;
    });
}

int SurvivorElites::CountAlive(ExpEnemy::SurvivorRole role) const
{
    const std::vector<ExpEnemy*> enemies = world_.resources.enemyManager_->GetEnemyPtrs();
    return static_cast<int>(std::count_if(enemies.begin(), enemies.end(), [role](const ExpEnemy* enemy) {
        return enemy && !enemy->IsDead() && enemy->GetSurvivorRole() == role;
    }));
}

void SurvivorElites::Spawn(const Numbers& numbers, size_t index)
{
    const SurvivorEliteUnit& unit = *EliteUnits()[index];
    const SurvivorEliteUnit::Body body = unit.GetBody(numbers);
    const auto position = findPosition_();
    if (!position || !spawn_(body.shape, *position)) {
        return;
    }
    ExpEnemy& enemy = *world_.resources.enemyManager_->GetEnemyPtrs().back();
    enemy.SetHp(static_cast<int>(std::lround(static_cast<float>(enemy.GetMaxHp()) * body.hpScale)));
    enemy.SetSurvivorRole(unit.GetRole());
    enemy.SetSizeScale(1.25f);
    enemy.SetBaseColor(body.color);
    enemy.GetChase().Set(body.chaseAcceleration, body.chaseSpeed);
    // 初めて出たときだけ、何が来たかを知らせる。
    if (!announced_[index]) {
        announced_[index] = true;
        world_.gameplayHud->ShowCallout(body.name, 1.2f);
    }
    ++stats_.spawned[index];
}

void SurvivorElites::SpawnDue(const Numbers& numbers, float elapsed)
{
    const auto& units = EliteUnits();
    for (size_t i = 0; i < units.size(); ++i) {
        if (elapsed < next_[i]) {
            continue;
        }
        const SurvivorEliteUnit::Schedule schedule = units[i]->GetSchedule(numbers);
        next_[i] = elapsed + schedule.interval;
        if (CountAlive(units[i]->GetRole()) < schedule.maxAlive) {
            Spawn(numbers, i);
        }
    }
}

void SurvivorElites::PlaceMines(const Numbers& numbers, const std::vector<myEngine::Vector3>& positions)
{
    if (positions.empty()) {
        return;
    }
    int mines = CountAlive(ExpEnemy::SurvivorRole::Mine);
    for (const myEngine::Vector3& position : positions) {
        if (mines >= numbers.mineMaxAlive ||
            !world_.resources.enemyManager_->SpawnLevelEnemy(position, "Pentagon", (std::max)(1, numbers.mineHp))) {
            continue;
        }
        ExpEnemy& mine = *world_.resources.enemyManager_->GetEnemyPtrs().back();
        mine.SetSurvivorRole(ExpEnemy::SurvivorRole::Mine);
        mine.SetSizeScale(0.55f);
        mine.SetBaseColor(EliteMineColor());
        mine.SetExpValue(0);
        ++mines;
        ++stats_.minesLaid;
    }
}

void SurvivorElites::Update(const Numbers& numbers, float dt, float elapsed)
{
    // 今いる敵だけを行動させる。ここで湧いた敵は、次の更新から。
    const std::vector<ExpEnemy*> enemies = world_.resources.enemyManager_->GetEnemyPtrs();
    SpawnDue(numbers, elapsed);
    SurvivorEliteScene scene{world_, numbers, random_, stats_, rings_, enemies, world_.resources.player_->GetWorldPosition(), {}};
    for (ExpEnemy* enemy : enemies) {
        if (!enemy || enemy->IsDead()) {
            continue;
        }
        if (const SurvivorEliteAction* action = FindEliteAction(enemy->GetSurvivorRole())) {
            action->Act(scene, *enemy, enemy->AdvanceRoleTimer(dt));
        }
    }
    PlaceMines(numbers, scene.newMines);
}

void SurvivorElites::Queue(const Numbers& numbers, float elapsed, myEngine::NeonGridRenderer& renderer,
                           const myEngine::Vector3& cameraForward) const
{
    // step 本おきに線を引く（2 なら破線）。
    auto circle = [&](const myEngine::Vector3& at, float radius, int segments, int step, float width, const myEngine::Vector4& color) {
        const myEngine::Vector3 center = at + myEngine::Vector3{0.0f, 0.0f, 0.3f};
        for (int i = 0; i < segments; i += step) {
            const float a = myEngine::kTwoPi * static_cast<float>(i) / static_cast<float>(segments);
            const float b = myEngine::kTwoPi * static_cast<float>(i + 1) / static_cast<float>(segments);
            renderer.QueueCameraFacingLine(center + myEngine::Vector3{std::cos(a) * radius, std::sin(a) * radius, 0.0f},
                                           center + myEngine::Vector3{std::cos(b) * radius, std::sin(b) * radius, 0.0f}, width, color,
                                           cameraForward);
        }
    };
    for (const SurvivorEliteRing& ring : rings_) {
        const float t = ring.age / kRingSeconds;
        circle(ring.position, ring.radius * (0.35f + 0.65f * t), 40, 1, 0.1f,
               {ring.color.x * 1.6f, ring.color.y * 1.6f, ring.color.z * 1.6f, (1.0f - t) * 0.85f});
    }
    // 地雷は、動かないのに光って脈打つように、外に細い輪を足す。
    const float pulse = 0.5f + 0.5f * std::sin(elapsed * 7.0f);
    const myEngine::Vector4 mine = EliteMineColor();
    for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (enemy && !enemy->IsDead() && enemy->GetSurvivorRole() == ExpEnemy::SurvivorRole::Mine) {
            circle(enemy->GetWorldPosition(), numbers.mineTriggerRadius, 24, 2, 0.06f,
                   {mine.x * 1.5f, mine.y * 1.5f, mine.z * 1.5f, 0.18f + 0.3f * pulse});
        }
    }
}

} // namespace gameplay
