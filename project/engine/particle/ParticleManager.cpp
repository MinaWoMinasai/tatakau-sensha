#include "ParticleManager.h"
#include "Camera.h"
#include "DebugCamera.h"
#include "DirectXCommon.h"
#include "Model.h"
#include "Object3dCommon.h"
#include "ParticleTypes.h"
#include "ResourcePaths.h"
#include "SrvManager.h"
#include "TextureManager.h"

namespace myEngine {
namespace {
// 粒を描くルートの番号。
enum DrawRoot : UINT {
    kRootMaterial = 0,
    kRootLight = 1,
    kRootCamera = 2,
    kRootInstancing = 3,
    kRootTexture = 4
};
} // namespace

ParticleManager* ParticleManager::GetInstance()
{
    static ParticleManager instance;
    return &instance;
}

void ParticleManager::Initialize(DirectXCommon* dxCommon, SrvManager* srvManager)
{
    dxCommon_ = dxCommon;
    CreateModel();
    CreateConstants();
    cpu_.Initialize(*dxCommon, *srvManager);
    gpu_.Initialize(*dxCommon, *srvManager, static_cast<UINT>(model_->GetModelData().indices.size()));
    library_.Load();
}

void ParticleManager::CreateModel()
{
    // 余白付きの四角形にすることで、PSが輪郭をピクセル幅で積分し、旧来の
    // ハードなラスタライズによる両面ストリップの外側に柔らかいハローを描ける。
    // 三角形自体の半径は1のままで、余白は見た目のためだけのもの。
    ModelData contourData{};
    contourData.vertices = {{{-1.22f, -0.86f, 0.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}},
                            {{-1.22f, 1.36f, 0.0f, 1.0f}, {0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
                            {{1.22f, -0.86f, 0.0f, 1.0f}, {1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}},
                            {{1.22f, 1.36f, 0.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}};
    contourData.indices = {0, 1, 2, 1, 3, 2};
    contourData.material.textureFilePath = ResourcePaths::DefaultWhiteTexture();
    model_ = std::make_unique<Model>();
    model_->InitializeFromModelData(dxCommon_, contourData);
}

void ParticleManager::CreateConstants()
{
    materialResource_ = dxCommon_->CreateBufferResource(sizeof(Material));
    Material* material = nullptr;
    materialResource_->Map(0, nullptr, reinterpret_cast<void**>(&material));
    *material = MakeDefaultMaterial();
    material->shininess = 1.0f;
    // Materialの28バイト目にある予約floatを手続きフレームの選択値として解釈するのはModelParticleだけ。
    // 共有の定数バッファのフィールドやオフセット、ルートのバインドは変更しない。
    material->padding = 1.0f;

    directionalLightResource_ = dxCommon_->CreateBufferResource(sizeof(DirectionalLight));
    DirectionalLight* light = nullptr;
    directionalLightResource_->Map(0, nullptr, reinterpret_cast<void**>(&light));
    light->color = {1.0f, 1.0f, 1.0f, 1.0f};
    light->direction = {0.0f, -1.0f, 0.0f};
    light->intensity = 1.0f;

    cameraResource_ = dxCommon_->CreateBufferResource(sizeof(CameraData));
    cameraResource_->Map(0, nullptr, reinterpret_cast<void**>(&cameraData_));
    cameraData_->worldPosition = {0.0f, 0.0f, 0.0f};
    cameraData_->padding = 0.0f;
}

void ParticleManager::Update(float deltaTime, Camera* camera, DebugCamera* debugCamera)
{
    if (!camera) {
        return;
    }
    neonEffects_.Update(*simulation_, deltaTime);

    const bool useDebugCamera = debugCamera && Object3dCommon::GetInstance()->GetIsDebugCamera();
    const ParticleView view{useDebugCamera ? debugCamera->GetViewProjectionMatrix() : camera->GetViewProjectionMatrix(),
                            useDebugCamera ? debugCamera->GetEyePosition() : camera->GetTranslate()};
    if (cameraData_) {
        cameraData_->worldPosition = view.cameraPosition;
    }
    simulation_->Update(deltaTime, view);
}

void ParticleManager::Draw()
{
    if (!dxCommon_ || !model_ || !simulation_->HasDrawable()) {
        return;
    }

    auto commandList = dxCommon_->GetList();
    const auto& pso = dxCommon_->GetPipeline(PipelineId::ModelParticleHdr); // SceneRT向けのModelParticlePSOを使用
    commandList->SetGraphicsRootSignature(pso.root.GetSignature().Get());
    commandList->SetPipelineState(pso.graphicsState.Get());
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    model_->BindMeshBuffers(commandList.Get());

    const ModelData& modelData = model_->GetModelData();
    commandList->SetGraphicsRootConstantBufferView(kRootMaterial, materialResource_->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(kRootLight, directionalLightResource_->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(kRootCamera, cameraResource_->GetGPUVirtualAddress());
    commandList->SetGraphicsRootDescriptorTable(kRootTexture,
                                                TextureManager::GetInstance()->GetSrvHandleGPU(modelData.material.textureFilePath));
    simulation_->Draw(commandList.Get(), kRootInstancing, static_cast<UINT>(modelData.indices.size()));
}

void ParticleManager::SetUseGpuUpdate(bool useGpuUpdate)
{
    if (IsUseGpuUpdate() == useGpuUpdate) {
        return;
    }
    cpu_.Clear();
    gpu_.Clear();
    if (useGpuUpdate) {
        simulation_ = &gpu_;
        gpu_.InitializeParticles();
    } else {
        simulation_ = &cpu_;
    }
}

void ParticleManager::Emit(const std::string& effectName, const Vector3& position, uint32_t count)
{
    if (const ParticleEmitterConfig* config = library_.Find(effectName); config && count > 0) {
        simulation_->Emit(*config, position, count);
    }
}

void ParticleManager::Emit(const myEngine::Particle& particle)
{
    ParticleState converted{};
    converted.transform = particle.transform;
    converted.startScaleVector = particle.transform.scale;
    converted.endScaleVector = {0.0f, 0.0f, 0.0f};
    converted.velocity = particle.velocity;
    converted.acceleration = particle.acceleration;
    converted.angularVelocity = particle.angularVelocity;
    converted.lifeTime = particle.lifeTime;
    converted.currentTime = particle.currentTime;
    converted.startScale = particle.transform.scale.x;
    converted.endScale = 0.0f;
    converted.startColor = particle.color;
    converted.endColor = {particle.color.x, particle.color.y, particle.color.z, 0.0f};
    converted.easingType = EasingType::Linear;
    converted.isBillboard = false;
    converted.alignToVelocity = false;

    simulation_->EmitBatch({converted});
}

void ParticleManager::EmitHitEffect(const Vector3& position)
{
    neonEffects_.EmitHit(*simulation_, position);
}

void ParticleManager::EmitNeonDeathEffect(const Vector3& position, const Vector4& primaryColor, const Vector4& secondaryColor,
                                          float strength, float shakeScale)
{
    neonEffects_.EmitDeath(*simulation_, position, primaryColor, secondaryColor, strength, shakeScale);
}

void ParticleManager::EmitNeonImpactEffect(const Vector3& position, const Vector3& impactNormal, const Vector4& color, uint32_t count)
{
    neonEffects_.EmitImpact(*simulation_, position, impactNormal, color, count);
}

void ParticleManager::EmitNeonMovementEffect(const Vector3& position, const Vector3& movementDirection)
{
    neonEffects_.EmitMovement(position, movementDirection);
}

} // namespace myEngine
