#pragma once
#include "ParticleSimulation.h"
#include <wrl.h>

namespace myEngine {

class DirectXCommon;
class SrvManager;

/// @brief CPU で粒を動かし、姿勢の表を毎フレーム書き込んで描く。
class CpuParticleSimulation : public ParticleSimulation {
public:
    explicit CpuParticleSimulation(ParticleFactory& factory) : factory_(factory) {}

    /// @brief 姿勢の表を作る。
    void Initialize(DirectXCommon& dxCommon, SrvManager& srvManager);

    void Emit(const ParticleEmitterConfig& config, const Vector3& position, uint32_t count) override;
    void EmitBatch(const std::vector<ParticleState>& particles) override;
    void Update(float deltaTime, const ParticleView& view) override;
    void Clear() override;

    bool HasDrawable() const override
    {
        return instanceCount_ > 0;
    }

    void Draw(ID3D12GraphicsCommandList* commandList, UINT instancingRoot, UINT indexCount) override;

    /// @brief 生きている粒の数を返す。
    uint32_t GetActiveCount() const
    {
        return static_cast<uint32_t>(particles_.size());
    }

private:
    ParticleFactory& factory_;
    SrvManager* srvManager_ = nullptr;
    std::vector<ParticleState> particles_;
    uint32_t instanceCount_ = 0;
    Microsoft::WRL::ComPtr<ID3D12Resource> instancingResource_;
    ParticleRenderData* instancingData_ = nullptr;
    uint32_t instancingSrv_ = 0;
};

} // namespace myEngine
