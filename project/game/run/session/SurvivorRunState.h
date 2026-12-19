#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include <cmath>
#include <cstdint>
#include <vector>

namespace gameplay {
/// @brief 終えた波1つの記録：稼いだポイント・通った被弾・傷・終わりの HP。
struct SurvivorWaveRecord {
    int wave = 0;
    int points = 0;
    uint64_t damage = 0;
    uint64_t capped = 0;
    int wound = 0;
    int hp = 0;
    int maxHp = 0;
    float seconds = 0.0f;
};

/// @brief 1回の出撃の進み具合。書くのは進行の側（SurvivorRunController と、ポイントを使うショップ）で、湧き方・画面・記録は読むだけ。
struct SurvivorRunState {
    /// @brief 区画の時計（秒）。選ぶ画面と説明の間は進まない。
    float elapsed = 0.0f;
    /// @brief 出撃で戦っていた秒（波の間の画面は数えない）。
    float runSeconds = 0.0f;
    /// @brief 今のステージ（0 から。最後がボスのステージ）。
    int stage = 0;
    bool cleared = false;

    // レベルと経験値。remainder は学習装置の端数、bonus は学習装置で増えた分の合計（記録用）。
    int level = 1;
    int exp = 0;
    float expRemainder = 0.0f;
    int expBonus = 0;
    int expDropped = 0;
    int expCollected = 0;
    /// @brief レベルが上がった区画の時刻（秒）。
    std::vector<float> levelTimes;

    // レベルポイント：今持っている分、今の波で稼いだ分、出撃で稼いだ合計（使った分も含む。スコアに使う）。
    int points = 0;
    int wavePoints = 0;
    int pointsEarned = 0;

    /// @brief 与えたダメージの合計。
    uint64_t damageDealt = 0;
    std::vector<SurvivorWaveRecord> waveRecords;
    // 今の波の始めの、受けたダメージと上限で減らしたダメージの合計。
    uint64_t waveDamageStart = 0;
    uint64_t waveCappedStart = 0;
};

/// @brief ステージ（波）の数。波 count 回のあと、ボスの波が1つ。
inline int StageCount(const survivor::SpawnConfig& config)
{
    return config.waves.count + 1;
}

/// @brief 今がボスのステージか。
inline bool IsBossStage(const survivor::SpawnConfig& config, const SurvivorRunState& state)
{
    return state.stage == StageCount(config) - 1;
}

/// @brief 出撃のスコア：進んだ波・稼いだポイント・ボスと、その合計。
struct SurvivorScore {
    int waves = 0;
    int points = 0;
    bool boss = false;
    int total = 0;
};

/// @brief 今までの進み具合からスコアを出す。進んだ波は、終えた波の数（ボスの波を倒せば、それも1つ）。
inline SurvivorScore ComputeScore(const survivor::SpawnConfig& config, const SurvivorRunState& state, bool rivalDefeated)
{
    SurvivorScore score;
    score.waves = static_cast<int>(state.waveRecords.size());
    score.points = state.pointsEarned;
    score.boss = IsBossStage(config, state) && rivalDefeated;
    score.total = static_cast<int>(std::lround(static_cast<float>(score.waves) * config.waves.scorePerWave +
                                               static_cast<float>(score.points) * config.waves.scorePerPoint + (score.boss ? config.waves.scoreBoss : 0.0f)));
    return score;
}
} // namespace gameplay
