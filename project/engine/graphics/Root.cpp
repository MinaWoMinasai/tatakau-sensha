#include "Root.h"

namespace myEngine {

void Root::InitializeForObject()
{
    Begin(D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_PIXEL, 0);  // [0] マテリアル
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_VERTEX, 0); // [1] 変換行列
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 0);         // [2] 色のテクスチャ
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_PIXEL, 1);  // [3] 平行光源
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_PIXEL, 2);  // [4] カメラ
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_PIXEL, 3);  // [5] 点光源
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_VERTEX, 1); // [6] 影の行列
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 1);         // [7] シャドウマップ
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 2);         // [8] 環境マップ（キューブ）
    AddTexture(D3D12_SHADER_VISIBILITY_VERTEX, 3);        // [9] スキニングの行列。通常のモデルでは使わない。
    // [10] マテリアルのコピー。どの頂点シェーダーも参照しないが、後ろの番号を保つために枠だけ残している。
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_VERTEX, 2);
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 4); // [11] 法線マップ。無いモデルは平坦な法線のテクスチャを使う。
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 5); // [12] メタリック・ラフネス（glTF に合わせて G がラフネス、B がメタリック）
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 6); // [13] アンビエントオクルージョン（R）
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 7); // [14] 積分済みの BRDF
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 8); // [15] 拡散の環境光（キューブ）
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 9); // [16] 鏡面の環境光（キューブ）
    // [17] どのシェーダーも参照しないが、後ろの番号を保つために枠だけ残している。
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_VERTEX, 3);
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 10); // [18] 水面の光の模様。使わない物は黒のテクスチャを使う。

    AddLinearSampler(D3D12_TEXTURE_ADDRESS_MODE_WRAP, D3D12_FLOAT32_MAX);
    AddShadowSampler();
    Serialize();
}

void Root::InitializeForModelParticle()
{
    Begin(D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_PIXEL, 0); // [0] マテリアル
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_PIXEL, 1); // [1] 平行光源
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_PIXEL, 2); // [2] カメラ
    AddTexture(D3D12_SHADER_VISIBILITY_VERTEX, 1);       // [3] 1つずつの位置と色
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 0);        // [4] 色のテクスチャ
    AddLinearSampler(D3D12_TEXTURE_ADDRESS_MODE_WRAP, kTopMipOnly);
    Serialize();
}

void Root::InitializeForPostEffect()
{
    Begin(D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_PIXEL, 0); // [0] ポストエフェクトの設定
    // [1]〜[8] 入力の画像。並びは PostEffect::Slot と同じ。
    for (uint32_t slot = 0; slot < kPostEffectTextureCount; ++slot) {
        AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, slot);
    }
    AddLinearSampler(D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_FLOAT32_MAX);
    Serialize();
}

void Root::InitializeForShadow()
{
    Begin(D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_VERTEX, 0); // [0] 光源から見た行列
    Serialize();
}

void Root::InitializeForSkinningShadow()
{
    Begin(D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_VERTEX, 0); // [0] 光源から見た行列
    AddTexture(D3D12_SHADER_VISIBILITY_VERTEX, 3);        // [1] スキニングの行列
    Serialize();
}

void Root::InitializeForWorldTexture()
{
    Begin(D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_PIXEL, 0);  // [0] 色
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_VERTEX, 0); // [1] 変換行列
    AddTexture(D3D12_SHADER_VISIBILITY_PIXEL, 0);         // [2] 色のテクスチャ（スカイボックスはキューブマップ）
    AddLinearSampler(D3D12_TEXTURE_ADDRESS_MODE_WRAP, kTopMipOnly);
    Serialize();
}

void Root::InitializeForComputeParticle()
{
    Begin(D3D12_ROOT_SIGNATURE_FLAG_NONE);
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_ALL, 0); // [0]
    AddConstantBuffer(D3D12_SHADER_VISIBILITY_ALL, 1); // [1]
    // [2]〜[7] パーティクル・描画用のデータ・描画の引数・空き番号などのバッファ
    for (uint32_t shaderRegister = 0; shaderRegister < kParticleBufferCount; ++shaderRegister) {
        AddReadWriteBuffer(D3D12_SHADER_VISIBILITY_ALL, shaderRegister);
    }
    AddTexture(D3D12_SHADER_VISIBILITY_ALL, 0);                            // [8] 発生の要求、または事前に作った入力
    AddReadWriteBuffer(D3D12_SHADER_VISIBILITY_ALL, kParticleBufferCount); // [9] グループごとの生存数・死亡数と、詰める位置
    Serialize();
}

void Root::Begin(D3D12_ROOT_SIGNATURE_FLAGS flags)
{
    rootDescription_ = {};
    rootDescription_.Flags = flags;
    rootDescription_.pParameters = parameters_.data();
    rangeCount_ = 0;
}

D3D12_ROOT_PARAMETER& Root::AddParameter(D3D12_SHADER_VISIBILITY visibility)
{
    assert(rootDescription_.NumParameters < parameters_.size());
    D3D12_ROOT_PARAMETER& parameter = parameters_[rootDescription_.NumParameters++];
    parameter = {};
    parameter.ShaderVisibility = visibility;
    return parameter;
}

void Root::AddConstantBuffer(D3D12_SHADER_VISIBILITY visibility, uint32_t shaderRegister)
{
    D3D12_ROOT_PARAMETER& parameter = AddParameter(visibility);
    parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    parameter.Descriptor.ShaderRegister = shaderRegister;
}

void Root::AddTexture(D3D12_SHADER_VISIBILITY visibility, uint32_t shaderRegister)
{
    AddDescriptorTable(visibility, D3D12_DESCRIPTOR_RANGE_TYPE_SRV, shaderRegister);
}

void Root::AddReadWriteBuffer(D3D12_SHADER_VISIBILITY visibility, uint32_t shaderRegister)
{
    AddDescriptorTable(visibility, D3D12_DESCRIPTOR_RANGE_TYPE_UAV, shaderRegister);
}

void Root::AddDescriptorTable(D3D12_SHADER_VISIBILITY visibility, D3D12_DESCRIPTOR_RANGE_TYPE type, uint32_t shaderRegister)
{
    assert(rangeCount_ < ranges_.size());
    D3D12_DESCRIPTOR_RANGE& range = ranges_[rangeCount_++];
    range = {};
    range.RangeType = type;
    range.NumDescriptors = 1;
    range.BaseShaderRegister = shaderRegister;
    range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_ROOT_PARAMETER& parameter = AddParameter(visibility);
    parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameter.DescriptorTable.NumDescriptorRanges = 1;
    parameter.DescriptorTable.pDescriptorRanges = &range;
}

D3D12_STATIC_SAMPLER_DESC& Root::AddSampler(D3D12_FILTER filter, D3D12_TEXTURE_ADDRESS_MODE address)
{
    assert(rootDescription_.NumStaticSamplers < samplers_.size());
    rootDescription_.pStaticSamplers = samplers_.data();
    const UINT shaderRegister = rootDescription_.NumStaticSamplers++;
    D3D12_STATIC_SAMPLER_DESC& sampler = samplers_[shaderRegister];
    sampler = {};
    sampler.Filter = filter;
    sampler.AddressU = address;
    sampler.AddressV = address;
    sampler.AddressW = address;
    sampler.ShaderRegister = shaderRegister;
    sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    return sampler;
}

void Root::AddLinearSampler(D3D12_TEXTURE_ADDRESS_MODE address, float maxLod)
{
    D3D12_STATIC_SAMPLER_DESC& sampler = AddSampler(D3D12_FILTER_MIN_MAG_MIP_LINEAR, address);
    sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    sampler.MaxLOD = maxLod;
}

void Root::AddShadowSampler()
{
    // 範囲の外は白（影なし）として、深度を比べる。
    D3D12_STATIC_SAMPLER_DESC& sampler = AddSampler(D3D12_FILTER_COMPARISON_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_BORDER);
    sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    sampler.BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE;
}

void Root::Serialize()
{
    const HRESULT hr = D3D12SerializeRootSignature(&rootDescription_, D3D_ROOT_SIGNATURE_VERSION_1, &signatureBlob_, &errorBlob_);
    if (FAILED(hr)) {
        if (errorBlob_) {
            LogWrite log;
            log.Initialize();
            log.Log(reinterpret_cast<char*>(errorBlob_->GetBufferPointer()));
        }
        assert(false);
    }
}

void Root::Create(const Microsoft::WRL::ComPtr<ID3D12Device>& device)
{
    // バイナリをもとに生成
    HRESULT hr =
        device->CreateRootSignature(0, signatureBlob_->GetBufferPointer(), signatureBlob_->GetBufferSize(), IID_PPV_ARGS(&signature_));
    assert(SUCCEEDED(hr));
}

} // namespace myEngine
