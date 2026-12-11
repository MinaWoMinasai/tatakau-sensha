#pragma once
#include "MathTypes.h"
#include <cstddef>
#include <cstdint>

// 粒の計算シェーダーと同じ並びの構造体。
namespace myEngine {

/// @brief GPU計算で保持する1粒子の状態を表す。HLSL側の構造（ParticleCompute.hlsli）と合わせる。
struct GpuParticle {
    Vector3 position;
    float currentTime;
    Vector3 velocity;
    float lifeTime;
    Vector3 acceleration;
    float startScale;
    Vector4 startColor;
    Vector4 endColor;
    float endScale;
    uint32_t isActive;
    uint32_t easingType;
    uint32_t isBillboard;
    Vector3 rotate;
    float neonRadiance;
    Vector3 angularVelocity;
    float neonShape;
};

static_assert(sizeof(GpuParticle) == 128, "GpuParticle must match ParticleCompute.hlsli");
static_assert(offsetof(GpuParticle, neonRadiance) == 108, "neonRadiance uses the padding slot of ParticleCompute.hlsli");
static_assert(offsetof(GpuParticle, neonShape) == 124, "neonShape uses the padding slot of ParticleCompute.hlsli");

/// @brief 粒の計算シェーダーへ渡す、このディスパッチの条件。
struct GpuParticleConfig {
    float deltaTime;
    uint32_t maxParticles;
    float time;
    uint32_t itemCount;
    uint32_t emitOffset; // 発生: このディスパッチの最初の要求が、このフレームの発生の何番目か
    uint32_t emitCount;  // 更新: このフレームに発生を要求した数
    uint32_t padding[2];
};

/// @brief 粒の計算シェーダーへ渡す視点。
struct GpuParticleScene {
    Matrix4x4 viewProjection;
    Vector3 cameraPosition;
    float scenePadding;
};

/// @brief GPUの粒子発生処理へ渡す1回分の要求を表す。ParticleEmit.CS.hlsl と同じ並びにする。
struct GpuEmitterRequest {
    Vector3 position;
    float radius;
    Vector3 boxSize;
    uint32_t shape;
    float speedMin;
    float speedMax;
    float lifeTimeMin;
    float lifeTimeMax;
    Vector3 acceleration;
    float startScaleMin;
    float startScaleMax;
    float endScaleMin;
    float endScaleMax;
    uint32_t easingType;
    Vector4 startColor;
    Vector4 endColor;
    uint32_t isBillboard;
    float seed;
    float neonRadiance;
    float neonShape;
};

static_assert(sizeof(GpuEmitterRequest) == 128, "GpuEmitterRequest must match ParticleEmit.CS.hlsl");

} // namespace myEngine
