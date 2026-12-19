#pragma once
#include "ParticleFactory.h"
#include <cstdint>
#include <vector>
#include <d3d12.h>

namespace myEngine {

/// @brief 同時に出せる粒の最大数。
inline constexpr uint32_t kMaxParticles = 100000;

/// @brief モデルを使う粒子の姿勢と頂点変換情報をGPUへ渡す。
struct ParticleRenderData {
    Matrix4x4 wvp;
    Matrix4x4 world;
    Matrix4x4 worldInverseTranspose;
    Vector4 color;
};

static_assert(sizeof(ParticleRenderData) == 208, "ParticleRenderData stride must match the particle shaders");

/// @brief 粒の更新に使う視点。
struct ParticleView {
    Matrix4x4 viewProjection;
    Vector3 cameraPosition;
};

/// @brief 粒を動かして描く方法の共通の口。CPU で計算するものと、GPU で計算するものがある。
class ParticleSimulation {
public:
    virtual ~ParticleSimulation() = default;

    /// @brief 設定に従って、count 個の粒を出す。
    virtual void Emit(const ParticleEmitterConfig& config, const Vector3& position, uint32_t count) = 0;
    /// @brief 作り終えた粒を、そのまま出す。
    virtual void EmitBatch(const std::vector<ParticleState>& particles) = 0;
    /// @brief 時間を進め、描くデータを作る。
    virtual void Update(float deltaTime, const ParticleView& view) = 0;
    /// @brief 粒をすべて消す。
    virtual void Clear() = 0;
    /// @brief 描く粒があるか。
    virtual bool HasDrawable() const = 0;
    /// @brief 粒の姿勢の表を root に結び付けて描く。モデルとパイプラインは呼ぶ側が結び付けておく。
    virtual void Draw(ID3D12GraphicsCommandList* commandList, UINT instancingRoot, UINT indexCount) = 0;
};

} // namespace myEngine
