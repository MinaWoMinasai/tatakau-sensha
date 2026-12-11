#include "Player.h"
#include <algorithm>

// 自機の性能・HP と、部屋を移るときの片付け。

void Player::ApplyBalanceConfig(const BalanceConfig& config)
{
    baseStats_.maxHp = static_cast<float>((std::max)(1, config.maxHp));
    baseStats_.reloadSpeed = (std::max)(0.05f, config.reloadSpeed);
    baseStats_.bulletDamage = (std::max)(0.1f, config.bulletDamage);
    baseStats_.bulletSpeed = (std::max)(0.01f, config.bulletSpeed);
    baseStats_.moveSpeed = (std::max)(0.01f, config.moveSpeed);
    baseStats_.staminaRecovery = (std::max)(0.0f, config.staminaRecovery);
    baseStats_.maxStamina = (std::max)(0.0f, config.maxStamina);
    baseStats_.bodyDamage = static_cast<float>((std::max)(1u, config.bodyDamage));

    minReloadSpeed_ = (std::max)(0.05f, config.minReloadSpeed);

    RecalculateStatsFromBase(config.healToFull);
}

void Player::SetRunModifiers(const TankRunModifiers& modifiers)
{
    const bool wasEnabled = runModifiers_.enabled;
    runModifiers_ = modifiers;
    weapons_.CancelRailCharge();
    if (!wasEnabled) {
        empJammerTimer_ = 0.0f;
    }
    RecalculateStatsFromBase(false);
}

bool Player::SpendRunHealth(int amount)
{
    if (isDead_ || amount <= 0 || hp_ <= amount) {
        return false;
    }
    // 自分で選んだイベントの代償は被弾ではないため、回避できず致死にもならない。
    hp_ -= amount;
    return true;
}

void Player::ResetRunRoomState(const myEngine::Vector3& position)
{
    if (isDead_) {
        return;
    }
    empJammerTimer_ = 0.0f;
    weapons_.ResetForRoom();
    velocity_ = {};
    inputDir_ = {};
    pendingMineDrops_.clear();
    pendingDashImpacts_.clear();
    dashImpactTargets_.clear();
    runRoomAwaitInputRelease_ = true;
    isDashing_ = false;
    dashTimer_ = 0.0f;
    dashCooldown_ = 0.0f;
    stats_.stamina = stats_.maxStamina;
    invincibleTimer_ = 0.45f;
    damageFeedbackTimer_ = 0.0f;
    movementParticleTimer_ = 0.0f;
    SetWorldPosition(position);
    UpdateBarrelLayout();
}

void Player::RecalculateStatsFromBase(bool healToFull)
{
    const int oldMaxHp = GetMaxHp();
    const float previousStamina = stats_.stamina;
    stats_ = ClampPlayerStats(baseStats_, minReloadSpeed_);
    if (runModifiers_.enabled) {
        stats_.stamina = (std::min)(previousStamina, stats_.maxStamina);
    }
    // 機体の最大HP（育つ戦車の試作の機体の遊び方）。
    if (survivorMaxHp_ > 0) {
        stats_.maxHp = static_cast<float>(survivorMaxHp_);
    }
    SetDamage(static_cast<uint32_t>((std::max)(1.0f, stats_.bodyDamage)));
    hp_ = ResolvePlayerRecalculatedHp(hp_, oldMaxHp, GetMaxHp(), healToFull);
}
