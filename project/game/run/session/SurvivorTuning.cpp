#include "game/run/session/SurvivorTuning.h"
#include "Calculation.h"
#include "game/editor/SurvivorHeroTable.h"
#include "game/editor/SurvivorTuningPanel.h"
#include "game/run/session/SurvivorLevelUp.h"
#include "game/run/session/SurvivorRunRecorder.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>

namespace gameplay {

void SurvivorTuning::RememberFileValues()
{
    fileExitOpenSeconds_ = config_.exitOpenSeconds;
    fileRivalEnabled_ = config_.rival.enabled;
    fileHeroStart_ = config_.heroes.start;
}

survivor::SpawnConfig SurvivorTuning::ConfigForSaving() const
{
    survivor::SpawnConfig saving = config_;
    saving.exitOpenSeconds = fileExitOpenSeconds_;
    saving.rival.enabled = fileRivalEnabled_;
    saving.heroes.start = fileHeroStart_;
    return saving;
}

void SurvivorTuning::Update(bool keyEnabled)
{
#if defined(USE_IMGUI)
    const auto toggle = [this, keyEnabled](uint8_t key, bool& open) {
        if (keyEnabled && world_.resources.input_->IsKeyTriggered(key)) {
            open = !open;
            status_.clear();
        }
    };
    toggle(DIK_F2, panelOpen_);
    toggle(DIK_F3, heroTableOpen_);
    if (heroTableOpen_) {
        Apply(survivor::DrawHeroTable(config_, heroTableOpen_, status_));
    }
    if (panelOpen_) {
        Apply(survivor::DrawTuningPanel(config_, panelOpen_, pauseWhileOpen_, status_, TakeSnapshot()));
    }
#else
    (void)keyEnabled;
#endif
}

survivor::TuningSnapshot SurvivorTuning::TakeSnapshot() const
{
    const PlayerHeat& heat = world_.resources.player_->GetWeapons().GetHeat();
    survivor::TuningSnapshot snapshot;
    snapshot.elapsed = state_.elapsed;
    snapshot.level = state_.level;
    snapshot.exp = state_.exp;
    snapshot.alive = spawner_.CountAlive().total;
    snapshot.fps = recorder_.GetLastFps();
    snapshot.heat = heat.GetHeat();
    snapshot.heatMax = heat.GetMaxHeat();
    snapshot.overheats = heat.GetOverheatCount();
    if (config_.growth.enabled) {
        const auto growth = spawner_.CurrentGrowth();
        snapshot.growthInterval = growth.interval;
        snapshot.growthCount = growth.count;
        snapshot.growthMaxAlive = growth.maxAlive;
    }
    snapshot.enemyHpScale = spawner_.EnemyHpScale();
    snapshot.enemySpeedScale = spawner_.EnemySpeedScale();
    snapshot.configPath = survivorrun::ConfigPath();
    snapshot.levelUps = static_cast<int>(levelUp_.GetLog().size());
    snapshot.pendingLevelUps = levelUp_.GetPending();
    snapshot.moveSpeed = myEngine::Length(spawner_.GetPlayerVelocity());
    snapshot.spawnSectors = spawner_.GetStats().sectors;
    return snapshot;
}

bool SurvivorTuning::Reload()
{
    survivor::SpawnConfig loaded;
    std::string error;
    if (!survivor::LoadSpawnConfig(survivorrun::ConfigPath(), loaded, error)) {
        status_ = error;
        return false;
    }
    config_ = loaded;
    RememberFileValues();
    status_ = "再読込しました";
    return true;
}

void SurvivorTuning::Apply(const survivor::TuningPanelResult& result)
{
    const bool reloaded = result.reloadRequested && Reload();
    if (result.timelineChanged || reloaded) {
        // 時間割を並べ直し、今の時刻より前の出来事は済んだことにする。
        using TimelineEvent = survivor::SpawnConfig::TimelineEvent;
        std::stable_sort(config_.timeline.begin(), config_.timeline.end(), [](const TimelineEvent& a, const TimelineEvent& b) {
            return a.at < b.at;
        });
        spawner_.SyncTimeline();
    }
    if (result.changed || reloaded) {
        numbersChanged_();
    }
    if (result.changed) {
        status_ = "変更あり（未保存）";
    }
    if (result.saveRequested) {
        std::string error;
        status_ = survivor::SaveSpawnConfig(survivorrun::ConfigPath(), ConfigForSaving(), error) ? std::string("保存しました") : error;
    }
}

} // namespace gameplay
