#pragma once
#include "game/run/autotest/SurvivorAutoTest.h"
#include <array>
#include <nlohmann/json.hpp>

namespace gameplay {
/// @brief 速さの確認（MYENGINE_SURVIVOR_SPEED_TEST=1、auto なら20秒で書き出して終わる）。ふつうの湧き方・時間割・ボスを止め、
/// 四角・三角・五角を横に並べて同時に右へ走らせる（寄ってくる動きと同じ加速・最高速度で、向きだけ右）。
/// 1秒ごとに、それぞれと自機が動いた距離を画面に出し、speed_test.json にも書く。自機は人が動かしても、自動確認で走らせてもよい。
class SurvivorSpeedTest final : public SurvivorAutoTest {
public:
    using SurvivorAutoTest::SurvivorAutoTest;
    void Update(float dt) override;
    /// @brief 自動確認のとき、自機を左右へ全力で走らせる。
    void DrivePlayer();

private:
    static constexpr size_t kShapes = 3;
    /// @brief 走る物：図形3つと自機。
    static constexpr size_t kRunners = kShapes + 1;

    ExpEnemy* Find(uint64_t id) const;
    /// @brief 3体そろっていない（倒した）か、一番前が走り終わった。
    bool NeedsRestart() const;
    /// @brief 左から並べ直す。
    void Restart();
    /// @brief 前の更新から動いた距離を足す。
    void CountMoves();
    /// @brief 1秒ぶんの速さを、画面とファイルに出す。
    void Report();

    std::array<uint64_t, kShapes> ids_{};
    std::array<myEngine::Vector3, kRunners> last_{};
    std::array<float, kRunners> moved_{};
    float timer_ = 0.0f;
    float clock_ = 0.0f;
    float startX_ = 0.0f;
    int races_ = 0;
    bool runningLeft_ = false;
    nlohmann::json log_ = nlohmann::json::array();
};
} // namespace gameplay
