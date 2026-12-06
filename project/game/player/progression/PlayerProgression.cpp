#include "game/player/progression/PlayerProgression.h"
#include "FixedTimestep.h"
#include "game/player/combat/PlayerSystems.h"
#include "game/player/ui/PlayerPresentation.h"
#include "game/weapon/CombatTypes.h"
#include "Player.h"
#include "game/player/PlayerMovement.h"
#include "PlayerUiHelpers.h"
#include "game/enemy/visual/NeonDepthPlacement.h"
#include "StartupTrace.h"
#include "Stage.h"
#include "game/exp/ExpEnemy.h"
#include "game/enemy/actor/Enemy.h"
#include "game/exp/EnemyManager.h"
#include "Audio.h"
#include "game/ui/TankButtonUI.h"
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
        const int previousRank = GetRankFromLevel(player_.level_);
        player_.exp_ -= player_.nextLevelExp_;
        player_.level_++;
        player_.skillPoints_++;

        // 次の必要経験値を再計算（例: レベル * 100 + 補正）
        player_.nextLevelExp_ = GetNextLevelExp();

        if (player_.ui_->arenaUiEnabled_ && GetRankFromLevel(player_.level_) > previousRank) {
            player_.isChangeMode_ = true;
            // AddExpはPlayer::Update後の衝突処理から呼ばれる場合があるため、
            // 同じフレームの初回描画より先に遅延フォント更新を完了させる。
            player_.playerEvolution_->PrepareStaticEvolutionTextTextures();
            player_.playerEvolution_->PrepareEvolutionCircuitTextTextures();
        }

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
    if (!modifiers.enabled || !modifiers.railCannon) {
        player_.railCharge_.Reset();
    }
    if (!wasEnabled) {
        player_.ResetAdditionalAbilities();
        player_.runEvolutionActive_ = false;
    }
    player_.ui_->upgradeHudListVisibility_ = 0.0f;
    player_.ui_->upgradeHudMouseCaptured_ = false;
    RecalculateStatsFromBase(false);
}

float PlayerProgression::GetRunBaseReloadFrames() const
{
    return (std::max)(0.05f, player_.baseStats_.reloadSpeed);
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
    player_.specialMeleeElapsed_ = -1;
    player_.specialParriedBullets_.clear();
    player_.velocity_ = {};
    player_.move_ = {};
    player_.inputDir_ = {};
    player_.bulletCoolTime = 0.0f;
    player_.shootBarrelIndex_ = 0;
    player_.shootGroupIndex_ = 0;
    player_.weaponGroupCooldowns_.clear();
    player_.pendingLaserShots_.clear();
    player_.pendingMineDrops_.clear();
    player_.pendingMeleeSlashes_.clear();
    player_.pendingDashImpacts_.clear();
    player_.dashImpactTargets_.clear();
    player_.drones_.clear();
    player_.runHomingTargets_.clear();
    player_.runSupportDroneTimer_ = 0.0f;
    player_.runDashAttackTimer_ = 0.0f;
    player_.runOverdriveTimer_ = 0.0f;
    player_.runOverdriveCooldown_ = 0.0f;
    player_.runDashBurstPending_ = false;
    player_.runRoomAwaitInputRelease_ = true;
    player_.isDashing_ = false;
    player_.dashTimer_ = 0.0f;
    player_.dashCooldown_ = 0.0f;
    player_.isJustEvaded_ = false;
    player_.isBuffActive_ = false;
    player_.buffTimer_ = 0.0f;
    player_.requestSlow_ = false;
    player_.isSmash_ = false;
    player_.smashCharge_ = 0.0f;
    player_.smashDir_ = {};
    player_.meleeComboStep_ = 0;
    player_.meleeComboTimer_ = 0.0f;
    player_.saberCounterTimer_ = 0.0f;
    player_.isStealth_ = false;
    player_.stealthTimer_ = 0.0f;
    player_.stealthAlpha_ = 1.0f;
    player_.stats_.stamina = player_.stats_.maxStamina;
    player_.invincibleTimer_ = 0.45f;
    player_.damageFeedbackTimer_ = 0.0f;
    player_.movementParticleTimer_ = 0.0f;
    player_.primaryAttackPerformedEvent_ = false;
    player_.dashStartedEvent_ = false;
    player_.statUpgradePerformedEvent_ = false;
    player_.evolutionConfirmedEvent_ = false;
    player_.evolutionCancelledEvent_ = false;
    player_.isChangeMode_ = false;
    player_.ui_->upgradeHudMouseCaptured_ = false;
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

void PlayerProgression::Evolve(ClassType newClass)
{
    EvolveById(ClassTypeToString(newClass));
}

void PlayerProgression::EvolveById(const std::string& classId)
{
    const PlayerClassConfig* config = GetClassConfig(classId);
    if (!config || !IsRunCompatibleClass(*config)) {
        return;
    }

    player_.currentClassId_ = config->id;
    player_.currentClass_ = config->type;
    player_.bulletCoolTime = 0.0f;
    player_.shootBarrelIndex_ = 0;
    player_.shootGroupIndex_ = 0;
    player_.weaponGroupCooldowns_.clear();
    player_.drones_.clear();
    player_.runSupportDroneTimer_ = 0.0f;

    // 進化時に特殊状態をリセットする
    player_.isSmash_ = false;
    player_.smashCharge_ = 0.0f;
    player_.isStealth_ = false;

    // 旧機体の切替用に残っている互換分岐。現在の砲塔・外観の反映は下の再構築で行う。
    switch (player_.currentClass_) {
    case ClassType::Twin:

        break;
    }
    player_.InitializeBarrels();
    player_.UpdateBarrelLayout();

    player_.isChangeMode_ = false;
}

bool PlayerProgression::IsRunCompatibleClass(const PlayerClassConfig& config) const
{
    // Smasherは設定された砲を使わず、常に近接攻撃を行う。
    if (config.type == ClassType::Smasher) {
        return false;
    }
    if (config.usesDrone) {
        return true;
    }
    return std::any_of(config.barrels.begin(), config.barrels.end(), [](const WeaponMountConfig& mount) {
        return mount.fires && mount.weaponType == WeaponType::Projectile;
    });
}

bool PlayerProgression::IsEvolutionClassVisible(const std::string& classId) const
{
    // エディタで武器構成を変えても、現在のノードを表示したままにする。
    if (classId == player_.currentClassId_) {
        return true;
    }
    const PlayerClassConfig* config = GetClassConfig(classId);
    return config && IsRunCompatibleClass(*config);
}

bool PlayerProgression::CanEvolveTo(const std::string& classId) const
{
    const PlayerClassConfig* currentConfig = GetCurrentClassConfig();
    const PlayerClassConfig* targetConfig = GetClassConfig(classId);
    if (!currentConfig || !targetConfig || targetConfig->id == currentConfig->id || !IsRunCompatibleClass(*targetConfig)) {
        return false;
    }
    if (!player_.ui_->evolutionCircuitLoaded_ || !HasEvolutionEdge(currentConfig->id, targetConfig->id) ||
        targetConfig->requiredRank != currentConfig->requiredRank + 1) {
        return false;
    }
    return GetRankFromLevel(player_.level_) >= targetConfig->requiredRank;
}

bool PlayerProgression::HasEvolutionEdge(const std::string& from, const std::string& to) const
{
    return std::any_of(player_.ui_->evolutionCircuitEdges_.begin(), player_.ui_->evolutionCircuitEdges_.end(),
                       [&](const PlayerUiState::EvolutionCircuitEdgeDefinition& edge) {
                           return edge.from == from && edge.to == to;
                       });
}

bool PlayerProgression::TryConfirmEvolutionById(const std::string& classId)
{
    if (!CanEvolveTo(classId)) {
        return false;
    }
    const std::string previousClassId = player_.currentClassId_;
    EvolveById(classId);
    if (player_.ui_->evolutionHistory_.empty() || player_.ui_->evolutionHistory_.back() != previousClassId) {
        player_.ui_->evolutionHistory_.clear();
        player_.ui_->evolutionHistory_.push_back(previousClassId);
    }
    player_.ui_->evolutionHistory_.push_back(classId);
    player_.evolutionConfirmedEvent_ = true;
    return true;
}

bool PlayerProgression::LoadPlayerClassConfigs(const std::string& path)
{
    PlayerClassCatalog loadedCatalog;
    if (!loadedCatalog.Load(path)) {
        return false;
    }
    if (!loadedCatalog.Find(player_.currentClassId_)) {
        std::cerr << "[PlayerClass] Reload failed: current class is missing: " << player_.currentClassId_ << std::endl;
        return false;
    }
    // 現在の機体が残ることを確認してから確定する。失敗時はHP・装備・設定をそのまま保つ。
    player_.classCatalog_.Swap(loadedCatalog);
    return true;
}

bool PlayerProgression::ReloadPlayerClassConfigs(const std::string& path)
{
    const std::string activeClassId = player_.currentClassId_;
    if (!LoadPlayerClassConfigs(path)) {
        return false;
    }

    const PlayerClassConfig* config = GetClassConfig(activeClassId);
    if (!config) {
        std::cerr << "[PlayerClass] Reload failed: current class is unavailable." << std::endl;
        return false;
    }
    player_.currentClassId_ = activeClassId;
    player_.currentClass_ = config->type;
    player_.shootBarrelIndex_ = 0;
    player_.shootGroupIndex_ = 0;
    player_.weaponGroupCooldowns_.clear();
    player_.InitializeBarrels();
    player_.UpdateBarrelLayout();
    std::cerr << "[PlayerClass] Reload succeeded. Current class: " << player_.currentClassId_ << std::endl;
    return true;
}

Player::PlayerClassConfig PlayerProgression::CreateDefaultClassConfig(ClassType type) const
{
    return PlayerClassCatalog::CreateDefaultConfig(type);
}

void PlayerProgression::SavePlayerClassConfigs(const std::string& path) const
{
    player_.classCatalog_.Save(path);
}

const Player::PlayerClassConfig* PlayerProgression::GetClassConfig(ClassType type) const
{
    return player_.classCatalog_.Find(type);
}

const Player::PlayerClassConfig* PlayerProgression::GetClassConfig(const std::string& classId) const
{
    return player_.classCatalog_.Find(classId);
}

const Player::PlayerClassConfig* PlayerProgression::GetCurrentClassConfig() const
{
    if (player_.runModifiers_.enabled && player_.runEvolutionActive_) {
        return &player_.runEvolutionConfig_;
    }
    return GetClassConfig(player_.currentClassId_);
}

Player::PlayerClassConfig* PlayerProgression::GetMutableClassConfig(const std::string& classId)
{
    return player_.classCatalog_.FindMutable(classId);
}

int PlayerProgression::GetRankFromLevel(int level) const
{
    if (level >= 15) {
        return 4;
    }
    if (level >= 10) {
        return 3;
    }
    if (level >= 5) {
        return 2;
    }
    return 1;
}

int PlayerProgression::GetUpgradeLevel(int index) const
{
    if (index < 0 || index >= static_cast<int>(player_.upgradeLevels_.size())) {
        return 0;
    }
    return player_.upgradeLevels_[index];
}

const char* PlayerProgression::GetCurrentClassName() const
{
    if (const PlayerClassConfig* config = GetCurrentClassConfig()) {
        return config->displayName.c_str();
    }
    switch (player_.currentClass_) {
    case ClassType::Basic:
        return "Basic";
    case ClassType::Twin:
        return "Twin";
    case ClassType::MachineGun:
        return "MachineGun";
    case ClassType::Overseer:
        return "Overseer";
    case ClassType::Triple:
        return "Triple";
    case ClassType::Assassin:
        return "Assassin";
    case ClassType::Bounder:
        return "Bounder";
    case ClassType::Ninja:
        return "Ninja";
    case ClassType::Smasher:
        return "Smasher";
    case ClassType::Summoner:
        return "Summoner";
    }
    return "Unknown";
}

bool PlayerProgression::ApplyStatUpgrade([[maybe_unused]] int index)
{
    // レベルアップの性能強化は旧方式の機能。ランとタイトルデモではラン補正が常に有効なので、受け付けない。
    return false;
}

bool PlayerProgression::RefundStatUpgrade([[maybe_unused]] int index)
{
    // レベルアップの性能強化の払い戻しは旧方式の機能。ランとタイトルデモではラン補正が常に有効なので、受け付けない。
    return false;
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
    derivedStatsInput.runTuning = MakeTankRunTuning(player_.runModifiers_);
    derivedStatsInput.previousStamina = player_.stats_.stamina;

    player_.stats_ = CalculatePlayerDerivedStats(derivedStatsInput);
    // 機体の最大HP（育つ戦車の試作の機体の遊び方）。
    if (player_.survivorMaxHp_ > 0) {
        player_.stats_.maxHp = static_cast<float>(player_.survivorMaxHp_);
    }
    player_.SetDamage(static_cast<uint32_t>((std::max)(1.0f, player_.stats_.bodyDamage)));
    player_.hp_ = ResolvePlayerRecalculatedHp(player_.hp_, oldMaxHp, player_.GetMaxHp(), healToFull);
}
