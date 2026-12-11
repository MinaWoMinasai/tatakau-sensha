#include "game/run/session/SurvivorRunController.h"
#include "GameStartMode.h"
#include "game/session/GameplaySystems.h"
#include <array>

// はじめての説明（SurvivorTutorial）から頼まれたことを、今のランに行う。説明の段と絵は SurvivorTutorial.cpp。

namespace gameplay {

void SurvivorRunController::StartTutorialIfNeeded()
{
    const bool requested = GameStartSession::ConsumeTutorialRequest();
    if (!config_.heroes.single || !LevelUpScreenOn() || test_.mode != AutoTest::None || test_.speedTest || world_.demo.titleDemo_ || !requested) {
        return;
    }
    tutorial_.Start();
}

void SurvivorRunController::SpawnTutorialEnemy(size_t shape, const myEngine::Vector3& at, float chaseScale, int hp)
{
    static constexpr std::array<const char*, 3> kShapes{"Square", "Triangle", "Pentagon"};
    if (!SpawnShape(kShapes[shape], at, false)) {
        return;
    }
    ExpEnemy* enemy = world_.resources.enemyManager_->GetEnemyPtrs().back();
    enemy->SetPlayerChase(config_.shapeChase[shape].first * chaseScale, config_.shapeChase[shape].second * chaseScale);
    enemy->SetHp(hp);
}

void SurvivorRunController::DropTutorialShards(const std::vector<myEngine::Vector3>& places)
{
    pickups_.Clear();
    for (const myEngine::Vector3& at : places) {
        pickups_.Drop(at, 1, random_);
    }
}

void SurvivorRunController::SetTutorialExp(int collected)
{
    exp_ = config_.ExpToNextLevel(level_) * collected / 3;
}

void SurvivorRunController::StartTutorialLevelUp()
{
    // 経験値が満タンになり、強化の画面が開く。
    exp_ = 0;
    ++level_;
    levelTimes_.push_back(elapsed_);
    ++heroPendingLevelUps_;
    RequestHeroLevelUp();
}

bool SurvivorRunController::IsTutorialLevelUpDone() const
{
    // 画面が開くまでの間も、まだ終わっていない。
    return heroPendingLevelUps_ == 0 && !heroLevelUpOpen_ && levelUpDelay_ <= 0.0f;
}

void SurvivorRunController::SetTutorialUltimate(bool full)
{
    ultimateCharge_ = full ? Hero().ultimateCharge : 0.0f;
}

void SurvivorRunController::StartMainRun()
{
    // 時間・湧き方・HP・Q を始めの値に戻す（レベルと選んだ強化は残す）。
    pickups_.Clear();
    healPickups_.clear();
    elapsed_ = 0.0f;
    ResetGrowth();
    exp_ = 0;
    ultimateCharge_ = Hero().ultimateCharge * 0.1f;
    world_.combat.defeatedEnemies_ = 0;
    playLogHitsBase_ = world_.resources.player_->GetSurvivorHits();
    world_.resources.player_->HealRunPlayer(world_.resources.player_->GetMaxHp());
}

} // namespace gameplay
