#include "game/player/actor/PlayerVitality.h"
#include "game/player/PlayerDerivedStats.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kFeedbackSeconds = 0.18f;
constexpr float kRoomInvincibleSeconds = 0.45f;
constexpr float kGuardInvincibleSeconds = 0.5f;
constexpr float kReviveInvincibleSeconds = 2.0f;
constexpr float kDamageWindowSeconds = 1.0f;
constexpr const char* kUnknownHitName = "爆発など";

/// @brief 最大HP maxHp の ratio 倍を、1以上の整数にする。
uint32_t RatioOf(int maxHp, float ratio)
{
    return static_cast<uint32_t>((std::max)(1.0f, std::round(static_cast<float>(maxHp) * ratio)));
}
} // namespace

void PlayerVitality::Update(float deltaTime)
{
    invincibleSeconds_ -= deltaTime;
    clock_ += deltaTime;
    feedbackSeconds_ = (std::max)(0.0f, feedbackSeconds_ - deltaTime);
    if (!shieldConfig_.enabled || hp_ <= 0) {
        return;
    }
    if (shieldRegenWait_ > 0.0f) {
        shieldRegenWait_ = (std::max)(0.0f, shieldRegenWait_ - deltaTime);
    } else {
        shield_ += ShieldCapacity() * shieldConfig_.regenPerSecond * deltaTime;
    }
    shield_ = (std::clamp)(shield_, 0.0f, ShieldCapacity());
}

void PlayerVitality::ResetForRoom()
{
    invincibleSeconds_ = kRoomInvincibleSeconds;
    feedbackSeconds_ = 0.0f;
}

void PlayerVitality::TakeDamage(const Hit& hit)
{
    if (hp_ <= 0 || hit.amount == 0 || IsInvincible()) {
        return;
    }
    const uint32_t amount = rules_.enabled ? ApplyRules(hit) : hit.amount;
    if (amount == 0 || debugNoDamage_) {
        return;
    }
    const int before = hp_;
    // 符号付きHPへ変換する前に残HPで制限し、極端な開発用ダメージでも整数変換を安全にする。
    hp_ -= static_cast<int>((std::min)(AbsorbWithShield(amount), static_cast<uint32_t>(hp_)));
    records_.hpLost += static_cast<uint64_t>(before - hp_);
    if (rules_.enabled) {
        // 受けたダメージの一部は、治すまで HP の上限から引かれる（最大HP-1 まで）。
        wound_ = (std::min)(static_cast<float>(maxHp_ - 1), wound_ + static_cast<float>(amount) * rules_.woundRatio);
    }
    feedbackSeconds_ = kFeedbackSeconds;
    invincibleSeconds_ = rules_.enabled ? 0.0f : hit.invincibleSeconds;
    // 予備の動力：倒れる当たりなら、残りがあれば立ち直る。
    if (hp_ <= 0 && revives_ > 0) {
        --revives_;
        ++records_.revivesUsed;
        hp_ = (std::max)(1, static_cast<int>(std::round(static_cast<float>(maxHp_) * reviveHpRatio_)));
        invincibleSeconds_ = kReviveInvincibleSeconds;
        revived_ = true;
    }
}

uint32_t PlayerVitality::ApplyRules(const Hit& hit)
{
    if (IsBlocked(hit.source)) {
        return 0;
    }
    const uint32_t capped = Cap(hit.amount);
    records_.capped += hit.amount - capped;
    if (capped == 0) {
        return 0;
    }
    recentDamage_.push_back({clock_, capped});
    if (rules_.hurtInvincible > 0.0f) {
        blockedUntil_ = clock_ + rules_.hurtInvincible;
    }
    if (hit.source != 0) {
        recentSources_.push_back({hit.source, clock_});
    }
    // 反応装甲：構えていれば、この当たりを丸ごと防ぐ。続けて当たらないよう、少しだけ無敵にする。
    if (guardReady_) {
        guardReady_ = false;
        ++records_.guardBlocks;
        invincibleSeconds_ = kGuardInvincibleSeconds;
        return 0;
    }
    const uint32_t amount = (std::max)(1u, static_cast<uint32_t>(std::round(static_cast<float>(capped) * damageTakenScale_)));
    records_.damageTaken += amount;
    ++records_.hits;
    records_.lastHit = hit.name.empty() ? std::string(kUnknownHitName) : hit.name;
    return amount;
}

bool PlayerVitality::IsBlocked(uint64_t source)
{
    std::erase_if(recentSources_, [&](const auto& entry) {
        return clock_ - entry.second >= rules_.sameSourceSeconds;
    });
    const bool sameSource = source != 0 && std::any_of(recentSources_.begin(), recentSources_.end(), [&](const auto& entry) {
                                return entry.first == source;
                            });
    if (sameSource) {
        ++records_.sameSourceBlocked;
        return true;
    }
    if (clock_ < blockedUntil_) {
        ++records_.invincibleBlocked;
        return true;
    }
    return false;
}

uint32_t PlayerVitality::Cap(uint32_t amount)
{
    std::erase_if(recentDamage_, [&](const auto& entry) {
        return clock_ - entry.first >= kDamageWindowSeconds;
    });
    uint32_t recent = 0;
    for (const auto& entry : recentDamage_) {
        recent += entry.second;
    }
    const uint32_t perSecond = RatioOf(maxHp_, rules_.maxPerSecondRatio);
    if (recent >= perSecond) {
        return 0;
    }
    return (std::min)({amount, RatioOf(maxHp_, rules_.maxHitRatio), perSecond - recent});
}

uint32_t PlayerVitality::AbsorbWithShield(uint32_t amount)
{
    if (!shieldConfig_.enabled) {
        return amount;
    }
    // 端数が残っていれば1点として受け止める。
    shieldRegenWait_ = shieldConfig_.regenDelay;
    const float incoming = static_cast<float>(amount);
    const float absorbed = (std::min)(incoming, shield_);
    shield_ -= absorbed;
    return amount - static_cast<uint32_t>((std::min)(incoming, std::ceil(absorbed)));
}

void PlayerVitality::Heal(int amount)
{
    const int limit = maxHp_ - (wound_ >= 1.0f ? GetWound() : 0);
    const int healed = (std::min)(amount, limit - hp_);
    if (hp_ <= 0 || healed <= 0) {
        return;
    }
    hp_ += healed;
    if (rules_.enabled) {
        records_.healed += static_cast<uint64_t>(healed);
    }
}

bool PlayerVitality::Spend(int amount)
{
    if (amount <= 0 || hp_ <= amount) {
        return false;
    }
    hp_ -= amount;
    return true;
}

void PlayerVitality::SetBaseMaxHp(int maxHp, bool heal)
{
    baseMaxHp_ = (std::max)(1, maxHp);
    ApplyMaxHp(heal);
}

void PlayerVitality::SetMaxHpOverride(int maxHp, bool heal)
{
    maxHpOverride_ = (std::max)(0, maxHp);
    ApplyMaxHp(heal);
}

void PlayerVitality::ApplyMaxHp(bool heal)
{
    const int before = maxHp_;
    maxHp_ = maxHpOverride_ > 0 ? maxHpOverride_ : baseMaxHp_;
    hp_ = ResolvePlayerRecalculatedHp(hp_, before, maxHp_, heal);
}

float PlayerVitality::GetFeedbackRatio() const
{
    return (std::clamp)(feedbackSeconds_ / kFeedbackSeconds, 0.0f, 1.0f);
}

void PlayerVitality::ConfigureShield(const ShieldConfig& config)
{
    shieldConfig_ = config;
    shieldRegenWait_ = 0.0f;
    shield_ = ShieldCapacity();
}

void PlayerVitality::ConfigureDamageRules(const DamageRules& rules)
{
    rules_ = rules;
    wound_ = 0.0f;
    recentSources_.clear();
    recentDamage_.clear();
    blockedUntil_ = -1.0f;
    records_.invincibleBlocked = 0;
}

void PlayerVitality::ReduceWound(float amount)
{
    wound_ = (std::max)(0.0f, wound_ - amount);
}

void PlayerVitality::SetRevives(int count, float hpRatio)
{
    revives_ = (std::max)(0, count);
    reviveHpRatio_ = hpRatio;
}
