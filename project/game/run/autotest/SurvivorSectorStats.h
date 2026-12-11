#pragma once
#include "game/run/autotest/SurvivorAutoTest.h"
#include <array>
#include <nlohmann/json.hpp>
#include <unordered_map>
#include <vector>

namespace gameplay {
/// @brief 区画を通す自動確認で測る値：速さ・熱・誘導・弾の固有の能力・敵の数と、10秒ごとの様子。
class SurvivorSectorStats {
public:
    explicit SurvivorSectorStats(SurvivorRunParts& run);
    /// @param time 確認を始めてからの秒（拠点・ショップの間は進まない）。
    /// @param goalDistance ボットの目標までの距離（遠いときだけ、自機の速さを測る）。
    void Update(float dt, float time, float goalDistance);
    /// @brief 測った値を、結果に足す。
    void AddTo(nlohmann::json& root) const;

private:
    void MeasurePlayer(float dt, float time, float goalDistance);
    /// @brief 図形の速さ（寄ってくる四角・三角・五角）。
    void MeasureShapes(float dt);
    /// @brief 誘導の武器を構えている間、自機の弾の向きが飛んでいる途中で変わった回数を数える。
    void CountHomingTurns();
    /// @brief 弾の集計は区画を出るときに消えるので、毎回控える。
    void KeepBulletStats();
    void Sample(float time);

    SurvivorRunParts& run_;
    SurvivorFpsMeter fps_;
    float nextSample_ = 0.0f;
    nlohmann::json samples_ = nlohmann::json::array();
    uint32_t sampleShots_ = 0;
    int maxAliveAfterTwoMinutes_ = 0;
    int maxChasers_ = 0;
    float maxHeat_ = 0.0f;
    // 動いた距離と秒（平均の速さを出す）。
    float moveDistance_ = 0.0f;
    float moveSeconds_ = 0.0f;
    myEngine::Vector3 lastPosition_{};
    // 図形の種類ごと（四角・三角・五角）と自機の、毎フレームの速さ。
    std::unordered_map<uint64_t, myEngine::Vector3> enemyLast_;
    std::array<std::vector<float>, 3> shapeSpeeds_;
    std::vector<float> playerSpeeds_;
    uint64_t chainHits_ = 0;
    std::unordered_map<uint64_t, myEngine::Vector3> homingDirections_;
    int homingTurns_ = 0;
    // 撃破バーストの発動・再発動。
    uint64_t burstTriggers_ = 0;
    uint64_t burstRepeats_ = 0;
};
} // namespace gameplay
