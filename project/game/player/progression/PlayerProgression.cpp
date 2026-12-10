#include "game/player/progression/PlayerProgression.h"
#include "FixedTimestep.h"
#include "game/player/combat/PlayerSystems.h"
#include "game/player/actor/Player.h"
#include "game/weapon/CombatTypes.h"
#include "Player.h"
#include "game/player/PlayerMovement.h"
#include "game/enemy/visual/NeonDepthPlacement.h"
#include "StartupTrace.h"
#include "Stage.h"
#include "game/exp/ExpEnemy.h"
#include "game/enemy/actor/Enemy.h"
#include "game/exp/EnemyManager.h"
#include "Audio.h"
#include "game/ui/NeonTextEffect.h"
#include "ObjectPostEffect.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

void PlayerProgression::ApplyBalanceConfig(const BalanceConfig& config)
{
    player_.baseStats_.maxHp = static_cast<float>((std::max)(1, config.maxHp));
    player_.baseStats_.reloadSpeed = (std::max)(0.05f, config.reloadSpeed);
    player_.baseStats_.bulletDamage = (std::max)(0.1f, config.bulletDamage);
    player_.baseStats_.bulletSpeed = (std::max)(0.01f, config.bulletSpeed);
    player_.baseStats_.moveSpeed = (std::max)(0.01f, config.moveSpeed);
    player_.baseStats_.staminaRecovery = (std::max)(0.0f, config.staminaRecovery);
    player_.baseStats_.maxStamina = (std::max)(0.0f, config.maxStamina);
    player_.baseStats_.bodyDamage = static_cast<float>((std::max)(1u, config.bodyDamage));

    player_.minReloadSpeed_ = (std::max)(0.05f, config.minReloadSpeed);

    RecalculateStatsFromBase(config.healToFull);
}

void PlayerProgression::SetRunModifiers(const TankRunModifiers& modifiers)
{
    const bool wasEnabled = player_.runModifiers_.enabled;
    player_.runModifiers_ = modifiers;
    player_.railCharge_.Reset();
    if (!wasEnabled) {
        player_.ResetAdditionalAbilities();
    }
    RecalculateStatsFromBase(false);
}

void PlayerProgression::HealRunPlayer(int amount)
{
    if (player_.isDead_ || amount <= 0) {
        return;
    }
    player_.hp_ += (std::min)(amount, (std::max)(0, player_.GetMaxHp() - player_.hp_));
}

bool PlayerProgression::SpendRunHealth(int amount)
{
    if (player_.isDead_ || amount <= 0 || player_.hp_ <= amount) {
        return false;
    }
    // 自分で選んだイベントの代償は被弾ではないため、回避できず致死にもならない。
    player_.hp_ -= amount;
    return true;
}

void PlayerProgression::ResetRunRoomState(const myEngine::Vector3& position)
{
    if (player_.isDead_) {
        return;
    }
    player_.ResetAdditionalAbilities();
    player_.railCharge_.Reset();
    player_.pendingSpecialCombatEvents_.clear();
    player_.velocity_ = {};
    player_.inputDir_ = {};
    player_.bulletCoolTime = 0.0f;
    player_.shootBarrelIndex_ = 0;
    player_.pendingMineDrops_.clear();
    player_.pendingDashImpacts_.clear();
    player_.dashImpactTargets_.clear();
    player_.runHomingTargets_.clear();
    player_.runRoomAwaitInputRelease_ = true;
    player_.isDashing_ = false;
    player_.dashTimer_ = 0.0f;
    player_.dashCooldown_ = 0.0f;
    player_.stats_.stamina = player_.stats_.maxStamina;
    player_.invincibleTimer_ = 0.45f;
    player_.damageFeedbackTimer_ = 0.0f;
    player_.movementParticleTimer_ = 0.0f;
    for (auto& barrel : player_.barrels_) {
        barrel.recoilOffset = 0.0f;
        barrel.muzzleFlashTimer = 0.0f;
    }
    player_.SetWorldPosition(position);
    player_.UpdateBarrelLayout();
}

void PlayerProgression::RecalculateStatsFromBase(bool healToFull)
{
    const int oldMaxHp = player_.GetMaxHp();
    const float previousStamina = player_.stats_.stamina;
    player_.stats_ = ClampPlayerStats(player_.baseStats_, player_.minReloadSpeed_);
    if (player_.runModifiers_.enabled) {
        player_.stats_.stamina = (std::min)(previousStamina, player_.stats_.maxStamina);
    }
    // 機体の最大HP（育つ戦車の試作の機体の遊び方）。
    if (player_.survivorMaxHp_ > 0) {
        player_.stats_.maxHp = static_cast<float>(player_.survivorMaxHp_);
    }
    player_.SetDamage(static_cast<uint32_t>((std::max)(1.0f, player_.stats_.bodyDamage)));
    player_.hp_ = ResolvePlayerRecalculatedHp(player_.hp_, oldMaxHp, player_.GetMaxHp(), healToFull);
}
