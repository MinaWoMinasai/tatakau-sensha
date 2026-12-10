#include "game/run/session/TankPose.h"
#include "Calculation.h"
#include <cmath>

namespace gameplay {

namespace {
constexpr float kTwoPi = 6.2831853f;
/// @brief 1回の更新でこれ以上離れたら、瞬間移動とみなす（ワールド単位）。
constexpr float kWarpDistance = 2.0f;
/// @brief 車体の中心から履帯までの幅。その場で回ったときに履帯が流れる量になる。
constexpr float kTreadSide = 0.78f;
/// @brief 履帯の流れを巻き戻す長さ（大きくなりすぎると、絵の模様がぶれるため）。
constexpr float kTreadWrap = 1900.0f;
/// @brief 動いた向きで回す戦車が、動いているとみなす速さ（毎秒）。
constexpr float kMovingSpeed = 0.3f;

float Forward(const myEngine::Vector3& moved, float angle)
{
    return moved.x * std::cos(angle) + moved.y * std::sin(angle);
}
} // namespace

void TankPose::AdvanceByInput(float dt, const myEngine::Vector3& position, bool driving, const myEngine::Vector3& input, float turnRate, float flow)
{
    myEngine::Vector3 moved{};
    if (dt <= 0.0f || !Moved(position, moved)) {
        return;
    }
    SmoothSpeed(dt, driving ? std::sqrt(moved.x * moved.x + moved.y * moved.y) / dt : 0.0f);
    const float turned = driving ? TurnToward(dt, std::atan2(input.y, input.x), turnRate) : 0.0f;
    RollTreads(driving ? Forward(moved, hullAngle_) : 0.0f, turned, flow);
}

void TankPose::AdvanceByMotion(float dt, const myEngine::Vector3& position, float turnRate, float flow)
{
    myEngine::Vector3 moved{};
    if (dt <= 0.0f || !Moved(position, moved)) {
        return;
    }
    const float speed = std::sqrt(moved.x * moved.x + moved.y * moved.y) / dt;
    SmoothSpeed(dt, speed);
    const float turned = speed > kMovingSpeed ? TurnToward(dt, std::atan2(moved.y, moved.x), turnRate) : 0.0f;
    RollTreads(Forward(moved, hullAngle_), turned, flow);
}

bool TankPose::Moved(const myEngine::Vector3& position, myEngine::Vector3& moved)
{
    moved = position - lastPosition_;
    const bool continues = ready_ && std::sqrt(moved.x * moved.x + moved.y * moved.y) < kWarpDistance;
    lastPosition_ = position;
    ready_ = true;
    return continues;
}

void TankPose::SmoothSpeed(float dt, float speed)
{
    speed_ += (speed - speed_) * (1.0f - std::exp(-dt * 14.0f));
}

float TankPose::TurnToward(float dt, float heading, float turnRate)
{
    const float turned = std::remainder(heading - hullAngle_, kTwoPi) * (1.0f - std::exp(-dt * turnRate));
    hullAngle_ = std::remainder(hullAngle_ + turned, kTwoPi);
    return turned;
}

void TankPose::RollTreads(float forward, float turned, float flow)
{
    treadLeft_ = std::fmod(treadLeft_ + (forward - turned * kTreadSide) * flow, kTreadWrap);
    treadRight_ = std::fmod(treadRight_ + (forward + turned * kTreadSide) * flow, kTreadWrap);
}

} // namespace gameplay
