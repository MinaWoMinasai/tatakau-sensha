#pragma once
#include "game/ui/session/NeonMenuKit.h"

namespace gameplay {
/// @brief 演出の上に重ねる光る絵（宿敵の登場の警告・名前、撃破の閃光と名前）。
/// @details 登場：黒い帯の中を赤い警告のしま模様が流れ、真ん中に WARNING が点滅し、名前が1文字ずつ現れる。
/// 撃破：画面が一瞬白く光り、金色の名前が1文字ずつ現れる。どちらも帯の内側の縁に光る線を引く。
class SurvivorCinematicOverlay {
public:
    enum class Scene {
        None,
        RivalIntro,
        RivalDefeat
    };

    /// @brief 文字の画像を先に作っておく（遊んでいる途中で止まらないように）。
    void Initialize();
    /// @brief 絵を積む。time はその演出に入ってからの秒、bar は黒い帯の高さ（論理座標）、alpha は全体の濃さ。
    void Update(Scene scene, float time, float bar, float alpha);
    void Draw();

private:
    void QueueBarEdges(float bar, const myEngine::Vector4& color, float glow);
    void QueueStripes(float bar, float time);
    void QueueWarning(float time);
    /// @brief 文字を1つずつ、ずらして出す。start はその演出の何秒目から出し始めるか。
    void QueueName(const char* const* letters, size_t count, float time, float start, float y, const myEngine::Vector4& color);
    void QueueFlash(float time);

    NeonMenuKit kit_;
    bool active_ = false;
};
} // namespace gameplay
