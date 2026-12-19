#include "game/enemy/boss/BossNavigator.h"
#include "Calculation.h"
#include "Stage.h"
#include "game/exp/ExpEnemyTerrain.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <vector>

namespace boss {
namespace {
constexpr float kBodyWidth = 3.2f;
constexpr float kRouteMargin = 0.25f;
constexpr float kSamePosition = 0.001f;
constexpr float kWaypointReached = 0.1f;
constexpr int kNearestSearchRadius = 8;
constexpr int kStraightCost = 10;
constexpr int kDiagonalCost = 14;

constexpr int kWidth = static_cast<int>(MapChip::kNumBlockHorizontal);
constexpr int kHeight = static_cast<int>(MapChip::kNumBlockVirtical);

/// @brief 探索セルの一次元IDと、到達コストに推定残距離を足した優先度を保持する。
struct QueueNode {
    int id = 0;
    int priority = 0;

    /// @brief キューでは優先度の小さい候補を先に取り出す。
    bool operator>(const QueueNode& other) const
    {
        return priority > other.priority;
    }
};

bool IsInside(int x, int y)
{
    return x >= 0 && y >= 0 && x < kWidth && y < kHeight;
}
} // namespace

bool Navigator::HasClearRoute(const myEngine::Vector3& from, const myEngine::Vector3& to) const
{
    if (!stage_) {
        return false;
    }
    myEngine::Vector3 toTarget = to - from;
    toTarget.z = 0.0f;
    if (myEngine::Length(toTarget) < kSamePosition) {
        return true;
    }
    const myEngine::Vector3 normal = myEngine::Normalize(toTarget);
    const myEngine::Vector3 side = {-normal.y, normal.x, 0.0f};
    const float halfWidth = kBodyWidth * 0.5f + kRouteMargin;
    // 中央と左右の線分で機体幅の通行を近似する。線分AABB判定は端点の接触も含む。
    for (const myEngine::Vector3& origin : {from, from + side * halfWidth, from - side * halfWidth}) {
        myEngine::Segment ray;
        ray.origin = origin;
        ray.diff = toTarget;
        for (const auto& row : stage_->GetBlocks()) {
            for (const Block& block : row) {
                if (block.isActive && myEngine::IsCollision(block.aabb, ray)) {
                    return false;
                }
            }
        }
    }
    return true;
}

bool Navigator::CanSee(const myEngine::Vector3& from, const myEngine::Vector3& to) const
{
    return stage_ && myEngine::Length(to - from) >= kSamePosition && expenemy::HasLineOfSight(*stage_, from, to);
}

std::optional<myEngine::Vector3> Navigator::FindPathDirection(const myEngine::Vector3& from, const myEngine::Vector3& to) const
{
    if (!stage_ || HasClearRoute(from, to)) {
        return std::nullopt;
    }
    const std::optional<Cell> start = ToCell(from);
    const std::optional<Cell> goal = ToCell(to);
    if (!start || !goal) {
        return std::nullopt;
    }
    const std::optional<Cell> next = FindFirstStep(FindNearestPassable(*start), FindNearestPassable(*goal));
    if (!next) {
        return std::nullopt;
    }
    myEngine::Vector3 toWaypoint = ToWorld(*next) - from;
    toWaypoint.z = 0.0f;
    if (myEngine::Length(toWaypoint) < kWaypointReached) {
        return std::nullopt;
    }
    return myEngine::Normalize(toWaypoint);
}

std::optional<Navigator::Cell> Navigator::FindFirstStep(const Cell& start, const Cell& goal) const
{
    auto toId = [](const Cell& cell) { return cell.y * kWidth + cell.x; };
    auto heuristic = [&goal](const Cell& cell) { return std::abs(cell.x - goal.x) + std::abs(cell.y - goal.y); };

    std::vector<int> cameFrom(kWidth * kHeight, -1);
    std::vector<int> cost(kWidth * kHeight, (std::numeric_limits<int>::max)());
    std::priority_queue<QueueNode, std::vector<QueueNode>, std::greater<QueueNode>> open;
    const int startId = toId(start);
    const int goalId = toId(goal);
    cost[startId] = 0;
    open.push({startId, heuristic(start)});

    // 8近傍を探索する。斜め移動は隣の縦横セルも通れる場合に限り、角をすり抜けない。
    constexpr std::array<Cell, 8> kDirections = {Cell{1, 0}, Cell{-1, 0}, Cell{0, 1},  Cell{0, -1},
                                                 Cell{1, 1}, Cell{1, -1}, Cell{-1, 1}, Cell{-1, -1}};
    while (!open.empty()) {
        const QueueNode current = open.top();
        open.pop();
        if (current.id == goalId) {
            break;
        }
        const Cell position{current.id % kWidth, current.id / kWidth};
        for (const Cell& step : kDirections) {
            const Cell next{position.x + step.x, position.y + step.y};
            const int nextId = toId(next);
            if (!IsInside(next.x, next.y) || (!IsPassable(next.x, next.y) && nextId != goalId)) {
                continue;
            }
            const bool diagonal = step.x != 0 && step.y != 0;
            if (diagonal && (!IsPassable(position.x + step.x, position.y) || !IsPassable(position.x, position.y + step.y))) {
                continue;
            }
            const int newCost = cost[current.id] + (diagonal ? kDiagonalCost : kStraightCost);
            if (newCost >= cost[nextId]) {
                continue;
            }
            cost[nextId] = newCost;
            cameFrom[nextId] = current.id;
            open.push({nextId, newCost + heuristic(next) * kStraightCost});
        }
    }
    if (cameFrom[goalId] < 0) {
        return std::nullopt;
    }
    int id = goalId;
    while (cameFrom[id] >= 0 && cameFrom[id] != startId) {
        id = cameFrom[id];
    }
    return Cell{id % kWidth, id / kWidth};
}

std::optional<Navigator::Cell> Navigator::ToCell(const myEngine::Vector3& position)
{
    // blocks_[y][x]に対応させる。列は右向き、CSVの行は下向きなのでワールドYを反転する。
    const int x = static_cast<int>(std::round(position.x / MapChip::kBlockWidth));
    const int y = static_cast<int>(MapChip::kNumBlockVirtical - 1 - std::round(position.y / MapChip::kBlockHeight));
    if (!IsInside(x, y)) {
        return std::nullopt;
    }
    return Cell{x, y};
}

myEngine::Vector3 Navigator::ToWorld(const Cell& cell)
{
    return {MapChip::kBlockWidth * static_cast<float>(cell.x),
            MapChip::kBlockHeight * static_cast<float>(MapChip::kNumBlockVirtical - 1 - cell.y), 0.0f};
}

bool Navigator::IsOpen(int x, int y) const
{
    if (x <= 0 || y <= 0 || x >= kWidth - 1 || y >= kHeight - 1) {
        return false;
    }
    const auto& blocks = stage_->GetBlocks();
    if (y >= static_cast<int>(blocks.size()) || x >= static_cast<int>(blocks[y].size())) {
        return false;
    }
    return !blocks[y][x].isActive;
}

bool Navigator::IsPassable(int x, int y) const
{
    // 機体半幅を覆うセル数へ切り上げ、周辺の正方形領域も空いていることを求める。
    const int clearance = static_cast<int>(std::ceil((kBodyWidth * 0.5f) / MapChip::kBlockWidth));
    for (int offsetY = -clearance; offsetY <= clearance; ++offsetY) {
        for (int offsetX = -clearance; offsetX <= clearance; ++offsetX) {
            if (!IsOpen(x + offsetX, y + offsetY)) {
                return false;
            }
        }
    }
    return true;
}

Navigator::Cell Navigator::FindNearestPassable(const Cell& base) const
{
    if (IsPassable(base.x, base.y)) {
        return base;
    }
    for (int radius = 1; radius < kNearestSearchRadius; ++radius) {
        Cell best = base;
        float bestDistance = (std::numeric_limits<float>::max)();
        for (int y = base.y - radius; y <= base.y + radius; ++y) {
            for (int x = base.x - radius; x <= base.x + radius; ++x) {
                if (!IsInside(x, y) || !IsPassable(x, y)) {
                    continue;
                }
                const float distance = myEngine::Length(ToWorld({x, y}) - ToWorld(base));
                if (distance < bestDistance) {
                    bestDistance = distance;
                    best = {x, y};
                }
            }
        }
        if (bestDistance < (std::numeric_limits<float>::max)()) {
            return best;
        }
    }
    return base;
}
} // namespace boss
