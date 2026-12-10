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

void PlayerProgression::AddExp(int amount)
{
    if (player_.level_ >= player_.kMaxLevel) {
        return;
    }

    player_.exp_ += amount;
    // レベルアップ判定（余剰分も考慮してループ）
    while (player_.exp_ >= player_.nextLevelExp_) {
        player_.exp_ -= player_.nextLevelExp_;
        player_.level_++;
        player_.skillPoints_++;

        // 次の必要経験値を再計算（例: レベル * 100 + 補正）
        player_.nextLevelExp_ = GetNextLevelExp();

        if (player_.level_ >= player_.kMaxLevel) {
            player_.exp_ = player_.nextLevelExp_; // カンスト表示用
            break;
        }
    }
}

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

    player_.healthRegenUpgradeRate_ = (std::max)(0.0f, config.healthRegenUpgrade);
    player_.maxHpUpgradeRate_ = (std::max)(0.0f, config.maxHpUpgradeAmount);
    player_.bodyDamageUpgradeRate_ = (std::max)(0.0f, config.bodyDamageUpgrade);
    player_.bulletSpeedUpgradeRate_ = config.bulletSpeedUpgrade;
    player_.bulletDamageUpgradeRate_ = (std::max)(0.0f, config.bulletDamageUpgrade);
    player_.reloadUpgradeRate_ = (std::max)(0.0f, config.reloadUpgrade);
    player_.moveSpeedUpgradeRate_ = config.moveSpeedUpgrade;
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

int PlayerProgression::GetNextLevelExp() const
{
    // 簡易的な計算式（必要に応じて調整）
    return player_.level_ * 10 + 20;
}

int PlayerProgression::GetUpgradeLevel(int index) const
{
    if (index < 0 || index >= static_cast<int>(player_.upgradeLevels_.size())) {
        return 0;
    }
    return player_.upgradeLevels_[index];
}

void PlayerProgression::RecalculateStatsFromBase(bool healToFull)
{
    const int oldMaxHp = player_.GetMaxHp();
    PlayerDerivedStatsInput derivedStatsInput{};
    derivedStatsInput.base = player_.baseStats_;
    derivedStatsInput.upgradeLevels = player_.upgradeLevels_;
    derivedStatsInput.upgradeRates = {player_.healthRegenUpgradeRate_, player_.maxHpUpgradeRate_,        player_.bodyDamageUpgradeRate_,
                                      player_.bulletSpeedUpgradeRate_, player_.bulletDamageUpgradeRate_, player_.reloadUpgradeRate_,
                                      player_.moveSpeedUpgradeRate_,   player_.minReloadSpeed_};
    derivedStatsInput.runEnabled = player_.runModifiers_.enabled;
    derivedStatsInput.previousStamina = player_.stats_.stamina;

    player_.stats_ = CalculatePlayerDerivedStats(derivedStatsInput);
    // 機体の最大HP（育つ戦車の試作の機体の遊び方）。
    if (player_.survivorMaxHp_ > 0) {
        player_.stats_.maxHp = static_cast<float>(player_.survivorMaxHp_);
    }
    player_.SetDamage(static_cast<uint32_t>((std::max)(1.0f, player_.stats_.bodyDamage)));
    player_.hp_ = ResolvePlayerRecalculatedHp(player_.hp_, oldMaxHp, player_.GetMaxHp(), healToFull);
}
