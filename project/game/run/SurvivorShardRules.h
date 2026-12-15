#pragma once
#include <array>

namespace survivor {

/// @brief 経験値の欠片の決まり（拾えるまでの間・くっついて育つ段・見た目の動き）。
struct ShardRules {
    /// @brief 出てから拾えるまでの秒。この間は吸い寄せも拾うのもしない（倒した瞬間にレベルが上がって驚かないように）。
    float pickupDelay = 0.4f;
    /// @brief 止まっている欠片同士が、この距離まで近いとくっつく。mergeInterval 秒ごとに調べる。0 でくっつかない。
    float mergeRadius = 1.4f;
    float mergeInterval = 0.1f;
    /// @brief 止まっている欠片は、gatherRadius の中のいちばん近い欠片へ、gatherSpeed（1秒の距離）でゆっくり寄っていく。0 で寄らない。
    float gatherRadius = 4.5f;
    float gatherSpeed = 1.5f;
    /// @brief 段（白→緑→青→紫→金→虹）が上がる数：落ちた欠片がいくつくっつくと、緑・青・紫・金・虹になるか。
    /// 1段ごとに倍にすると、同じ段の2つがくっついたときに次の段になる。
    std::array<int, 5> tierShards{2, 4, 8, 16, 32};
    /// @brief 1段ごとの経験値の上乗せ（0.02 で、虹の欠片は +10%）。
    float tierBonus = 0.02f;
    /// @brief 吸い寄せの曲がりやすさ。大きいほど、まっすぐ自機へ向かう（小さいと自機のまわりを回りやすい）。
    float steer = 14.0f;
    /// @brief 形：偽なら光る枠の「E」（紫から上は「E+」）、真なら六角形の枠に「EXP」。
    bool hexagon = false;
    /// @brief 大きさ（倍）、上下に揺れる幅（ワールド単位）と速さ（1秒の角度）、大きさの脈打ち（割合）、虹の流れる速さ（1秒に何周）。
    float size = 1.0f;
    float bob = 0.08f;
    float bobSpeed = 3.2f;
    float pulse = 0.06f;
    float rainbowSpeed = 0.6f;
};

} // namespace survivor
