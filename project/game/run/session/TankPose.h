#pragma once
#include "Struct.h"

namespace gameplay {
/// @brief 履帯戦車の絵の、車体の向き・左右の履帯の流れ・ならした速さ。自機と宿敵で1つずつ持つ。
class TankPose {
public:
    /// @brief 入力の向きへ車体を回す（自機）。入力が無いときは回さず、履帯も流さない（敵や反動で押された向きには回らない）。
    /// @param turnRate 車体が向きに追いつく速さ（大きいほど速い）。
    /// @param flow 進んだ距離に対する、履帯の流れの倍率。
    void AdvanceByInput(float dt, const myEngine::Vector3& position, bool driving, const myEngine::Vector3& input, float turnRate, float flow);
    /// @brief 動いた向きへ車体を回す（宿敵）。止まっている間は回さない。
    void AdvanceByMotion(float dt, const myEngine::Vector3& position, float turnRate, float flow);
    /// @brief 次に進めるとき、その位置から始める（戦車の絵を描いていない間に呼ぶ）。
    void Restart()
    {
        ready_ = false;
    }

    float HullAngle() const
    {
        return hullAngle_;
    }
    float TreadLeft() const
    {
        return treadLeft_;
    }
    float TreadRight() const
    {
        return treadRight_;
    }
    float Speed() const
    {
        return speed_;
    }

private:
    /// @brief 前の更新から動いた量を返し、今の位置を控える。出た直後や瞬間移動は、動いたことにしない（偽を返す）。
    bool Moved(const myEngine::Vector3& position, myEngine::Vector3& moved);
    void SmoothSpeed(float dt, float speed);
    /// @brief 車体を heading へ近づけ、回った角度を返す。
    float TurnToward(float dt, float heading, float turnRate);
    /// @brief 前へ進んだ分と、その場で回った分（左右が逆に流れる）だけ履帯を流す。
    void RollTreads(float forward, float turned, float flow);

    myEngine::Vector3 lastPosition_{};
    bool ready_ = false;
    float hullAngle_ = -myEngine::kHalfPi;
    float treadLeft_ = 0.0f;
    float treadRight_ = 0.0f;
    float speed_ = 0.0f;
};
} // namespace gameplay
