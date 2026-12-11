#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/session/GameWorld.h"
#include <chrono>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <vector>

namespace gameplay {
class SurvivorHero;
class SurvivorRival;
class SurvivorSpawner;
class SurvivorWaveShop;
struct SurvivorTestOptions;

/// @brief 遊んだ記録：fps・熱・画面のゆれを数え、終わったら、人が遊んだ1回の記録と、開発用のくわしい記録をファイルに書く。
class SurvivorRunRecorder {
public:
    SurvivorRunRecorder(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state,
                        const SurvivorTestOptions& options, const SurvivorHero& hero, const SurvivorRival& rival,
                        const SurvivorSpawner& spawner, const SurvivorWaveShop& shop)
        : world_(world), config_(config), state_(state), options_(options), hero_(hero), rival_(rival), spawner_(spawner), shop_(shop)
    {
    }

    /// @brief fps を数え始める。
    void Start();
    /// @brief 実時間で5秒ごとに fps を控える。
    void SampleFps();
    /// @brief 主砲の熱が高い秒を数える。dt は区画の時間。
    void CountHeat(float dt);
    /// @brief 画面のゆれを数える。dt は止めたり遅くしたりしない時間。
    void CountShake(float dt);

    void ResetShake()
    {
        shake_ = {};
    }

    /// @brief ここから当たった回数を数え直す（はじめての説明の後）。
    void RestartHits();

    /// @brief 一番新しい fps。まだなら0。
    float GetLastFps() const
    {
        return fpsSamples_.empty() ? 0.0f : fpsSamples_.back();
    }

    /// @brief 今の組み立て（主武器の段・副武器・パーク・専用スキル・主武器の札が出た回数）。
    nlohmann::json BuildRecord() const;
    /// @brief 画面のゆれ：始まった・強まった回数、そのときの強さ（設定の「画面のゆれ」を掛けた後）、ゆれていた割合。
    nlohmann::json ShakeRecord() const;

    /// @brief 人が遊んだ1回を save/playlog.jsonl に1行足す。1回の出撃で1度だけ。
    /// @param outcome dead・clear・quit。
    void AppendPlayLog(const std::string& outcome);
    /// @brief くわしい記録を generated/tank_survivor/runs/ に書く（開発用の構成だけ）。
    void WriteRunLog(const SurvivorScore& score) const;

private:
    /// @brief 記録を書く場所。書かない回（画面の出入りの確認・隠した窓）なら空。
    static std::string PlayLogPath();
    std::string RunLogName() const;
    nlohmann::json HeroRecord(const SurvivorScore& score) const;

    struct Shake {
        float previousTimer = 0.0f;
        uint32_t count = 0;
        uint32_t strong = 0;
        double powerSum = 0.0;
        float powerMax = 0.0f;
        float activeSeconds = 0.0f;
        float seconds = 0.0f;
    };

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    const SurvivorTestOptions& options_;
    const SurvivorHero& hero_;
    const SurvivorRival& rival_;
    const SurvivorSpawner& spawner_;
    const SurvivorWaveShop& shop_;
    std::chrono::steady_clock::time_point fpsClock_{};
    uint64_t fpsFrames_ = 0;
    std::vector<float> fpsSamples_;
    float heatHighSeconds_ = 0.0f;
    Shake shake_;
    bool playLogWritten_ = false;
    uint32_t hitsBase_ = 0;
};
} // namespace gameplay
