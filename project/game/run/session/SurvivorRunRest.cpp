#include "game/run/session/SurvivorRunController.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>

// 育つ戦車の試作の休憩部屋（計画書 p3 の W6・G6：メニューの形）。

namespace gameplay {

void SurvivorRunController::OpenRestRoom()
{
    restRoomOpen_ = true;
    SyncAmmoFromPlayer();
    RefreshRestRoom();
}

void SurvivorRunController::ApplyStageSettings(int stage)
{
    stage_ = (std::clamp)(stage, 0, StageCount() - 1);
    // ステージ1・2は時間で出口が開き、ボスステージは exitSeconds でボス（宿敵）が出て、倒すと出口が開く（G3）。
    // 機体の遊び方では、波は seconds 秒で終わり、ボスの波は bossDelay 秒でボスが出る（H1）。
    config_.exitOpenSeconds = (IsBossStage() ? config_.waves.bossDelay : config_.waves.seconds);
    config_.rival.enabled = IsBossStage();
}

void SurvivorRunController::StartNextStage()
{
    if (IsBossStage()) {
        return;
    }
    restRoomOpen_ = false;
    ApplyStageSettings(stage_ + 1);
    // 区画の時計・湧き方・脅威・出口・宿敵・床の物を、区画の始めの状態へ戻す（拾った物の袋と枠の武器・弾はそのまま）。
    elapsed_ = 0.0f;
    timelineNext_ = 0;
    ringWarning_.at = -1.0f;
    midBosses_.clear();
    healPickups_.clear();
    hasLastPlayerPosition_ = false;
    playerVelocity_ = {};
    cleared_ = false;
    rivalSpawned_ = false;
    rivalDefeated_ = false;
    rivalSpawnedAt_ = -1.0f;
    rivalDefeatedAt_ = -1.0f;
    threatStage_ = 1;
    spawnBudget_ = 0.0f;
    ResetGrowth();
    nextSwarm_ = config_.swarm.from;
    nextTank_ = config_.tanks.from;
    nextBigPentagon_ = config_.bigPentagon.from;
    nextHeavy_ = 0.0f;
    nextRing_ = 0.0f;
    pendingWaves_.clear();
    ResetEliteTimers();
    pickups_.Clear();
    damageNumbers_.Clear();
    world_.resources.enemyManager_->ClearRunActors();
    world_.resources.bulletManager_->ClearAll();
    // 休憩したので、HPは満タンに戻し、部屋の真ん中から始める。機体の遊び方では HP は戻さない（H8：修理で治す）。
    auto& player = *world_.resources.player_;
    const int hpBefore = player.GetHp();
    player.ResetRunRoomState(survivorrun::kPlayerStart);
    player.SpendRunHealth(player.GetHp() - hpBefore);
    wavePoints_ = 0;
    waveDamageStart_ = player.GetSurvivorDamageTaken();
    waveCappedStart_ = player.GetSurvivorDamageCapped();
    world_.resources.camera->SetTranslate({survivorrun::kPlayerStart.x, survivorrun::kPlayerStart.y, world_.resources.camera->GetTranslate().z});
    world_.resources.camera->Update();
    weaponEquipped_ = false;
    EquipWeapon(activeSlot_);
    // 機体の移動の速さは戻す（Q のゲージは持ち越す）。
    player.SetSurvivorMoveScale(1.0f);
    const std::string name = (IsBossStage() ? std::string("ボスの波") : "波 " + std::to_string(stage_ + 1));
    world_.combatFlow->SetEventCallout(name, 1.6f);
    // 波の終わりで閉じたレベルアップの3択を、選べる回数が残っていれば開き直す。
    if (heroPendingLevelUps_ > 0) {
        OpenHeroLevelUp();
    }
}

void SurvivorRunController::LeaveRestRoom()
{
    restRoomOpen_ = false;
    world_.combatFlow->EnterResultState(true);
}

void SurvivorRunController::RefreshSlotsAfterChange(size_t changedSlot)
{
    SyncAmmoFromPlayer();
    SyncSlotWeapons();
    if (changedSlot < weaponSlots_.size()) {
        magazines_[changedSlot] = weaponSlots_[changedSlot] >= 0 ? SlotWeapon(changedSlot).magazine : 0;
        weaponHeat_[changedSlot] = {};
    }
    // 構えている武器を入れ直して、形・弾・チップを効かせ直す（替えた回数には数えない）。
    weaponEquipped_ = false;
    EquipWeapon(activeSlot_);
    RefreshWeaponSlots();
}

} // namespace gameplay
