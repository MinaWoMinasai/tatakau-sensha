#pragma once
#include "MathTypes.h"

class Player;

namespace expenemy {
/// @brief 図形が自機へ寄る動き。加速・最高速度・突進・左右の揺れを持ち、速度を変える。
class Chase {
public:
    /// @brief 寄る強さを決める。加速度と最高速度はワールド単位/秒。0以下で寄らない（既定）。
    void Set(float acceleration, float maxSpeed)
    {
        acceleration_ = acceleration;
        maxSpeed_ = maxSpeed;
    }

    /// @brief 寄る向きを、自機ではなく決まった向き direction に固定する（速さの確認用）。
    void SetFixedDirection(const myEngine::Vector3& direction)
    {
        direction_ = direction;
        fixedDirection_ = true;
    }

    /// @brief 突進を足す。interval 秒ごとに、windup 秒ほぼ止まって溜め、duration 秒だけ最高速度 speed で迫る。
    /// @param phase 周期の始まりをずらす秒（群れが一斉に突進しないように）。
    void SetLunge(float interval, float windup, float duration, float speed, float phase)
    {
        lungeInterval_ = interval;
        lungeWindup_ = windup;
        lungeDuration_ = duration;
        lungeSpeed_ = speed;
        lungeTimer_ = phase;
    }

    /// @brief 向きを左右へ揺らす。strength は横の強さ（前への強さに対する割合）、frequency は1秒あたりのラジアン。
    void SetWobble(float strength, float frequency, float phase)
    {
        wobbleStrength_ = strength;
        wobbleFrequency_ = frequency;
        wobbleTime_ = phase;
    }

    bool IsActive() const
    {
        return acceleration_ > 0.0f;
    }

    /// @brief position にいる図形の速度を、自機の方向へ加速して最高速度で頭打ちにする。
    /// @param velocity 60FPSの1ステップあたりの変位。
    void Steer(myEngine::Vector3& velocity, const myEngine::Vector3& position, const Player& player, float deltaTime);

private:
    float acceleration_ = 0.0f;
    float maxSpeed_ = 0.0f;
    myEngine::Vector3 direction_{};
    bool fixedDirection_ = false;
    float wobbleStrength_ = 0.0f;
    float wobbleFrequency_ = 0.0f;
    float wobbleTime_ = 0.0f;
    // interval が0なら突進しない（既定）。
    float lungeInterval_ = 0.0f;
    float lungeWindup_ = 0.0f;
    float lungeDuration_ = 0.0f;
    float lungeSpeed_ = 0.0f;
    float lungeTimer_ = 0.0f;
};
} // namespace expenemy
