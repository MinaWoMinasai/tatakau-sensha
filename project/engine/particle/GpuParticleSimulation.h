#pragma once
#include "GpuParticleTypes.h"
#include "ParticleSimulation.h"
#include "PipelineLibrary.h"
#include <initializer_list>
#include <wrl.h>

namespace myEngine {

class DirectXCommon;
class SrvManager;

/// @brief GPU の計算シェーダーで粒を動かし、生きている数だけを間接描画する。発生の要求は、次の更新までためておく。
class GpuParticleSimulation : public ParticleSimulation {
public:
    /// @brief 粒の置き場所とシェーダーへ渡す表を作り、粒をすべて空きにする。
    /// @param indexCount 1粒のモデルのインデックスの数。
    void Initialize(DirectXCommon& dxCommon, SrvManager& srvManager, UINT indexCount);

    void Emit(const ParticleEmitterConfig& config, const Vector3& position, uint32_t count) override;
    void EmitBatch(const std::vector<ParticleState>& particles) override;
    void Update(float deltaTime, const ParticleView& view) override;
    void Clear() override;

    bool HasDrawable() const override
    {
        return drawReady_;
    }

    void Draw(ID3D12GraphicsCommandList* commandList, UINT instancingRoot, UINT indexCount) override;

    /// @brief 粒の置き場所を、すべて空きに戻す。
    void InitializeParticles();

private:
    /// @brief 計算シェーダーが書き込む資源と、その UAV の番号。
    struct UavBuffer {
        Microsoft::WRL::ComPtr<ID3D12Resource> resource;
        uint32_t uav = 0;
    };

    UavBuffer CreateUavBuffer(uint32_t stride, uint32_t count);
    /// @brief 間接描画の引数と、その読み方を作る。
    void CreateDrawArgs(UINT indexCount);
    /// @brief ためてある発生の要求を GPU へ渡す。
    /// @return このフレームに発生を要求した数。
    uint32_t DispatchEmitters();
    /// @brief 発生の計算を1回行う。
    void DispatchEmit(PipelineId pipeline, ID3D12Resource* configResource, uint32_t requestSrv, uint32_t count, uint32_t emitOffset);
    /// @brief 更新の計算シェーダーと、使う資源を結び付ける。
    void BindUpdateRoot(PipelineId pipeline);
    void AddUavBarriers(std::initializer_list<const UavBuffer*> buffers);

    DirectXCommon* dxCommon_ = nullptr;
    SrvManager* srvManager_ = nullptr;

    UavBuffer particles_;
    // 空いている粒の番号の表。取得と返却は計算シェーダーが行う。
    UavBuffer freeListIndex_;
    UavBuffer freeList_;
    UavBuffer renderData_;
    UavBuffer aliveIndices_;
    // 更新のグループごとの生存数・死亡数と、詰める位置。
    UavBuffer groupCounts_;
    UavBuffer drawArgs_;
    uint32_t renderDataSrv_ = 0;

    Microsoft::WRL::ComPtr<ID3D12Resource> updateConfig_;
    Microsoft::WRL::ComPtr<ID3D12Resource> updateScene_;
    Microsoft::WRL::ComPtr<ID3D12Resource> initializeConfig_;
    Microsoft::WRL::ComPtr<ID3D12Resource> emitterConfig_;
    Microsoft::WRL::ComPtr<ID3D12Resource> batchConfig_;
    Microsoft::WRL::ComPtr<ID3D12Resource> emitterRequests_;
    Microsoft::WRL::ComPtr<ID3D12Resource> batchParticles_;
    Microsoft::WRL::ComPtr<ID3D12Resource> drawArgsInit_;
    Microsoft::WRL::ComPtr<ID3D12CommandSignature> commandSignature_;
    uint32_t emitterRequestsSrv_ = 0;
    uint32_t batchParticlesSrv_ = 0;

    std::vector<GpuEmitterRequest> pendingEmitters_;
    std::vector<GpuParticle> pendingParticles_;
    float time_ = 0.0f;
    uint32_t emitterSeed_ = 1;
    bool drawReady_ = false;
    // 描画の前に2回目以降の固定ステップが来たとき、ディスパッチせずにためておく経過時間（秒）。
    float deferredDeltaTime_ = 0.0f;
};

} // namespace myEngine
