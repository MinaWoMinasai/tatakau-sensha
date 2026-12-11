#include "game/exp/ExpEnemyBurn.h"
#include <algorithm>
#include <cmath>

namespace expenemy {
namespace {
constexpr float kTickSeconds = 0.5f;
}

void Burn::Ignite(float damagePerSecond, float seconds)
{
    if (damagePerSecond <= 0.0f) {
        return;
    }
    if (remaining_ <= 0.0f) {
        nextTick_ = kTickSeconds;
    }
    remaining_ = (std::max)(remaining_, seconds);
    damagePerSecond_ = (std::max)(damagePerSecond_, damagePerSecond);
}

uint32_t Burn::Advance(float deltaTime)
{
    if (remaining_ <= 0.0f) {
        return 0;
    }
    remaining_ -= deltaTime;
    nextTick_ -= deltaTime;
    if (nextTick_ > 0.0f) {
        return 0;
    }
    nextTick_ += kTickSeconds;
    return static_cast<uint32_t>((std::max)(1.0f, std::round(damagePerSecond_ * kTickSeconds)));
}
} // namespace expenemy
