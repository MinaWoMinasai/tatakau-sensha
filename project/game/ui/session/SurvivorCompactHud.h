#pragma once
#include "game/ui/session/NeonMenuKit.h"

namespace gameplay {
/// @brief 無限の場の、文字を減らした HUD（計画書 p9 の H4、p11 の R4）。自機の下に HP・経験値の管の線と Q の輪、上の真ん中に残り時間とボスの印を出す。
class SurvivorCompactHud {
public:
    struct State {
        /// @brief 自機の画面の位置（論理座標 1280×720）。
        myEngine::Vector2 anchor{};
        float hpRatio = 1.0f;
        /// @brief 治すまで戻らない分（最大HPに対する割合）。バーの右端から灰色で出す。
        float woundRatio = 0.0f;
        float expRatio = 0.0f;
        int level = 1;
        /// @brief Q のゲージ（負なら出さない）。
        float ultimateRatio = -1.0f;
        /// @brief Q の輪を目立たせる（チュートリアルで、どれが必殺技のゲージかを指す。計画書 p12 の U2）。
        bool highlightUltimate = false;
        /// @brief 残りの秒（負なら出さない）。
        float secondsLeft = -1.0f;
        /// @brief ボスの HP（負ならボスはいない）。いる間は残り時間の代わりに出す。
        float bossRatio = -1.0f;
        /// @brief 大きさの倍率と、自機からバーまでの縦の間（論理座標）。
        float scale = 1.0f;
        float offset = 52.0f;
        /// @brief 経験値のバーを画面の上の端いっぱいに出す（自機の下には HP だけ）。
        bool topExpBar = false;
        /// @brief レベルが上がったとき、上のバーに虹色を流す。
        bool levelUpRainbow = false;
    };

    void Initialize();
    /// @brief 板の位置と色を決める。更新の段階で呼ぶ。
    void Update(float dt, const State& state);
    void Draw();

private:
    /// @brief 画面の上の端の経験値のバーと、右のレベルの数字。レベルが上がった直後は虹色に流れる。
    void QueueTopExpBar(int level);

    NeonMenuKit kit_;
    float time_ = 0.0f;
    float shownExp_ = 0.0f;
    float gainFlash_ = 0.0f;
    float levelFlash_ = 0.0f;
    /// @brief レベルが上がってから、上のバーが虹色に流れる残りの秒。
    float rainbow_ = 0.0f;
    float lastExp_ = -1.0f;
    int lastLevel_ = -1;
    /// @brief HP が減った直後に、HP の管が白く光って小刻みに揺れる残りの秒。
    float hurtFlash_ = 0.0f;
    float lastHp_ = -1.0f;
};
} // namespace gameplay
