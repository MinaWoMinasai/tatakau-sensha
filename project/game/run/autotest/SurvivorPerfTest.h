#pragma once
#include "game/run/autotest/SurvivorAutoTest.h"
#include <array>
#include <nlohmann/json.hpp>

namespace gameplay {
/// @brief 自動確認：敵を約200体に保ち、散らばった場面と群がった場面の fps を perf.json に書く（MYENGINE_SURVIVOR_AUTOTEST=perf）。
class SurvivorPerfTest final : public SurvivorAutoTest {
public:
    explicit SurvivorPerfTest(SurvivorRunParts& run);
    void Update(float dt) override;

    bool StartsAtBase() const override
    {
        return false;
    }

private:
    /// @brief 1つの場面の、1秒ごとの fps・敵の数・画面の中の敵の数の合計。
    struct Phase {
        int samples = 0;
        double fpsSum = 0.0;
        double fpsMin = 1.0e9;
        double aliveSum = 0.0;
        double onScreenSum = 0.0;
    };

    /// @brief 画面の外の図形を、画面の中へ移す。
    void CrowdEnemies();
    /// @brief 1秒ぶんの fps と敵の数を足す。
    void Sample();
    void CaptureScenes();
    void WriteResult();

    float time_ = 0.0f;
    float nextSample_ = 1.0f;
    bool crowded_ = false;
    size_t captured_ = 0;
    std::array<Phase, 2> phases_{};
    nlohmann::json log_ = nlohmann::json::array();
    SurvivorFpsMeter fps_;
};
} // namespace gameplay
