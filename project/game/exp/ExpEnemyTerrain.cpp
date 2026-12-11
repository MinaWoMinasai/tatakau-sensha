#include "game/exp/ExpEnemyTerrain.h"
#include "ExpEnemyNavigation.h"
#include "Calculation.h"
#include "Stage.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace expenemy {
namespace {
/// @brief 線と、1つの軸の範囲 minimum〜maximum が重なる区間へ enter・leave を縮める。重ならなければ false。
bool ClipAxis(float start, float speed, float minimum, float maximum, float& enter, float& leave)
{
    if (std::abs(speed) < 0.0001f) {
        return start >= minimum && start <= maximum;
    }
    float nearT = (minimum - start) / speed;
    float farT = (maximum - start) / speed;
    if (nearT > farT) {
        std::swap(nearT, farT);
    }
    enter = (std::max)(enter, nearT);
    leave = (std::min)(leave, farT);
    return enter <= leave;
}
} // namespace

myEngine::Vector3 ClipRay(const Stage& stage, const myEngine::Vector3& origin, const myEngine::Vector3& direction, float distance)
{
    // XYの各軸で進行パラメーターの区間を絞り、境界接触も交差として受け付ける。
    float nearest = distance;
    for (const auto& row : stage.GetBlocks()) {
        for (const Block& block : row) {
            if (!block.isActive) {
                continue;
            }
            float enter = 0.0f;
            float leave = nearest;
            if (ClipAxis(origin.x, direction.x, block.aabb.min.x, block.aabb.max.x, enter, leave) &&
                ClipAxis(origin.y, direction.y, block.aabb.min.y, block.aabb.max.y, enter, leave)) {
                nearest = (std::max)(0.0f, enter);
            }
        }
    }
    return origin + direction * nearest;
}

bool HasLineOfSight(const Stage& stage, const myEngine::Vector3& origin, const myEngine::Vector3& target)
{
    myEngine::Segment ray{};
    ray.origin = origin;
    ray.diff = target - origin;
    const float targetDistance = myEngine::Length(ray.diff);
    for (const auto& row : stage.GetBlocks()) {
        for (const Block& block : row) {
            if (!block.isActive || !myEngine::IsCollision(block.aabb, ray)) {
                continue;
            }
            const myEngine::Vector3 blockCenter = (block.aabb.max + block.aabb.min) / 2.0f;
            if (myEngine::Length(blockCenter - origin) < targetDistance) {
                return false;
            }
        }
    }
    return true;
}

myEngine::Vector3 FindWaypoint(const Stage& stage, const myEngine::Vector3& from, const myEngine::Vector3& target, float clearance)
{
    constexpr int kWidth = MapChip::kNumBlockHorizontal;
    constexpr int kHeight = MapChip::kNumBlockVirtical;
    constexpr float kCellSize = 2.0f;
    std::array<bool, kWidth * kHeight> blocked{};
    for (const auto& row : stage.GetBlocks()) {
        for (const Block& block : row) {
            if (!block.isActive) {
                continue;
            }
            // 射線と異なり機体の幅を考慮するため、AABBを体の幅だけ広げた範囲の格子点を通行不可にする。
            const int minX = (std::max)(0, static_cast<int>(std::ceil((block.aabb.min.x - clearance) / kCellSize)));
            const int maxX = (std::min)(kWidth - 1, static_cast<int>(std::floor((block.aabb.max.x + clearance) / kCellSize)));
            const int minY = (std::max)(0, static_cast<int>(std::ceil((block.aabb.min.y - clearance) / kCellSize)));
            const int maxY = (std::min)(kHeight - 1, static_cast<int>(std::floor((block.aabb.max.y + clearance) / kCellSize)));
            for (int y = minY; y <= maxY; ++y) {
                for (int x = minX; x <= maxX; ++x) {
                    blocked[y * kWidth + x] = true;
                }
            }
        }
    }
    // 最も近い2単位間隔の格子点へ四捨五入し、マップ範囲へ制限する。添字はy * width + x。
    auto cell = [&](const myEngine::Vector3& position) {
        const int x = (std::clamp)(static_cast<int>(std::round(position.x / kCellSize)), 0, kWidth - 1);
        const int y = (std::clamp)(static_cast<int>(std::round(position.y / kCellSize)), 0, kHeight - 1);
        return y * kWidth + x;
    };
    const int next = FindExpEnemyNextCell<kWidth, kHeight>(blocked, cell(from), cell(target));
    return next >= 0 ? myEngine::Vector3{static_cast<float>(next % kWidth) * kCellSize, static_cast<float>(next / kWidth) * kCellSize, 0.0f}
                     : from;
}
} // namespace expenemy
