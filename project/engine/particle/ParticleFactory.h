#pragma once
#include "ParticleEmitterConfig.h"
#include <random>

namespace myEngine {

/// @brief 1粒子の姿勢・速度・色・寿命などの状態を表す。
struct ParticleState {
    Transform transform;
    Vector3 startScaleVector;
    Vector3 endScaleVector;
    Vector3 velocity;
    Vector3 acceleration;
    Vector3 angularVelocity;
    float lifeTime;
    float currentTime;
    float startScale;
    float endScale;
    Vector4 startColor;
    Vector4 endColor;
    EasingType easingType;
    bool isBillboard;
    bool alignToVelocity;
    bool neonRadiance = false;
    NeonParticleShape neonShape = NeonParticleShape::Triangle;
};

/// @brief 設定から、ばらつきを付けた1粒を作る。演出だけの乱数を持ち、ゲームの乱数は消費しない。
class ParticleFactory {
public:
    /// @brief 設定に従って1粒を作る。
    ParticleState Make(const ParticleEmitterConfig& config);
    /// @brief min から max の範囲の値を返す。
    float Rand(float min, float max);
    /// @brief 成分ごとに min から max の範囲のベクトルを返す。
    Vector3 Rand(const Vector3& min, const Vector3& max);
    /// @brief ランダムな方向の単位ベクトルを返す。
    Vector3 RandomUnitVector();

private:
    std::mt19937 random_{std::random_device{}()};
};

} // namespace myEngine
