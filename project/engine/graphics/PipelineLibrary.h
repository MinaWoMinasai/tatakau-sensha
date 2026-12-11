#pragma once
#include <d3d12.h>
#include <dxcapi.h>
#include <wrl.h>
#include <array>
#include <string>
#include "InitializationTask.h"
#include "RenderTargetFormats.h"
#include "Root.h"
#include "Struct.h"

namespace myEngine {

class DirectXCommon;
struct PipelineSpec;

/// @brief PipelineLibrary が持つパイプラインの名前。Hdr はシーン（HDR）向け。作る順に並べている。
enum class PipelineId {
    ObjectNone,
    ObjectAlpha,
    ObjectAdd,
    ObjectNoneHdr,
    ObjectAlphaHdr,
    ObjectAddHdr,
    ModelParticleHdr,
    ParticleInitialize,
    ParticleEmit,
    ParticleEmitBatch,
    ParticleUpdate,
    ParticleScan,
    ParticleCompact,
    BloomExtractHdr,
    BloomBlurHHdr,
    BloomBlurVHdr,
    BloomComposite,
    ObjectPostComposite,
    ObjectPostOutlineAdd,
    ObjectPostBloomAdd,
    ObjectPostCompositeHdr,
    ObjectPostOutlineAddHdr,
    ObjectPostBloomAddHdr,
    RandomHdr,
    SsaoResolve,
    SsaoDenoise,
    SsrResolveHdr,
    SsrDenoiseHdr,
    MotionVectorResolve,
    TemporalResolve,
    PhosphorPersistence,
    CrtPresent,
    BloomDownsampleHdr,
    Shadow,
    TrailHdr,
    SkyboxHdr,
    SkinningHdr,
    SkinningDoubleSidedHdr,
    SkinningShadow,
    Count,
};

/// @brief 描画とコンピュートのパイプライン（PSO）を作って持つ。作成は起動中に少しずつ進められる。
class PipelineLibrary : public RenderTargetFormats {
public:
    /// @brief 1パイプラインの状態・シェーダー・ルートシグネチャをまとめる。
    struct PSO {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC graphicsDesc{};
        D3D12_COMPUTE_PIPELINE_STATE_DESC computeDesc{};
        Microsoft::WRL::ComPtr<ID3D12PipelineState> graphicsState;
        Microsoft::WRL::ComPtr<ID3D12PipelineState> computeState;
        Root root;
        Microsoft::WRL::ComPtr<IDxcBlob> vertexShaderBlob;
        Microsoft::WRL::ComPtr<IDxcBlob> pixelShaderBlob;
        Microsoft::WRL::ComPtr<IDxcBlob> computeShaderBlob;
    };

    /// @brief 作成に使うデバイスとシェーダーのコンパイラを借りる。dxCommonは作成が終わるまで有効に保つ。
    void Initialize(DirectXCommon* dxCommon);
    /// @brief パイプラインの作成を1ステップ進める。すべて完了したらtrueを返す。
    bool InitializeStep();
    /// @brief 残っているパイプラインをすべて作る。
    void CreateAll();

    /// @brief すべてのパイプラインの作成が完了したかを返す。
    bool IsReady() const
    {
        return pipelinesReady_;
    }

    /// @brief 作成途中のコルーチンを捨てる。
    void Release();

    /// @brief 名前を指定してPSOを返す。
    PSO& GetPipeline(PipelineId id)
    {
        return pipelines_[static_cast<size_t>(id)];
    }

    /// @brief ブレンドモードに対応する、バックバッファ（SDR）向けのPSOを返す。
    PSO& GetPSOObject(BlendMode blendMode);
    /// @brief ブレンドモードに対応する、シーン（HDR）向けのPSOを返す。
    PSO& GetPSOObjectForScene(BlendMode blendMode);

    /// @brief 深度を持たないHDRキャプチャにはDSVなしの互換PSOを再利用する。
    ID3D12PipelineState* GetObjectScenePipeline(BlendMode blendMode, bool hasDepth);

    /// @brief 深度バッファなしでシーン（HDR）へ軌跡を描くパイプラインを作る。成功したらtrueを返す。
    bool InitializeTrailSceneNoDepthPipeline();

    /// @brief InitializeTrailSceneNoDepthPipelineで作ったパイプラインを返す。
    ID3D12PipelineState* GetTrailSceneNoDepthPipeline() const
    {
        return trailSceneNoDepthPipeline_.Get();
    }

private:
    /// @brief 表の1行から、グラフィックスパイプラインを作る。
    void CreateGraphicsPipeline(const PipelineSpec& spec);
    /// @brief 表の1行から、コンピュートパイプラインを作る。
    void CreateComputePipeline(const PipelineSpec& spec);
    /// @brief 元のパイプラインから、深度バッファを使わない物を作る。
    HRESULT CreateWithoutDepth(const PSO& source, Microsoft::WRL::ComPtr<ID3D12PipelineState>& result);
    /// @brief パイプラインを順番に作成するコルーチンを作る。
    InitializationTask BuildPipelines();
    InitializationTask pipelineTask_;
    bool pipelinesReady_ = false;

    DirectXCommon* dxCommon_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D12Device> device_;

    std::array<PSO, static_cast<size_t>(PipelineId::Count)> pipelines_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> trailSceneNoDepthPipeline_;
    std::array<Microsoft::WRL::ComPtr<ID3D12PipelineState>, kBlendModeCount> noDepthObjectPipelines_; // BlendMode の順
};

} // namespace myEngine
