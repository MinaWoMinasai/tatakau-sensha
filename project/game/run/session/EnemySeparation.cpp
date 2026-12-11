#include "game/run/session/EnemySeparation.h"
#include "Calculation.h"
#include "game/exp/EnemyManager.h"
#include "game/exp/ExpEnemy.h"
#include "game/player/actor/Stage.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace gameplay {

namespace {
// 升の大きさの下限と上限（ワールド単位）。一番大きい敵の直径以上にして組を取りこぼさないが、中ボスで広がりすぎないようにする。
constexpr float kMinCell = 3.2f;
constexpr float kMaxCell = 12.0f;

int64_t CellKey(int x, int y)
{
    return (static_cast<int64_t>(x) << 32) ^ static_cast<int64_t>(static_cast<uint32_t>(y));
}

int CellIndex(float position, float cellSize)
{
    return static_cast<int>(std::floor(position / cellSize));
}
} // namespace

void EnemySeparation::Apply(const EnemyManager& enemies, const Stage& stage, const survivor::SpawnConfig::SeparationConfig& config)
{
    if (!enabled_) {
        return;
    }
    const auto start = std::chrono::steady_clock::now();
    // 半径は当たりの半径 × radiusScale（計画書 p8 の G3：見た目の大きさに合わせて、塊を隙間のある面にする）。
    const float radiusScale = (std::max)(0.1f, config.radiusScale);
    Collect(enemies, radiusScale);
    AccumulatePushes((std::clamp)(config.strength, 0.0f, 1.0f), radiusScale);
    CollectWalls(stage);
    Move((std::max)(0.0f, config.maxPush));
    stats_.seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    ++stats_.calls;
}

void EnemySeparation::Collect(const EnemyManager& enemies, float radiusScale)
{
    items_.clear();
    float maxRadius = 0.0f;
    for (ExpEnemy* enemy : enemies.GetEnemyPtrs()) {
        if (!enemy || enemy->IsDead() || enemy->IsRunResource()) {
            continue;
        }
        Item item;
        item.enemy = enemy;
        item.position = enemy->GetWorldPosition();
        item.radius = enemy->GetRadius() * radiusScale;
        item.mass = item.radius * item.radius;
        maxRadius = (std::max)(maxRadius, item.radius);
        items_.push_back(item);
    }
    cellSize_ = (std::clamp)(maxRadius * 2.0f, kMinCell, kMaxCell);
    for (Item& item : items_) {
        item.cell = CellKey(CellIndex(item.position.x, cellSize_), CellIndex(item.position.y, cellSize_));
    }
    order_.resize(items_.size());
    for (uint32_t i = 0; i < order_.size(); ++i) {
        order_[i] = i;
    }
    std::sort(order_.begin(), order_.end(), [&](uint32_t a, uint32_t b) { return items_[a].cell < items_[b].cell; });
}

void EnemySeparation::AccumulatePushes(float strength, float radiusScale)
{
    auto firstInCell = [&](int64_t cell) {
        return std::lower_bound(order_.begin(), order_.end(), cell, [&](uint32_t index, int64_t key) { return items_[index].cell < key; });
    };
    int deepPairs = 0;
    for (uint32_t i = 0; i < items_.size(); ++i) {
        const int cx = CellIndex(items_[i].position.x, cellSize_);
        const int cy = CellIndex(items_[i].position.y, cellSize_);
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int64_t cell = CellKey(cx + dx, cy + dy);
                for (auto it = firstInCell(cell); it != order_.end() && items_[*it].cell == cell; ++it) {
                    // 組は1回だけ扱う（番号の小さい側から）。
                    if (*it > i && PushApart(i, *it, strength, radiusScale)) {
                        ++deepPairs;
                    }
                }
            }
        }
    }
    stats_.deepPairs += static_cast<uint64_t>(deepPairs);
    stats_.deepPairsMax = (std::max)(stats_.deepPairsMax, deepPairs);
}

bool EnemySeparation::PushApart(uint32_t indexA, uint32_t indexB, float strength, float radiusScale)
{
    Item& a = items_[indexA];
    Item& b = items_[indexB];
    const float ox = b.position.x - a.position.x, oy = b.position.y - a.position.y;
    const float limit = a.radius + b.radius;
    const float distanceSq = ox * ox + oy * oy;
    if (distanceSq >= limit * limit) {
        return false;
    }
    const float distance = std::sqrt(distanceSq);
    const bool deep = distance < limit / radiusScale;
    float gap = distance;
    myEngine::Vector3 normal{};
    if (distance > 0.0001f) {
        normal = {ox / distance, oy / distance, 0.0f};
    } else {
        // 完全に重なっているときは、番号から決まる向きに離す。
        const float angle = static_cast<float>((indexA * 7 + indexB * 13) % 360) * myEngine::kDegToRad;
        normal = {std::cos(angle), std::sin(angle), 0.0f};
        gap = 0.0f;
    }
    const float overlap = (limit - gap) * strength;
    const float total = a.mass + b.mass;
    a.push -= normal * (overlap * b.mass / total);
    b.push += normal * (overlap * a.mass / total);
    return deep;
}

void EnemySeparation::CollectWalls(const Stage& stage)
{
    walls_.clear();
    for (const auto& line : stage.GetBlocks()) {
        for (const Block& block : line) {
            if (block.isActive) {
                walls_.push_back(block.obb);
            }
        }
    }
}

bool EnemySeparation::HitsWall(const myEngine::Vector3& at, float radius) const
{
    for (const myEngine::OBB& wall : walls_) {
        const float dx = at.x - wall.center.x, dy = at.y - wall.center.y;
        const float reach = radius + wall.halfExtents.x + wall.halfExtents.y + wall.halfExtents.z;
        if (dx * dx + dy * dy <= reach * reach && myEngine::CheckSphereVsOBB({at, radius}, wall).hit) {
            return true;
        }
    }
    return false;
}

void EnemySeparation::Move(float maxPush)
{
    for (Item& item : items_) {
        if (item.push.x == 0.0f && item.push.y == 0.0f) {
            continue;
        }
        // 1回で動かす量に上限（密集した瞬間に跳んで見えないように）。
        if (maxPush > 0.0f) {
            const float length = myEngine::Length(item.push);
            const float limit = item.radius * maxPush;
            if (length > limit && length > 0.0f) {
                item.push = item.push * (limit / length);
            }
        }
        const myEngine::Vector3 moved = item.position + item.push;
        if (!HitsWall(moved, item.radius)) {
            item.enemy->SetWorldPosition(moved);
        }
    }
}

} // namespace gameplay
