#include "GpuParticleSimulation.h"
#include "DirectXCommon.h"
#include "ResourceTransition.h"
#include "SrvManager.h"
#include <algorithm>
#include <cstring>

namespace myEngine {
namespace {
constexpr uint32_t kMaxEmitRequests = 16384;
// ParticleUpdate/ParticleCompact の1グループのスレッド数。ParticleScan は1グループでこの数まで集計する。
constexpr uint32_t kUpdateThreadsPerGroup = 1024;
constexpr uint32_t kUpdateGroupCount = (kMaxParticles + kUpdateThreadsPerGroup - 1) / kUpdateThreadsPerGroup;
static_assert(kUpdateGroupCount <= kUpdateThreadsPerGroup, "ParticleScan.CS.hlsl scans the group counts in one group");
// ParticleEmit/ParticleEmitBatch の1グループのスレッド数。
constexpr uint32_t kEmitThreadsPerGroup = 64;

// 計算シェーダーのルートの番号（PipelineLibrary の粒のルートと同じ並び）。
enum ComputeRoot : UINT {
    kRootConfig = 0,
    kRootScene = 1,
    kRootParticles = 2,
    // 更新
    kRootRenderData = 3,
    kRootAliveIndices = 4,
    kRootDrawArgs = 5,
    kRootFreeListIndex = 6,
    kRootFreeList = 7,
    kRootGroupCounts = 9,
    // 初期化と発生
    kRootEmitFreeListIndex = 3,
    kRootEmitFreeList = 4,
    kRootEmitRequests = 8
};

/// @brief 書き込み用の資源の先頭へ、count 個の値を写す。
template <typename T> void Upload(ID3D12Resource* resource, const T* values, size_t count = 1)
{
    void* mapped = nullptr;
    resource->Map(0, nullptr, &mapped);
    std::memcpy(mapped, values, sizeof(T) * count);
    resource->Unmap(0, nullptr);
}
} // namespace

GpuParticleSimulation::UavBuffer GpuParticleSimulation::CreateUavBuffer(uint32_t stride, uint32_t count)
{
    UavBuffer buffer;
    buffer.resource = dxCommon_->CreateUAVBufferResource(size_t{stride} * count, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
    buffer.uav = srvManager_->Allocate();
    srvManager_->CreateUAVforStructuredBuffer(buffer.uav, buffer.resource.Get(), count, stride);
    return buffer;
}

void GpuParticleSimulation::Initialize(DirectXCommon& dxCommon, SrvManager& srvManager, UINT indexCount)
{
    dxCommon_ = &dxCommon;
    srvManager_ = &srvManager;

    renderData_ = CreateUavBuffer(sizeof(ParticleRenderData), kMaxParticles);
    renderDataSrv_ = srvManager.Allocate();
    srvManager.CreateSRVforStructuredBuffer(renderDataSrv_, renderData_.resource.Get(), kMaxParticles, sizeof(ParticleRenderData));
    particles_ = CreateUavBuffer(sizeof(GpuParticle), kMaxParticles);
    freeListIndex_ = CreateUavBuffer(sizeof(int32_t), 1);
    freeList_ = CreateUavBuffer(sizeof(uint32_t), kMaxParticles);
    drawArgs_.resource = dxCommon.CreateUAVBufferResource(sizeof(D3D12_DRAW_INDEXED_ARGUMENTS), D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
    drawArgs_.uav = srvManager.Allocate();
    srvManager.CreateUAVforRawBuffer(drawArgs_.uav, drawArgs_.resource.Get());
    aliveIndices_ = CreateUavBuffer(sizeof(uint32_t), kMaxParticles);
    groupCounts_ = CreateUavBuffer(sizeof(uint32_t) * 4, kUpdateGroupCount);

    updateConfig_ = dxCommon.CreateBufferResource(sizeof(GpuParticleConfig));
    updateScene_ = dxCommon.CreateBufferResource(sizeof(GpuParticleScene));
    initializeConfig_ = dxCommon.CreateBufferResource(sizeof(GpuParticleConfig));
    emitterConfig_ = dxCommon.CreateBufferResource(sizeof(GpuParticleConfig));
    batchConfig_ = dxCommon.CreateBufferResource(sizeof(GpuParticleConfig));

    emitterRequests_ = dxCommon.CreateBufferResource(sizeof(GpuEmitterRequest) * kMaxEmitRequests);
    emitterRequestsSrv_ = srvManager.Allocate();
    srvManager.CreateSRVforStructuredBuffer(emitterRequestsSrv_, emitterRequests_.Get(), kMaxEmitRequests, sizeof(GpuEmitterRequest));
    batchParticles_ = dxCommon.CreateBufferResource(sizeof(GpuParticle) * kMaxParticles);
    batchParticlesSrv_ = srvManager.Allocate();
    srvManager.CreateSRVforStructuredBuffer(batchParticlesSrv_, batchParticles_.Get(), kMaxParticles, sizeof(GpuParticle));

    CreateDrawArgs(indexCount);
    for (const UavBuffer* buffer : {&particles_, &freeListIndex_, &freeList_, &renderData_, &aliveIndices_, &groupCounts_}) {
        TransitionResource(dxCommon.GetList().Get(), buffer->resource.Get(), D3D12_RESOURCE_STATE_COMMON,
                           D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    }
    InitializeParticles();
}

void GpuParticleSimulation::CreateDrawArgs(UINT indexCount)
{
    D3D12_DRAW_INDEXED_ARGUMENTS args{};
    args.IndexCountPerInstance = indexCount;
    drawArgsInit_ = dxCommon_->CreateBufferResource(sizeof(args));
    Upload(drawArgsInit_.Get(), &args);

    auto commandList = dxCommon_->GetList();
    TransitionResource(commandList.Get(), drawArgs_.resource.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
    commandList->CopyBufferRegion(drawArgs_.resource.Get(), 0, drawArgsInit_.Get(), 0, sizeof(args));
    TransitionResource(commandList.Get(), drawArgs_.resource.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

    D3D12_INDIRECT_ARGUMENT_DESC argument{};
    argument.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED;
    D3D12_COMMAND_SIGNATURE_DESC signature{};
    signature.ByteStride = static_cast<UINT>(sizeof(args));
    signature.NumArgumentDescs = 1;
    signature.pArgumentDescs = &argument;
    dxCommon_->GetDevice()->CreateCommandSignature(&signature, nullptr, IID_PPV_ARGS(&commandSignature_));
}

void GpuParticleSimulation::InitializeParticles()
{
    if (!particles_.resource) {
        return;
    }
    const GpuParticleConfig config{0.0f, kMaxParticles, 0.0f, kMaxParticles};
    Upload(initializeConfig_.Get(), &config);

    srvManager_->PreDraw();
    auto commandList = dxCommon_->GetList();
    const auto& pso = dxCommon_->GetPipeline(PipelineId::ParticleInitialize);
    commandList->SetComputeRootSignature(pso.root.GetSignature().Get());
    commandList->SetPipelineState(pso.computeState.Get());
    commandList->SetComputeRootConstantBufferView(kRootConfig, initializeConfig_->GetGPUVirtualAddress());
    commandList->SetComputeRootDescriptorTable(kRootParticles, srvManager_->GetGPUDescriptorHandle(particles_.uav));
    commandList->SetComputeRootDescriptorTable(kRootEmitFreeListIndex, srvManager_->GetGPUDescriptorHandle(freeListIndex_.uav));
    commandList->SetComputeRootDescriptorTable(kRootEmitFreeList, srvManager_->GetGPUDescriptorHandle(freeList_.uav));
    commandList->Dispatch(kUpdateGroupCount, 1, 1);
    AddUavBarriers({&particles_, &freeListIndex_, &freeList_});
}

void GpuParticleSimulation::Clear()
{
    pendingEmitters_.clear();
    pendingParticles_.clear();
}

void GpuParticleSimulation::Emit(const ParticleEmitterConfig& config, const Vector3& position, uint32_t count)
{
    const uint32_t available = kMaxEmitRequests - static_cast<uint32_t>((std::min)(pendingEmitters_.size(), size_t{kMaxEmitRequests}));
    count = (std::min)(count, available);
    pendingEmitters_.reserve(pendingEmitters_.size() + count);

    const auto maxComponent = [](const Vector3& value) {
        return (std::max)({value.x, value.y, value.z});
    };
    for (uint32_t i = 0; i < count; ++i) {
        GpuEmitterRequest request{};
        request.position = position;
        request.radius = config.shapeSize.x;
        request.boxSize = config.shapeSize;
        request.shape = static_cast<uint32_t>(config.emitterShape);
        request.speedMin = config.speedMin;
        request.speedMax = config.speedMax;
        request.lifeTimeMin = config.lifeTimeMin;
        request.lifeTimeMax = config.lifeTimeMax;
        request.acceleration = config.gravity;
        request.startScaleMin = maxComponent(config.startScaleMin);
        request.startScaleMax = maxComponent(config.startScaleMax);
        request.endScaleMin = maxComponent(config.endScaleMin);
        request.endScaleMax = maxComponent(config.endScaleMax);
        request.easingType = static_cast<uint32_t>(config.easingType);
        request.startColor = config.startColor;
        request.endColor = config.endColor;
        request.isBillboard = config.isBillboard ? 1u : 0u;
        request.seed = static_cast<float>(emitterSeed_++);
        request.neonRadiance = config.neonRadiance ? 1.0f : 0.0f;
        request.neonShape = static_cast<float>(config.neonShape);
        pendingEmitters_.push_back(request);
    }
}

void GpuParticleSimulation::EmitBatch(const std::vector<ParticleState>& particles)
{
    if (!particles_.resource || particles.empty()) {
        return;
    }

    const size_t available = kMaxParticles - (std::min)(pendingParticles_.size(), size_t{kMaxParticles});
    const uint32_t count = static_cast<uint32_t>((std::min)(particles.size(), available));
    pendingParticles_.reserve(pendingParticles_.size() + count);

    for (uint32_t i = 0; i < count; ++i) {
        const ParticleState& src = particles[i];
        float startScale = (std::max)({src.startScaleVector.x, src.startScaleVector.y, src.startScaleVector.z, src.startScale});
        float endScale = (std::max)({src.endScaleVector.x, src.endScaleVector.y, src.endScaleVector.z, src.endScale});
        if (src.neonRadiance) {
            // ベクトルの範囲を小さく指定していても、スカラーの既定値は1になる。
            // 破片をそれぞれ膨らませず、CPUの破片サイズに合わせる。
            startScale = (std::max)({src.startScaleVector.x, src.startScaleVector.y, src.startScaleVector.z});
            endScale = (std::max)({src.endScaleVector.x, src.endScaleVector.y, src.endScaleVector.z});
        }
        GpuParticle particle{};
        particle.position = src.transform.translate;
        particle.velocity = src.velocity;
        particle.acceleration = src.acceleration;
        particle.angularVelocity = src.angularVelocity;
        particle.currentTime = src.currentTime;
        particle.lifeTime = src.lifeTime;
        particle.startScale = startScale;
        particle.endScale = endScale;
        particle.startColor = src.startColor;
        particle.endColor = src.endColor;
        particle.rotate = src.transform.rotate;
        particle.isActive = 1;
        particle.easingType = static_cast<uint32_t>(src.easingType);
        particle.isBillboard = src.isBillboard ? 1u : 0u;
        particle.neonRadiance = src.neonRadiance ? 1.0f : 0.0f;
        particle.neonShape = static_cast<float>(src.neonShape);
        pendingParticles_.push_back(particle);
    }
}

void GpuParticleSimulation::Update(float deltaTime, const ParticleView& view)
{
    if (!dxCommon_ || !srvManager_) {
        return;
    }
    if (drawReady_) {
        // 同じ描画フレームの中で2回目以降の固定ステップ。描画の前にもう一度ディスパッチすると、資源の状態遷移が重なり、
        // 定数バッファも後の値で上書きされる。経過時間をためておき、放出の予約と合わせて次のディスパッチで進める。
        deferredDeltaTime_ += deltaTime;
        return;
    }
    deltaTime += deferredDeltaTime_;
    deferredDeltaTime_ = 0.0f;
    time_ += deltaTime;

    const uint32_t emitCount = DispatchEmitters();
    const GpuParticleConfig config{deltaTime, kMaxParticles, time_, kMaxParticles, 0, emitCount};
    Upload(updateConfig_.Get(), &config);
    const GpuParticleScene scene{view.viewProjection, view.cameraPosition, 0.0f};
    Upload(updateScene_.Get(), &scene);

    srvManager_->PreDraw();
    auto commandList = dxCommon_->GetList();
    // 生存分の詰め直しとフリーリストへの返却は、不可分操作ではなくパーティクルの番号順で行う。
    // 不可分操作の順序はウェーブの実行順で実行ごとに変わり、加算合成の描画順が揺れて画素が1ずれるため。
    // 1. 寿命と物理を進め、グループごとの生存数・死亡数を数える
    BindUpdateRoot(PipelineId::ParticleUpdate);
    commandList->Dispatch(kUpdateGroupCount, 1, 1);
    AddUavBarriers({&particles_, &groupCounts_});

    // 2. グループごとの書き込み開始位置、InstanceCount、フリーリストの先頭を決める
    BindUpdateRoot(PipelineId::ParticleScan);
    commandList->Dispatch(1, 1, 1);
    AddUavBarriers({&groupCounts_, &drawArgs_, &freeListIndex_});

    // 3. 描画データを詰め、寿命が尽きたものをフリーリストへ返す
    BindUpdateRoot(PipelineId::ParticleCompact);
    commandList->Dispatch(kUpdateGroupCount, 1, 1);
    AddUavBarriers({&particles_, &renderData_, &drawArgs_, &freeListIndex_, &freeList_});

    TransitionResource(commandList.Get(), renderData_.resource.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                       D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    TransitionResource(commandList.Get(), drawArgs_.resource.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                       D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
    drawReady_ = true;
}

void GpuParticleSimulation::BindUpdateRoot(PipelineId pipeline)
{
    auto commandList = dxCommon_->GetList();
    const auto& pso = dxCommon_->GetPipeline(pipeline);
    commandList->SetComputeRootSignature(pso.root.GetSignature().Get());
    commandList->SetPipelineState(pso.computeState.Get());
    commandList->SetComputeRootConstantBufferView(kRootConfig, updateConfig_->GetGPUVirtualAddress());
    commandList->SetComputeRootConstantBufferView(kRootScene, updateScene_->GetGPUVirtualAddress());
    commandList->SetComputeRootDescriptorTable(kRootParticles, srvManager_->GetGPUDescriptorHandle(particles_.uav));
    commandList->SetComputeRootDescriptorTable(kRootRenderData, srvManager_->GetGPUDescriptorHandle(renderData_.uav));
    commandList->SetComputeRootDescriptorTable(kRootAliveIndices, srvManager_->GetGPUDescriptorHandle(aliveIndices_.uav));
    commandList->SetComputeRootDescriptorTable(kRootDrawArgs, srvManager_->GetGPUDescriptorHandle(drawArgs_.uav));
    commandList->SetComputeRootDescriptorTable(kRootFreeListIndex, srvManager_->GetGPUDescriptorHandle(freeListIndex_.uav));
    commandList->SetComputeRootDescriptorTable(kRootFreeList, srvManager_->GetGPUDescriptorHandle(freeList_.uav));
    commandList->SetComputeRootDescriptorTable(kRootGroupCounts, srvManager_->GetGPUDescriptorHandle(groupCounts_.uav));
}

uint32_t GpuParticleSimulation::DispatchEmitters()
{
    srvManager_->PreDraw();
    // 2種類の発生は、フリーリストの先頭からこの順に続けて取る。
    uint32_t emitCount = 0;
    if (!pendingEmitters_.empty()) {
        const uint32_t count = static_cast<uint32_t>((std::min)(pendingEmitters_.size(), size_t{kMaxEmitRequests}));
        Upload(emitterRequests_.Get(), pendingEmitters_.data(), count);
        DispatchEmit(PipelineId::ParticleEmit, emitterConfig_.Get(), emitterRequestsSrv_, count, emitCount);
        emitCount += count;
    }
    if (!pendingParticles_.empty()) {
        const uint32_t count = static_cast<uint32_t>((std::min)(pendingParticles_.size(), size_t{kMaxParticles}));
        Upload(batchParticles_.Get(), pendingParticles_.data(), count);
        DispatchEmit(PipelineId::ParticleEmitBatch, batchConfig_.Get(), batchParticlesSrv_, count, emitCount);
        emitCount += count;
    }
    Clear();
    return emitCount;
}

void GpuParticleSimulation::DispatchEmit(PipelineId pipeline, ID3D12Resource* configResource, uint32_t requestSrv, uint32_t count,
                                         uint32_t emitOffset)
{
    const GpuParticleConfig config{0.0f, kMaxParticles, time_, count, emitOffset};
    Upload(configResource, &config);

    auto commandList = dxCommon_->GetList();
    const auto& pso = dxCommon_->GetPipeline(pipeline);
    commandList->SetComputeRootSignature(pso.root.GetSignature().Get());
    commandList->SetPipelineState(pso.computeState.Get());
    commandList->SetComputeRootConstantBufferView(kRootConfig, configResource->GetGPUVirtualAddress());
    commandList->SetComputeRootDescriptorTable(kRootParticles, srvManager_->GetGPUDescriptorHandle(particles_.uav));
    commandList->SetComputeRootDescriptorTable(kRootEmitFreeListIndex, srvManager_->GetGPUDescriptorHandle(freeListIndex_.uav));
    commandList->SetComputeRootDescriptorTable(kRootEmitFreeList, srvManager_->GetGPUDescriptorHandle(freeList_.uav));
    commandList->SetComputeRootDescriptorTable(kRootEmitRequests, srvManager_->GetGPUDescriptorHandle(requestSrv));
    commandList->Dispatch((count + kEmitThreadsPerGroup - 1) / kEmitThreadsPerGroup, 1, 1);
    AddUavBarriers({&particles_, &freeListIndex_, &freeList_});
}

void GpuParticleSimulation::AddUavBarriers(std::initializer_list<const UavBuffer*> buffers)
{
    std::vector<D3D12_RESOURCE_BARRIER> barriers;
    barriers.reserve(buffers.size());
    for (const UavBuffer* buffer : buffers) {
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        barrier.UAV.pResource = buffer->resource.Get();
        barriers.push_back(barrier);
    }
    dxCommon_->GetList()->ResourceBarrier(static_cast<UINT>(barriers.size()), barriers.data());
}

void GpuParticleSimulation::Draw(ID3D12GraphicsCommandList* commandList, UINT instancingRoot, UINT /*indexCount*/)
{
    srvManager_->SetGraphicsRootDescriptorTable(instancingRoot, renderDataSrv_);
    commandList->ExecuteIndirect(commandSignature_.Get(), 1, drawArgs_.resource.Get(), 0, nullptr, 0);
    TransitionResource(commandList, renderData_.resource.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                       D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    TransitionResource(commandList, drawArgs_.resource.Get(), D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT,
                       D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    drawReady_ = false;
}

} // namespace myEngine
