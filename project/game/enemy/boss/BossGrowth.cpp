#include "game/enemy/boss/BossGrowth.h"
#include <algorithm>

namespace boss {
namespace {
constexpr int kMaxLevel = 6;
constexpr float kMinAimTurnSeconds = 0.05f;
} // namespace

GrowthConfig GrowthConfig::Clamped() const
{
    GrowthConfig result = *this;
    result.expEnemyContactDamage = (std::max)(1u, expEnemyContactDamage);
    result.healOnExpEnemyKill = (std::max)(0, healOnExpEnemyKill);
    result.killsPerLevel = (std::max)(1, killsPerLevel);
    result.maxHpGainPerLevel = (std::max)(0, maxHpGainPerLevel);
    result.levelingEnterPlayerDistance = (std::max)(1.0f, levelingEnterPlayerDistance);
    result.levelingExitPlayerDistance = (std::clamp)(levelingExitPlayerDistance, 0.5f, result.levelingEnterPlayerDistance);
    result.levelingSearchRadius = (std::max)(1.0f, levelingSearchRadius);
    result.aimTurnHalfSeconds = (std::max)(kMinAimTurnSeconds, aimTurnHalfSeconds);
    return result;
}

void Growth::Reset(int maxHp)
{
    level_ = 1;
    kills_ = 0;
    exp_ = 0;
    baseMaxHp_ = maxHp;
    healBudget_ = maxHp / 2;
}

bool Growth::RegisterKill(uint32_t expValue, int& hp, int& maxHp)
{
    ++kills_;
    exp_ += expValue;
    Heal(config_.healOnExpEnemyKill, hp, maxHp);
    if (kills_ % config_.killsPerLevel != 0 || level_ >= kMaxLevel) {
        return false;
    }
    ++level_;
    const int hpLimit = baseMaxHp_ + baseMaxHp_ / 2;
    const int hpGain = (std::max)(0, (std::min)(config_.maxHpGainPerLevel, hpLimit - maxHp));
    maxHp += hpGain;
    Heal(hpGain, hp, maxHp);
    return true;
}

void Growth::Heal(int amount, int& hp, int maxHp)
{
    const int healed = (std::min)((std::max)(0, (std::min)(amount, maxHp - hp)), healBudget_);
    healBudget_ -= healed;
    hp += healed;
}
} // namespace boss
