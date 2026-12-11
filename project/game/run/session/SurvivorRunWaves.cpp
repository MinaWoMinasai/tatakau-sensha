#include "game/run/session/SurvivorRunController.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

// 育つ戦車の試作の機体の遊び方の出撃の流れ（計画書 p4 の K3）：seconds 秒の波を count 回、そのあとボスの波。
// 波が終わると、欠片を拾ったことにして敵と弾を片付け、波の間の画面（K4 でショップ）を開く。HP は波の間に戻らない（H8）。

namespace gameplay {

int SurvivorRunController::WavePoints(const ExpEnemy& enemy) const
{
    // 重い四角と大五角は、ふつうの形より大きく作られている（scale 1.7 ほど）。
    switch (enemy.GetType()) {
    case ExpEnemyType::Triangle:
        return config_.waves.triangle;
    case ExpEnemyType::Square:
        return enemy.IsLarge() ? config_.waves.heavySquare : config_.waves.square;
    case ExpEnemyType::Pentagon:
        return enemy.IsLarge() ? config_.waves.bigPentagon : config_.waves.pentagon;
    default:
        return config_.waves.tank;
    }
}

void SurvivorRunController::FinishWave()
{
    auto& player = *world_.resources.player_;
    // 落ちている欠片は、拾ったことにする（波の終わりに取りこぼさない）。
    AddExperience(pickups_.GetPendingValue());
    SurvivorWaveRecord record;
    record.wave = state_.stage + 1;
    record.points = state_.wavePoints;
    record.damage = player.GetSurvivorDamageTaken() - state_.waveDamageStart;
    record.capped = player.GetSurvivorDamageCapped() - state_.waveCappedStart;
    record.wound = player.GetSurvivorWound();
    record.hp = player.GetHp();
    record.maxHp = player.GetMaxHp();
    record.seconds = state_.elapsed;
    state_.waveRecords.push_back(record);
    // 更新の初めか演出の終わりなので、衝突処理の途中ではない。敵と弾を片付ける。
    // レベルアップの3択を開いていれば閉じる（選べる回数は残り、次の波の始めに開く）。
    heroLevelUpOpen_ = false;
    levelUpDelay_ = 0.0f;
    state_.cleared = true;
    pickups_.Clear();
    damageNumbers_.Clear();
    world_.resources.enemyManager_->ClearRunActors();
    world_.resources.bulletManager_->ClearAll();
    if (IsBossStage(config_, state_)) {
        world_.combatFlow->EnterResultState(true);
        return;
    }
    // ショップの並ぶ物は波ごとに引き直す（引き直しの値段も戻す）。
    shopRerolls_ = 0;
    RollShop();
    OpenRestRoom();
    world_.gameplayHud->ShowCallout("波 " + std::to_string(state_.stage + 1) + " をしのいだ", 1.4f);
}

SurvivorRunController::HeroScore SurvivorRunController::ComputeHeroScore() const
{
    // 進んだ波は、終えた波の数（ボスの波を倒せば、それも1つ）。生き延びた時間だけでは数えない（計画書 p4 の2章）。
    HeroScore score;
    score.waves = static_cast<int>(state_.waveRecords.size());
    score.points = state_.pointsEarned;
    score.boss = IsBossStage(config_, state_) && rival_.IsDefeated();
    score.total = static_cast<int>(std::lround(static_cast<float>(score.waves) * config_.waves.scorePerWave +
                                               static_cast<float>(score.points) * config_.waves.scorePerPoint +
                                               (score.boss ? config_.waves.scoreBoss : 0.0f)));
    return score;
}

bool SurvivorRunController::RepairHero()
{
    auto& player = *world_.resources.player_;
    if (state_.points < config_.health.repairCost || player.GetSurvivorWound() <= 0 && player.GetHp() >= player.GetMaxHp()) {
        return false;
    }
    state_.points -= config_.health.repairCost;
    player.ClearSurvivorWound();
    player.HealRunPlayer(config_.health.repairHeal);
    ++repairs_;
    repairSpent_ += config_.health.repairCost;
    world_.gameplayHud->ShowCallout("修理した", 0.8f);
    return true;
}

void SurvivorRunController::FinishRivalDefeat()
{
    const myEngine::Vector3 position = cinematic_.GetAnchor();
    pickups_.Drop(position, static_cast<uint32_t>((std::max)(0, config_.rival.exp)), random_);
    state_.expDropped += (std::max)(0, config_.rival.exp);
    // 倒れる自動確認は、宿敵を倒したところで結果を書いて終える（計画書 p12 の E2）。
    if (test_.mortalOn && test_.mode == AutoTest::Sector) {
        FinishMortalTest("boss", std::chrono::duration<double>(std::chrono::steady_clock::now() - test_.mortal.start).count());
        return;
    }
    // 機体の遊び方のボス：レベルポイントを入れて、出撃を終える（K3）。
    AddExperience((std::max)(0, config_.waves.boss));
    FinishWave();
}

} // namespace gameplay
