#pragma once
#include "game/run/autotest/SurvivorAutoTest.h"
#include <nlohmann/json.hpp>

namespace gameplay {
/// @brief 自動確認：部屋の四隅を回って、カメラの動きと照準のずれを見て、画面を保存する（MYENGINE_SURVIVOR_AUTOTEST=tour）。
class SurvivorTourTest final : public SurvivorAutoTest {
public:
    using SurvivorAutoTest::SurvivorAutoTest;
    void Update(float dt) override;

    bool ReplacesRun() const override
    {
        return true;
    }

    bool StartsAtBase() const override
    {
        return false;
    }

private:
    /// @brief 自機の近くの点を画面へ写し、照準と同じ方法で平面へ戻したときのずれ（ワールド単位）。
    float MeasureAimRoundTripError() const;
    void WriteResult();

    float time_ = 0.0f;
    /// @brief 今の地点へ向かい始めてから（着いたら、着いてから）の秒。
    float legTime_ = 0.0f;
    size_t waypoint_ = 0;
    bool settling_ = false;
    bool captureQueued_ = false;
    nlohmann::json log_ = nlohmann::json::array();
};
} // namespace gameplay
