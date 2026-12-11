#include "game/run/session/SurvivorRunController.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>

// 育つ戦車の試作の休憩部屋（計画書 p3 の W6・G6：メニューの形）。

namespace gameplay {

void SurvivorRunController::OpenRestRoom()
{
    restRoomOpen_ = true;
    RefreshRestRoom();
}

void SurvivorRunController::ApplyStageSettings(int stage)
{
    state_.stage = (std::clamp)(stage, 0, StageCount(config_) - 1);
    // ステージ1・2は時間で出口が開き、ボスステージは exitSeconds でボス（宿敵）が出て、倒すと出口が開く（G3）。
    // 機体の遊び方では、波は seconds 秒で終わり、ボスの波は bossDelay 秒でボスが出る（H1）。
    config_.exitOpenSeconds = (IsBossStage(config_, state_) ? config_.waves.bossDelay : config_.waves.seconds);
    config_.rival.enabled = IsBossStage(config_, state_);
}

void SurvivorRunController::StartNextStage()
{
    if (IsBossStage(config_, state_)) {
        return;
    }
    restRoomOpen_ = false;
    ApplyStageSettings(state_.stage + 1);
    // 区画の時計・湧き方・脅威・出口・宿敵・床の物を、区画の始めの状態へ戻す（Q のゲージと主武器はそのまま）。
    state_.elapsed = 0.0f;
    state_.cleared = false;
    rival_.Reset();
    spawner_.StartStage();
    healPickups_.Clear();
    pickups_.Clear();
    damageNumbers_.Clear();
    world_.resources.enemyManager_->ClearRunActors();
    world_.resources.bulletManager_->ClearAll();
    // 休憩したので、HPは満タンに戻し、部屋の真ん中から始める。機体の遊び方では HP は戻さない（H8：修理で治す）。
    auto& player = *world_.resources.player_;
    const int hpBefore = player.GetHp();
    player.ResetRunRoomState(survivorrun::kPlayerStart);
    player.SpendRunHealth(player.GetHp() - hpBefore);
    state_.wavePoints = 0;
    state_.waveDamageStart = player.GetSurvivorDamageTaken();
    state_.waveCappedStart = player.GetSurvivorDamageCapped();
    world_.resources.camera->SetTranslate({survivorrun::kPlayerStart.x, survivorrun::kPlayerStart.y, world_.resources.camera->GetTranslate().z});
    world_.resources.camera->Update();
    EquipPrimary(false);
    // 機体の移動の速さは戻す（Q のゲージは持ち越す）。
    player.SetSurvivorMoveScale(1.0f);
    const std::string name = (IsBossStage(config_, state_) ? std::string("ボスの波") : "波 " + std::to_string(state_.stage + 1));
    world_.gameplayHud->ShowCallout(name, 1.6f);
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

} // namespace gameplay
