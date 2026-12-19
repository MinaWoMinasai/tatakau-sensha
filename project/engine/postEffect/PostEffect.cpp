#include "PostEffect.h"

namespace myEngine {

void PostEffect::Initialize(DirectXCommon* dxCommon, BloomConstantBuffer* bloomCB)
{
    dxCommon_ = dxCommon;
    bloomCB_ = bloomCB;
}

void PostEffect::Draw(PipelineId pipeline, D3D12_GPU_DESCRIPTOR_HANDLE sourceSRV)
{
    Draw(pipeline, sourceSRV, {});
}

void PostEffect::Draw(PipelineId pipeline, D3D12_GPU_DESCRIPTOR_HANDLE sourceSRV, std::initializer_list<Input> inputs)
{
    const auto& pso = dxCommon_->GetPipeline(pipeline);
    ID3D12GraphicsCommandList* commandList = dxCommon_->GetList().Get();
    commandList->SetGraphicsRootSignature(pso.root.GetSignature().Get());
    commandList->SetPipelineState(pso.graphicsState.Get());
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    commandList->SetGraphicsRootConstantBufferView(0, bloomCB_->GetGPUAddress());
    for (UINT slot = static_cast<UINT>(Slot::Source); slot <= static_cast<UINT>(Slot::MotionVector); ++slot) {
        commandList->SetGraphicsRootDescriptorTable(slot, sourceSRV);
    }
    for (const Input& input : inputs) {
        commandList->SetGraphicsRootDescriptorTable(static_cast<UINT>(input.slot), input.srv);
    }

    // 全画面三角形
    commandList->DrawInstanced(3, 1, 0, 0);
}

void PostEffect::DrawBloomExtract(D3D12_GPU_DESCRIPTOR_HANDLE sceneSRV, D3D12_GPU_DESCRIPTOR_HANDLE materialSRV)
{
    Draw(PipelineId::BloomExtractHdr, sceneSRV, {{Slot::Material, materialSRV}});
}

void PostEffect::DrawComposite(D3D12_GPU_DESCRIPTOR_HANDLE sceneSRV, D3D12_GPU_DESCRIPTOR_HANDLE bloomSRV,
                               D3D12_GPU_DESCRIPTOR_HANDLE depthSRV, D3D12_GPU_DESCRIPTOR_HANDLE normalSRV,
                               D3D12_GPU_DESCRIPTOR_HANDLE ssrSRV, D3D12_GPU_DESCRIPTOR_HANDLE materialSRV,
                               D3D12_GPU_DESCRIPTOR_HANDLE ssaoSRV, D3D12_GPU_DESCRIPTOR_HANDLE motionVectorSRV)
{
    Draw(PipelineId::BloomComposite, sceneSRV,
         {{Slot::Second, bloomSRV},
          {Slot::Depth, depthSRV},
          {Slot::Normal, normalSRV},
          {Slot::Reflection, ssrSRV},
          {Slot::Material, materialSRV},
          {Slot::Occlusion, ssaoSRV},
          {Slot::MotionVector, motionVectorSRV}});
}

void PostEffect::DrawMotionVectorResolve(D3D12_GPU_DESCRIPTOR_HANDLE depthSRV)
{
    Draw(PipelineId::MotionVectorResolve, depthSRV);
}

void PostEffect::DrawTemporalResolve(D3D12_GPU_DESCRIPTOR_HANDLE currentSceneSRV, D3D12_GPU_DESCRIPTOR_HANDLE historySceneSRV,
                                     D3D12_GPU_DESCRIPTOR_HANDLE depthSRV, D3D12_GPU_DESCRIPTOR_HANDLE normalSRV,
                                     D3D12_GPU_DESCRIPTOR_HANDLE materialSRV, D3D12_GPU_DESCRIPTOR_HANDLE motionVectorSRV)
{
    Draw(PipelineId::TemporalResolve, currentSceneSRV,
         {{Slot::Second, historySceneSRV},
          {Slot::Depth, depthSRV},
          {Slot::Normal, normalSRV},
          {Slot::Material, materialSRV},
          {Slot::MotionVector, motionVectorSRV}});
}

void PostEffect::DrawPhosphorPersistence(D3D12_GPU_DESCRIPTOR_HANDLE currentSceneSRV, D3D12_GPU_DESCRIPTOR_HANDLE historySRV,
                                         D3D12_GPU_DESCRIPTOR_HANDLE motionVectorSRV)
{
    Draw(PipelineId::PhosphorPersistence, currentSceneSRV, {{Slot::Second, historySRV}, {Slot::MotionVector, motionVectorSRV}});
}

void PostEffect::DrawCrtPresent(D3D12_GPU_DESCRIPTOR_HANDLE presentSRV)
{
    Draw(PipelineId::CrtPresent, presentSRV);
}

void PostEffect::DrawSSAOResolve(D3D12_GPU_DESCRIPTOR_HANDLE depthSRV, D3D12_GPU_DESCRIPTOR_HANDLE normalSRV,
                                 D3D12_GPU_DESCRIPTOR_HANDLE materialSRV)
{
    Draw(PipelineId::SsaoResolve, depthSRV, {{Slot::Normal, normalSRV}, {Slot::Material, materialSRV}});
}

void PostEffect::DrawSSAODenoise(D3D12_GPU_DESCRIPTOR_HANDLE ssaoSRV, D3D12_GPU_DESCRIPTOR_HANDLE depthSRV,
                                 D3D12_GPU_DESCRIPTOR_HANDLE normalSRV, D3D12_GPU_DESCRIPTOR_HANDLE materialSRV)
{
    Draw(PipelineId::SsaoDenoise, ssaoSRV, {{Slot::Depth, depthSRV}, {Slot::Normal, normalSRV}, {Slot::Material, materialSRV}});
}

void PostEffect::DrawSSRResolve(D3D12_GPU_DESCRIPTOR_HANDLE sceneSRV, D3D12_GPU_DESCRIPTOR_HANDLE depthSRV,
                                D3D12_GPU_DESCRIPTOR_HANDLE normalSRV, D3D12_GPU_DESCRIPTOR_HANDLE materialSRV)
{
    Draw(PipelineId::SsrResolveHdr, sceneSRV, {{Slot::Depth, depthSRV}, {Slot::Normal, normalSRV}, {Slot::Material, materialSRV}});
}

void PostEffect::DrawSSRDenoise(D3D12_GPU_DESCRIPTOR_HANDLE ssrSRV, D3D12_GPU_DESCRIPTOR_HANDLE depthSRV,
                                D3D12_GPU_DESCRIPTOR_HANDLE normalSRV, D3D12_GPU_DESCRIPTOR_HANDLE materialSRV)
{
    Draw(PipelineId::SsrDenoiseHdr, ssrSRV, {{Slot::Depth, depthSRV}, {Slot::Normal, normalSRV}, {Slot::Material, materialSRV}});
}

void PostEffect::DrawObjectComposite(D3D12_GPU_DESCRIPTOR_HANDLE objectSRV, D3D12_GPU_DESCRIPTOR_HANDLE bloomSRV, bool outputToHdr)
{
    Draw(outputToHdr ? PipelineId::ObjectPostCompositeHdr : PipelineId::ObjectPostComposite, objectSRV, {{Slot::Second, bloomSRV}});
}

void PostEffect::DrawObjectOutlineAdd(D3D12_GPU_DESCRIPTOR_HANDLE objectSRV, D3D12_GPU_DESCRIPTOR_HANDLE bloomSRV, bool outputToHdr)
{
    Draw(outputToHdr ? PipelineId::ObjectPostOutlineAddHdr : PipelineId::ObjectPostOutlineAdd, objectSRV, {{Slot::Second, bloomSRV}});
}

void PostEffect::DrawObjectBloomAdd(D3D12_GPU_DESCRIPTOR_HANDLE bloomSRV, bool outputToHdr)
{
    Draw(outputToHdr ? PipelineId::ObjectPostBloomAddHdr : PipelineId::ObjectPostBloomAdd, bloomSRV);
}

} // namespace myEngine
