#include "game/run/session/SurvivorTutorialActions.h"
#include "game/run/session/SurvivorAudio.h"
#include "game/run/session/SurvivorHealPickups.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorLevelUp.h"
#include "game/run/session/SurvivorPickups.h"
#include "game/run/session/SurvivorRunRecorder.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/session/GameplaySystems.h"

namespace gameplay {

namespace {
/// @brief 説明で拾う欠片の数（全部拾うと、経験値が満タンになる）。
constexpr int kTutorialShards = 3;
/// @brief 説明のあと、本番を始めるときの Q のゲージ。
constexpr float kStartUltimateRatio = 0.1f;
} // namespace

void SurvivorTutorialActions::SpawnTutorialEnemy(size_t shape, const myEngine::Vector3& at, float chaseScale, int hp)
{
    if (!run_.spawner.SpawnShape(survivorrun::kShapePrefabs[shape], at, false)) {
        return;
    }
    const auto& [acceleration, speed] = run_.config.shapeChase[shape];
    ExpEnemy* enemy = run_.world.resources.enemyManager_->GetEnemyPtrs().back();
    enemy->GetChase().Set(acceleration * chaseScale, speed * chaseScale);
    enemy->SetHp(hp);
}

int SurvivorTutorialActions::CountTutorialEnemies() const
{
    return run_.spawner.CountAlive().total;
}

void SurvivorTutorialActions::PlayTutorialSound(const char* name)
{
    run_.audio.Play(name);
}

void SurvivorTutorialActions::DropTutorialShards(const std::vector<myEngine::Vector3>& places)
{
    run_.pickups.Clear();
    for (const myEngine::Vector3& at : places) {
        run_.pickups.Drop(at, 1, run_.random);
    }
}

void SurvivorTutorialActions::SetTutorialExp(int collected)
{
    run_.state.exp = run_.config.ExpToNextLevel(run_.state.level) * collected / kTutorialShards;
}

void SurvivorTutorialActions::StartTutorialLevelUp()
{
    // 経験値が満タンになり、強化の画面が開く。
    run_.state.exp = 0;
    ++run_.state.level;
    run_.state.levelTimes.push_back(run_.state.elapsed);
    run_.levelUp.Add(1);
}

bool SurvivorTutorialActions::IsTutorialLevelUpDone() const
{
    // 画面が開くまでの間も、まだ終わっていない。
    return run_.levelUp.GetPending() == 0 && !run_.levelUp.IsOpen() && !run_.levelUp.IsWaiting();
}

void SurvivorTutorialActions::SetTutorialUltimate(bool full)
{
    run_.hero.SetUltimateRatio(full ? 1.0f : 0.0f);
}

bool SurvivorTutorialActions::IsTutorialUltimateActive() const
{
    return run_.hero.UltimateActive();
}

void SurvivorTutorialActions::StartMainRun()
{
    // 時間・湧き方・HP・Q を始めの値に戻す（レベルと選んだ強化は残す）。
    run_.pickups.Clear();
    run_.heals.Clear();
    run_.state.elapsed = 0.0f;
    run_.state.exp = 0;
    run_.spawner.ResetGrowth();
    run_.hero.SetUltimateRatio(kStartUltimateRatio);
    run_.world.combatFlow->SetDefeatedEnemies(0);
    run_.recorder.RestartHits();
    run_.world.resources.player_->GetVitality().Heal(run_.world.resources.player_->GetMaxHp());
}

} // namespace gameplay
