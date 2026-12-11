#include "game/run/session/SurvivorStageFlow.h"
#include "game/run/session/SurvivorHealPickups.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorLevelUp.h"
#include "game/run/session/SurvivorPickups.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunHud.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorWaveShop.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>

namespace gameplay {

void SurvivorStageFlow::ApplySettings(int stage)
{
    run_.state.stage = (std::clamp)(stage, 0, StageCount(run_.config) - 1);
    // 波は seconds 秒で終わり、ボスの波は bossDelay 秒でボスが出る。
    const bool boss = IsBossStage(run_.config, run_.state);
    run_.config.exitOpenSeconds = boss ? run_.config.waves.bossDelay : run_.config.waves.seconds;
    run_.config.rival.enabled = boss;
}

void SurvivorStageFlow::AddExperience(int amount)
{
    // タイトルの後ろの見本では、レベルを上げない（選ぶ画面が開くため）。
    if (amount <= 0 || run_.world.titleDemoController->IsTitleDemo()) {
        return;
    }
    SurvivorRunState& state = run_.state;
    state.expCollected += amount;
    // 欠片は、そのままショップのレベルポイントにもなる。
    state.points += amount;
    state.wavePoints += amount;
    state.pointsEarned += amount;
    if (!run_.config.heroes.levelUps || state.level >= run_.config.maxLevel) {
        return;
    }
    // 学習装置：レベルの経験値だけ増える（ポイントは増えない）。端数は次へ持ち越す。
    const float gain = static_cast<float>(amount) * run_.hero.PerkScale(survivor::PerkStat::ExpGain) + state.expRemainder;
    const int whole = static_cast<int>(gain);
    state.expRemainder = gain - static_cast<float>(whole);
    state.expBonus += whole - amount;
    state.exp += whole;
    int gained = 0;
    while (state.level < run_.config.maxLevel && state.exp >= run_.config.ExpToNextLevel(state.level)) {
        state.exp -= run_.config.ExpToNextLevel(state.level);
        ++state.level;
        ++gained;
        state.levelTimes.push_back(state.elapsed);
    }
    if (gained == 0) {
        return;
    }
    if (!run_.levelUp.UsesEffect()) {
        run_.world.gameplayHud->ShowCallout("レベル " + std::to_string(state.level), 0.8f);
    }
    run_.levelUp.Add(gained);
}

void SurvivorStageFlow::RecordWave()
{
    const auto& player = *run_.world.resources.player_;
    const SurvivorRunState& state = run_.state;
    SurvivorWaveRecord record;
    record.wave = state.stage + 1;
    record.points = state.wavePoints;
    record.damage = player.GetVitality().GetRecords().damageTaken - state.waveDamageStart;
    record.capped = player.GetVitality().GetRecords().capped - state.waveCappedStart;
    record.wound = player.GetVitality().GetWound();
    record.hp = player.GetHp();
    record.maxHp = player.GetMaxHp();
    record.seconds = state.elapsed;
    run_.state.waveRecords.push_back(record);
}

void SurvivorStageFlow::ClearField()
{
    run_.pickups.Clear();
    run_.hud.ClearDamageNumbers();
    run_.world.resources.enemyManager_->ClearRunActors();
    run_.world.resources.bulletManager_->ClearAll();
}

void SurvivorStageFlow::FinishWave()
{
    // 落ちている欠片は、拾ったことにする（波の終わりに取りこぼさない）。
    AddExperience(run_.pickups.GetPendingValue());
    RecordWave();
    // 強化の画面を開いていれば閉じる（選べる回数は残り、次の波の始めに開く）。
    // 更新の初めか演出の終わりに呼ばれ、衝突処理の途中ではないので、敵と弾をここで片付けてよい。
    run_.levelUp.Interrupt();
    run_.state.cleared = true;
    ClearField();
    if (IsBossStage(run_.config, run_.state)) {
        run_.world.combatFlow->EnterResultState(true);
        return;
    }
    run_.shop.Open();
    run_.world.gameplayHud->ShowCallout("波 " + std::to_string(run_.state.stage + 1) + " をしのいだ", 1.4f);
}

void SurvivorStageFlow::StartNext()
{
    if (IsBossStage(run_.config, run_.state)) {
        return;
    }
    run_.shop.Close();
    ApplySettings(run_.state.stage + 1);
    // Q のゲージと組み立ては、そのまま持ち越す。
    run_.state.elapsed = 0.0f;
    run_.state.cleared = false;
    run_.rival.Reset();
    run_.spawner.StartStage();
    run_.heals.Clear();
    ClearField();
    // 部屋の真ん中から始める。HP は、入れ直しで満タンになる前の値へ戻す。
    auto& player = *run_.world.resources.player_;
    const int hpBefore = player.GetHp();
    player.ResetRunRoomState(survivorrun::kPlayerStart);
    player.GetVitality().Spend(player.GetHp() - hpBefore);
    run_.state.wavePoints = 0;
    run_.state.waveDamageStart = player.GetVitality().GetRecords().damageTaken;
    run_.state.waveCappedStart = player.GetVitality().GetRecords().capped;
    auto& camera = *run_.world.resources.camera;
    camera.SetTranslate({survivorrun::kPlayerStart.x, survivorrun::kPlayerStart.y, camera.GetTranslate().z});
    camera.Update();
    run_.hero.EquipPrimary(false);
    player.SetSurvivorMoveScale(1.0f);
    run_.world.gameplayHud->ShowCallout(IsBossStage(run_.config, run_.state) ? "ボスの波" : "波 " + std::to_string(run_.state.stage + 1),
                                        1.6f);
    run_.levelUp.OpenIfPending();
}

void SurvivorStageFlow::Leave()
{
    run_.shop.Close();
    run_.world.combatFlow->EnterResultState(true);
}

void SurvivorStageFlow::DropRivalExperience(const myEngine::Vector3& position)
{
    const int value = (std::max)(0, run_.config.rival.exp);
    run_.pickups.Drop(position, static_cast<uint32_t>(value), run_.random);
    run_.state.expDropped += value;
}

void SurvivorStageFlow::FinishRival()
{
    AddExperience((std::max)(0, run_.config.waves.boss));
    FinishWave();
}

} // namespace gameplay
