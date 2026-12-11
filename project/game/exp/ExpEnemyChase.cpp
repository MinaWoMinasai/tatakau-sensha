#include "game/exp/ExpEnemyChase.h"
#include "Calculation.h"
#include "FixedTimestep.h"
#include "Player.h"
#include <cmath>

namespace expenemy {
namespace {
constexpr float kLungeAccelerationScale = 6.0f;
constexpr float kLungeWindupSpeed = 0.4f;
constexpr float kFixedDirectionDistance = 10.0f;
} // namespace

void Chase::Steer(myEngine::Vector3& velocity, const myEngine::Vector3& position, const Player& player, float deltaTime)
{
    myEngine::Vector3 toPlayer = fixedDirection_ ? direction_ * kFixedDirectionDistance : player.GetWorldPosition() - position;
    toPlayer.z = 0.0f;
    const float distance = myEngine::Length(toPlayer);
    float acceleration = acceleration_;
    float maxSpeed = maxSpeed_;
    // 突進：周期の終わりの windup 秒は溜め（ほぼ止まる）、最後の duration 秒は速く迫る。
    if (lungeInterval_ > 0.0f) {
        lungeTimer_ += deltaTime;
        const float cycle = std::fmod(lungeTimer_, lungeInterval_);
        if (cycle >= lungeInterval_ - lungeDuration_) {
            acceleration *= kLungeAccelerationScale;
            maxSpeed = lungeSpeed_;
        } else if (cycle >= lungeInterval_ - lungeDuration_ - lungeWindup_) {
            acceleration = 0.0f;
            maxSpeed = kLungeWindupSpeed;
        }
    }
    if (distance > 0.001f) {
        myEngine::Vector3 steer = toPlayer;
        if (wobbleStrength_ > 0.0f) {
            // 向きを左右へ揺らして、ばらばらな軌道にする。
            wobbleTime_ += deltaTime * wobbleFrequency_;
            steer += myEngine::Vector3{-toPlayer.y, toPlayer.x, 0.0f} * (wobbleStrength_ * std::sin(wobbleTime_));
        }
        velocity += steer * (acceleration * deltaTime / (distance * myEngine::kFixedStepsPerSecond));
    }
    const float maxStep = maxSpeed / myEngine::kFixedStepsPerSecond;
    const float speed = myEngine::Length(velocity);
    if (speed > maxStep && speed > 0.0f) {
        velocity = velocity * (maxStep / speed);
    }
}
} // namespace expenemy
