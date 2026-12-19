#include "PipelineLibrary.h"
#include "DirectXCommon.h"
#include "InputDesc.h"
#include "ResourcePaths.h"

#include <cassert>
#include <iterator>
#include "StartupTrace.h"
#include "Utf8Path.h"

namespace myEngine {

namespace {

/// @brief 深度バッファの使い方。
enum class DepthUse {
    None,      // 使わない
    ReadOnly,  // 手前の物に隠れるが、自分は書き込まない
    ReadWrite, // 手前の物に隠れ、自分も書き込む
    ShadowMap, // 影の深度だけを書く
};

/// @brief シェーダーの組と、それで描くときに決まる設定。
struct ShaderSetup {
    void (Root::*initializeRoot)();
    D3D12_INPUT_LAYOUT_DESC (*inputLayout)(); // 頂点バッファを使わないときは nullptr
    const wchar_t* vertexShader;
    const wchar_t* pixelShader;      // 深度だけを書くときは nullptr
    const wchar_t* scenePixelShader; // 法線とマテリアルも書く、シーン向けの物。無いときは nullptr
    D3D12_CULL_MODE cullMode;
    DepthUse depthUse;
};

constexpr ShaderSetup kObject{
    .initializeRoot = &Root::InitializeForObject,
    .inputLayout = ModelInputLayout,
    .vertexShader = L"Object3d.VS.hlsl",
    .pixelShader = L"Object3d.PS.hlsl",
    .scenePixelShader = L"Object3d.Scene.PS.hlsl",
    .cullMode = D3D12_CULL_MODE_BACK,
    .depthUse = DepthUse::ReadWrite,
};

constexpr ShaderSetup kSkinning{
    .initializeRoot = &Root::InitializeForObject,
    .inputLayout = SkinnedModelInputLayout,
    .vertexShader = L"SkinningObject3d.VS.hlsl",
    .pixelShader = L"Object3d.PS.hlsl",
    .scenePixelShader = L"Object3d.Scene.PS.hlsl",
    .cullMode = D3D12_CULL_MODE_BACK,
    .depthUse = DepthUse::ReadWrite,
};

constexpr ShaderSetup kSkinningDoubleSided{
    .initializeRoot = &Root::InitializeForObject,
    .inputLayout = SkinnedModelInputLayout,
    .vertexShader = L"SkinningObject3d.VS.hlsl",
    .pixelShader = L"Object3d.PS.hlsl",
    .scenePixelShader = L"Object3d.Scene.PS.hlsl",
    .cullMode = D3D12_CULL_MODE_NONE,
    .depthUse = DepthUse::ReadWrite,
};

constexpr ShaderSetup kModelParticle{
    .initializeRoot = &Root::InitializeForModelParticle,
    .inputLayout = ModelInputLayout,
    .vertexShader = L"ModelParticle.VS.hlsl",
    .pixelShader = nullptr,
    .scenePixelShader = L"ModelParticle.Scene.PS.hlsl",
    .cullMode = D3D12_CULL_MODE_NONE,
    .depthUse = DepthUse::ReadOnly,
};

constexpr ShaderSetup kTrail{
    .initializeRoot = &Root::InitializeForWorldTexture,
    .inputLayout = TrailInputLayout,
    .vertexShader = L"Trail.VS.hlsl",
    .pixelShader = nullptr,
    .scenePixelShader = L"Trail.Scene.PS.hlsl",
    .cullMode = D3D12_CULL_MODE_NONE,
    .depthUse = DepthUse::ReadOnly,
};

constexpr ShaderSetup kSkybox{
    .initializeRoot = &Root::InitializeForWorldTexture,
    .inputLayout = ModelInputLayout,
    .vertexShader = L"Skybox.VS.hlsl",
    .pixelShader = nullptr,
    .scenePixelShader = L"Skybox.Scene.PS.hlsl",
    .cullMode = D3D12_CULL_MODE_NONE, // 箱の中から見る
    .depthUse = DepthUse::ReadOnly,   // いつも一番奥
};

constexpr ShaderSetup kShadow{
    .initializeRoot = &Root::InitializeForShadow,
    .inputLayout = ModelInputLayout,
    .vertexShader = L"Shadow.VS.hlsl",
    .pixelShader = nullptr,
    .scenePixelShader = nullptr,
    .cullMode = D3D12_CULL_MODE_BACK,
    .depthUse = DepthUse::ShadowMap,
};

constexpr ShaderSetup kSkinningShadow{
    .initializeRoot = &Root::InitializeForSkinningShadow,
    .inputLayout = SkinnedModelInputLayout,
    .vertexShader = L"SkinningShadow.VS.hlsl",
    .pixelShader = nullptr,
    .scenePixelShader = nullptr,
    .cullMode = D3D12_CULL_MODE_BACK,
    .depthUse = DepthUse::ShadowMap,
};

/// @brief 全画面に描くポストエフェクトの設定。違うのはピクセルシェーダーだけ。
constexpr ShaderSetup PostEffectSetup(const wchar_t* pixelShader)
{
    return {
        .initializeRoot = &Root::InitializeForPostEffect,
        .inputLayout = nullptr,
        .vertexShader = L"FullScreen.VS.hlsl",
        .pixelShader = pixelShader,
        .scenePixelShader = nullptr,
        .cullMode = D3D12_CULL_MODE_BACK,
        .depthUse = DepthUse::None,
    };
}

/// @brief 描く色と描画先の色の混ぜ方。
struct BlendSetting {
    BOOL enable;
    D3D12_BLEND source;
    D3D12_BLEND destination;
};

/// @brief BlendMode と同じ順。
constexpr BlendSetting kBlendSettings[] = {
    {FALSE, D3D12_BLEND_ONE, D3D12_BLEND_ZERO},
    {TRUE, D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_INV_SRC_ALPHA},
    {TRUE, D3D12_BLEND_SRC_ALPHA, D3D12_BLEND_ONE},
};
static_assert(std::size(kBlendSettings) == kBlendModeCount);

/// @brief 深度バッファの設定。
struct DepthSetting {
    BOOL enable;
    D3D12_DEPTH_WRITE_MASK writeMask;
    D3D12_COMPARISON_FUNC compare;
    DXGI_FORMAT format;
};

/// @brief DepthUse と同じ順。
constexpr DepthSetting kDepthSettings[] = {
    {FALSE, D3D12_DEPTH_WRITE_MASK_ZERO, D3D12_COMPARISON_FUNC_LESS_EQUAL, DXGI_FORMAT_UNKNOWN},
    {TRUE, D3D12_DEPTH_WRITE_MASK_ZERO, D3D12_COMPARISON_FUNC_LESS_EQUAL, DXGI_FORMAT_D24_UNORM_S8_UINT},
    {TRUE, D3D12_DEPTH_WRITE_MASK_ALL, D3D12_COMPARISON_FUNC_LESS_EQUAL, DXGI_FORMAT_D24_UNORM_S8_UINT},
    {TRUE, D3D12_DEPTH_WRITE_MASK_ALL, D3D12_COMPARISON_FUNC_LESS, DXGI_FORMAT_D24_UNORM_S8_UINT},
};

/// @brief 描画先1枚分の混ぜ方。
D3D12_RENDER_TARGET_BLEND_DESC MakeTargetBlend(BlendMode blendMode, UINT8 writeMask)
{
    const BlendSetting& setting = kBlendSettings[static_cast<size_t>(blendMode)];
    D3D12_RENDER_TARGET_BLEND_DESC blend{};
    blend.BlendEnable = setting.enable;
    blend.SrcBlend = setting.source;
    blend.DestBlend = setting.destination;
    blend.BlendOp = D3D12_BLEND_OP_ADD;
    blend.SrcBlendAlpha = D3D12_BLEND_ONE;
    blend.DestBlendAlpha = D3D12_BLEND_ZERO;
    blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    blend.RenderTargetWriteMask = writeMask;
    return blend;
}

D3D12_SHADER_BYTECODE Bytecode(const Microsoft::WRL::ComPtr<IDxcBlob>& blob)
{
    return {blob->GetBufferPointer(), blob->GetBufferSize()};
}

} // namespace

/// @brief 1パイプラインの作り方。
struct PipelineSpec {
    PipelineId id;
    ShaderSetup shader;
    BlendMode blendMode = BlendMode::None;
    DXGI_FORMAT format = RenderTargetFormats::kBackBufferRenderTargetFormat;
    const wchar_t* computeShader = nullptr; // コンピュートパイプラインのときだけ入れる
};

namespace {

/// @brief コンピュートパイプラインの作り方を返す。
constexpr PipelineSpec ComputeSpec(PipelineId id, const wchar_t* shader)
{
    return {.id = id, .shader = {}, .computeShader = shader};
}

constexpr DXGI_FORMAT kBack = RenderTargetFormats::kBackBufferRenderTargetFormat;
constexpr DXGI_FORMAT kHdr = RenderTargetFormats::kSceneRenderTargetFormat;
constexpr DXGI_FORMAT kAmbientOcclusion = RenderTargetFormats::kAmbientOcclusionBufferFormat;
constexpr DXGI_FORMAT kMotionVector = RenderTargetFormats::kMotionVectorBufferFormat;

/// @brief すべてのパイプラインの作り方。上から順に作る。PipelineId と同じ順に並べる。
constexpr PipelineSpec kPipelineSpecs[] = {
    {PipelineId::ObjectNone, kObject},
    {PipelineId::ObjectAlpha, kObject, BlendMode::Normal},
    {PipelineId::ObjectAdd, kObject, BlendMode::Add},
    {PipelineId::ObjectNoneHdr, kObject, BlendMode::None, kHdr},
    {PipelineId::ObjectAlphaHdr, kObject, BlendMode::Normal, kHdr},
    {PipelineId::ObjectAddHdr, kObject, BlendMode::Add, kHdr},
    {PipelineId::ModelParticleHdr, kModelParticle, BlendMode::Add, kHdr},
    ComputeSpec(PipelineId::ParticleInitialize, L"ParticleInitialize.CS.hlsl"),
    ComputeSpec(PipelineId::ParticleEmit, L"ParticleEmit.CS.hlsl"),
    ComputeSpec(PipelineId::ParticleEmitBatch, L"ParticleEmitBatch.CS.hlsl"),
    ComputeSpec(PipelineId::ParticleUpdate, L"ParticleUpdate.CS.hlsl"),
    ComputeSpec(PipelineId::ParticleScan, L"ParticleScan.CS.hlsl"),
    ComputeSpec(PipelineId::ParticleCompact, L"ParticleCompact.CS.hlsl"),
    {PipelineId::BloomExtractHdr, PostEffectSetup(L"BloomExtract.PS.hlsl"), BlendMode::None, kHdr},
    {PipelineId::BloomBlurHHdr, PostEffectSetup(L"BloomBlurH.PS.hlsl"), BlendMode::None, kHdr},
    {PipelineId::BloomBlurVHdr, PostEffectSetup(L"BloomBlurV.PS.hlsl"), BlendMode::None, kHdr},
    {PipelineId::BloomComposite, PostEffectSetup(L"Composite.PS.hlsl"), BlendMode::Add},
    {PipelineId::ObjectPostComposite, PostEffectSetup(L"ObjectPostComposite.PS.hlsl"), BlendMode::Normal},
    {PipelineId::ObjectPostOutlineAdd, PostEffectSetup(L"ObjectPostOutlineAdd.PS.hlsl"), BlendMode::Add},
    {PipelineId::ObjectPostBloomAdd, PostEffectSetup(L"ObjectPostBloomAdd.PS.hlsl"), BlendMode::Add},
    {PipelineId::ObjectPostCompositeHdr, PostEffectSetup(L"ObjectPostComposite.PS.hlsl"), BlendMode::Normal, kHdr},
    {PipelineId::ObjectPostOutlineAddHdr, PostEffectSetup(L"ObjectPostOutlineAdd.PS.hlsl"), BlendMode::Add, kHdr},
    {PipelineId::ObjectPostBloomAddHdr, PostEffectSetup(L"ObjectPostBloomAdd.PS.hlsl"), BlendMode::Add, kHdr},
    {PipelineId::RandomHdr, PostEffectSetup(L"Random.PS.hlsl"), BlendMode::None, kHdr},
    {PipelineId::SsaoResolve, PostEffectSetup(L"SSAOResolve.PS.hlsl"), BlendMode::None, kAmbientOcclusion},
    {PipelineId::SsaoDenoise, PostEffectSetup(L"SSAODenoise.PS.hlsl"), BlendMode::None, kAmbientOcclusion},
    {PipelineId::SsrResolveHdr, PostEffectSetup(L"SSRResolve.PS.hlsl"), BlendMode::None, kHdr},
    {PipelineId::SsrDenoiseHdr, PostEffectSetup(L"SSRDenoise.PS.hlsl"), BlendMode::None, kHdr},
    {PipelineId::MotionVectorResolve, PostEffectSetup(L"MotionVectorResolve.PS.hlsl"), BlendMode::None, kMotionVector},
    {PipelineId::TemporalResolve, PostEffectSetup(L"TemporalResolve.PS.hlsl"), BlendMode::None, kHdr},
    {PipelineId::PhosphorPersistence, PostEffectSetup(L"PhosphorPersistence.PS.hlsl"), BlendMode::None, kHdr},
    {PipelineId::CrtPresent, PostEffectSetup(L"CrtPresent.PS.hlsl")},
    {PipelineId::BloomDownsampleHdr, PostEffectSetup(L"BloomDownsample.PS.hlsl"), BlendMode::None, kHdr},
    {PipelineId::Shadow, kShadow},
    {PipelineId::TrailHdr, kTrail, BlendMode::Add, kHdr},
    {PipelineId::SkyboxHdr, kSkybox, BlendMode::None, kHdr},
    {PipelineId::SkinningHdr, kSkinning, BlendMode::None, kHdr},
    {PipelineId::SkinningDoubleSidedHdr, kSkinningDoubleSided, BlendMode::None, kHdr},
    {PipelineId::SkinningShadow, kSkinningShadow},
};
static_assert(std::size(kPipelineSpecs) == static_cast<size_t>(PipelineId::Count));

/// @brief 3Dモデルとスプライトのパイプライン。BlendMode と同じ順。
struct ObjectPipelineIds {
    PipelineId backBuffer;
    PipelineId scene;
};

constexpr ObjectPipelineIds kObjectPipelines[] = {
    {PipelineId::ObjectNone, PipelineId::ObjectNoneHdr},
    {PipelineId::ObjectAlpha, PipelineId::ObjectAlphaHdr},
    {PipelineId::ObjectAdd, PipelineId::ObjectAddHdr},
};
static_assert(std::size(kObjectPipelines) == kBlendModeCount);

/// @brief 起動の1ステップ目にまとめて作るパイプラインの数。残りは1つずつ作る。
constexpr size_t kPipelinesInFirstStep = 3;

} // namespace

PipelineLibrary::PSO& PipelineLibrary::GetPSOObject(BlendMode blendMode)
{
    return GetPipeline(kObjectPipelines[static_cast<size_t>(blendMode)].backBuffer);
}

PipelineLibrary::PSO& PipelineLibrary::GetPSOObjectForScene(BlendMode blendMode)
{
    return GetPipeline(kObjectPipelines[static_cast<size_t>(blendMode)].scene);
}

void PipelineLibrary::Initialize(DirectXCommon* dxCommon)
{
    dxCommon_ = dxCommon;
    device_ = dxCommon->GetDevice();
    pipelineTask_ = BuildPipelines();
}

void PipelineLibrary::Release()
{
    pipelineTask_ = {}; // すべてのPSOが揃う前にタイトルが閉じられることがある。
}

void PipelineLibrary::CreateGraphicsPipeline(const PipelineSpec& spec)
{
    const ShaderSetup& shader = spec.shader;
    const bool writesSceneBuffers = spec.format == kSceneRenderTargetFormat && shader.scenePixelShader;
    const wchar_t* pixelShader = writesSceneBuffers ? shader.scenePixelShader : shader.pixelShader;

    const std::string pipelineName =
        PathToUtf8(pixelShader ? pixelShader : shader.vertexShader) + "/format=" + std::to_string(spec.format) +
        "/blend=" + std::to_string(static_cast<int>(spec.blendMode)) + (shader.cullMode == D3D12_CULL_MODE_NONE ? "/doubleSided" : "");
    StartupTrace::Scope pipelineScope("Pipeline.Prepare/" + pipelineName);
    StartupTrace::Count("pipeline.graphics.created");

    PSO& pso = GetPipeline(spec.id);
    {
        StartupTrace::Scope scope("Pipeline.RootSignature");
        (pso.root.*shader.initializeRoot)();
        pso.root.Create(device_);
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC& desc = pso.graphicsDesc;
    desc = {};
    desc.pRootSignature = pso.root.GetSignature().Get();

    // コンパイルに失敗したときは CompileShader の中で、理由を出して終える。
    pso.vertexShaderBlob = dxCommon_->CompileShader(ResourcePaths::EngineShader(shader.vertexShader), L"vs_6_0");
    desc.VS = Bytecode(pso.vertexShaderBlob);
    if (pixelShader) {
        pso.pixelShaderBlob = dxCommon_->CompileShader(ResourcePaths::EngineShader(pixelShader), L"ps_6_0");
        desc.PS = Bytecode(pso.pixelShaderBlob);
    }
    if (shader.inputLayout) {
        desc.InputLayout = shader.inputLayout();
    }

    desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    desc.RasterizerState.CullMode = shader.cullMode;

    const DepthSetting& depth = kDepthSettings[static_cast<size_t>(shader.depthUse)];
    desc.DepthStencilState.DepthEnable = depth.enable;
    desc.DepthStencilState.DepthWriteMask = depth.writeMask;
    desc.DepthStencilState.DepthFunc = depth.compare;
    desc.DSVFormat = depth.format;

    desc.BlendState.RenderTarget[0] = MakeTargetBlend(spec.blendMode, D3D12_COLOR_WRITE_ENABLE_ALL);
    if (shader.depthUse != DepthUse::ShadowMap) {
        desc.NumRenderTargets = 1;
        desc.RTVFormats[0] = spec.format;
    }
    if (writesSceneBuffers) {
        // 法線とマテリアルは、不透明な物だけが書く。混ぜると値が壊れるため。
        const bool isOpaque = spec.blendMode == BlendMode::None && shader.depthUse == DepthUse::ReadWrite;
        const D3D12_RENDER_TARGET_BLEND_DESC blend = MakeTargetBlend(BlendMode::None, isOpaque ? D3D12_COLOR_WRITE_ENABLE_ALL : 0);
        desc.BlendState.IndependentBlendEnable = TRUE;
        for (const DXGI_FORMAT format : {kNormalBufferFormat, kMaterialBufferFormat}) {
            desc.BlendState.RenderTarget[desc.NumRenderTargets] = blend;
            desc.RTVFormats[desc.NumRenderTargets] = format;
            ++desc.NumRenderTargets;
        }
    }

    desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    desc.SampleDesc.Count = 1;
    desc.SampleMask = D3D12_DEFAULT_SAMPLE_MASK;

    StartupTrace::Scope createScope("Pipeline.DriverGraphics/" + pipelineName);
    HRESULT hr = device_->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&pso.graphicsState));
    assert(SUCCEEDED(hr));
}

void PipelineLibrary::CreateComputePipeline(const PipelineSpec& spec)
{
    const std::string pipelineName = PathToUtf8(spec.computeShader);
    StartupTrace::Scope pipelineScope("Pipeline.Prepare/" + pipelineName);
    StartupTrace::Count("pipeline.compute.created");

    PSO& pso = GetPipeline(spec.id);
    pso.root.InitializeForComputeParticle();
    pso.root.Create(device_);
    pso.computeShaderBlob = dxCommon_->CompileShader(ResourcePaths::EngineShader(spec.computeShader), L"cs_6_0");
    pso.computeDesc = {};
    pso.computeDesc.pRootSignature = pso.root.GetSignature().Get();
    pso.computeDesc.CS = Bytecode(pso.computeShaderBlob);

    StartupTrace::Scope createScope("Pipeline.DriverCompute/" + pipelineName);
    HRESULT hr = device_->CreateComputePipelineState(&pso.computeDesc, IID_PPV_ARGS(&pso.computeState));
    assert(SUCCEEDED(hr));
}

void PipelineLibrary::CreateAll()
{
    StartupTrace::Scope scope("DirectXCommon.AllPipelines");
    while (!InitializeStep()) {
    }
}

bool PipelineLibrary::InitializeStep()
{
    if (pipelinesReady_) {
        return true;
    }
    StartupTrace::Scope scope("DirectXCommon.PipelineStep");
    pipelinesReady_ = pipelineTask_.Advance();
    if (pipelinesReady_) {
        StartupTrace::Mark("engine.pipelines_ready");
    }
    return pipelinesReady_;
}

InitializationTask PipelineLibrary::BuildPipelines()
{
    for (size_t index = 0; index < std::size(kPipelineSpecs); ++index) {
        const PipelineSpec& spec = kPipelineSpecs[index];
        if (spec.computeShader) {
            CreateComputePipeline(spec);
        } else {
            CreateGraphicsPipeline(spec);
        }
        if (index + 1 >= kPipelinesInFirstStep) {
            co_await std::suspend_always{};
        }
    }
}

HRESULT PipelineLibrary::CreateWithoutDepth(const PSO& source, Microsoft::WRL::ComPtr<ID3D12PipelineState>& result)
{
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = source.graphicsDesc;
    desc.DepthStencilState.DepthEnable = FALSE;
    desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    desc.DSVFormat = DXGI_FORMAT_UNKNOWN;
    return device_->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&result));
}

bool PipelineLibrary::InitializeTrailSceneNoDepthPipeline()
{
    if (trailSceneNoDepthPipeline_) {
        return true;
    }
    const PSO& source = GetPipeline(PipelineId::TrailHdr);
    if (!device_ || !source.graphicsState) {
        return false;
    }
    return SUCCEEDED(CreateWithoutDepth(source, trailSceneNoDepthPipeline_));
}

ID3D12PipelineState* PipelineLibrary::GetObjectScenePipeline(BlendMode blendMode, bool hasDepth)
{
    const PSO& source = GetPSOObjectForScene(blendMode);
    if (hasDepth) {
        return source.graphicsState.Get();
    }
    auto& pipeline = noDepthObjectPipelines_[static_cast<size_t>(blendMode)];
    if (!pipeline) {
        const HRESULT result = CreateWithoutDepth(source, pipeline);
        assert(SUCCEEDED(result));
        if (FAILED(result)) {
            return nullptr;
        }
    }
    return pipeline.Get();
}

} // namespace myEngine
