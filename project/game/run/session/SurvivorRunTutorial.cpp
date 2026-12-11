#include "game/run/session/SurvivorRunController.h"
#include "GameStartMode.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"

// はじめての説明（SurvivorTutorial）から頼まれたことを、今のランに行う。説明の段と絵は SurvivorTutorial.cpp。

namespace gameplay {

void SurvivorRunController::StartTutorialIfNeeded()
{
    const bool requested = GameStartSession::ConsumeTutorialRequest();
    if (!config_.heroes.single || !LevelUpScreenOn() || test_.mode != AutoTest::None || test_.speedTest ||
        world_.titleDemoController->IsTitleDemo() || !requested) {
        return;
    }
    tutorial_.Start();
}

void SurvivorRunController::SpawnTutorialEnemy(size_t shape, const myEngine::Vector3& at, float chaseScale, int hp)
{
    if (!spawner_.SpawnShape(survivorrun::kShapePrefabs[shape], at, false)) {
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
    state_.exp = config_.ExpToNextLevel(state_.level) * collected / 3;
}

void SurvivorRunController::StartTutorialLevelUp()
{
    // 経験値が満タンになり、強化の画面が開く。
    state_.exp = 0;
    ++state_.level;
    state_.levelTimes.push_back(state_.elapsed);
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
    SetUltimateRatio(full ? 1.0f : 0.0f);
}

void SurvivorRunController::StartMainRun()
{
    // 時間・湧き方・HP・Q を始めの値に戻す（レベルと選んだ強化は残す）。
    pickups_.Clear();
    healPickups_.Clear();
    state_.elapsed = 0.0f;
    spawner_.ResetGrowth();
    state_.exp = 0;
    SetUltimateRatio(0.1f);
    world_.combatFlow->SetDefeatedEnemies(0);
    playLogHitsBase_ = world_.resources.player_->GetSurvivorHits();
    world_.resources.player_->HealRunPlayer(world_.resources.player_->GetMaxHp());
}

} // namespace gameplay
