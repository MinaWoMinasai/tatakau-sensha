#include "CpuParticleSimulation.h"
#include "Calculation.h"
#include "DirectXCommon.h"
#include "Easing.h"
#include "SrvManager.h"
#include <algorithm>
#include <cmath>

namespace myEngine {
namespace {
float ApplyEasing(float t, EasingType type)
{
    t = std::clamp(t, 0.0f, 1.0f);
    switch (type) {
    case EasingType::EaseIn:
        return t * t;
    case EasingType::EaseOut:
        return 1.0f - ((1.0f - t) * (1.0f - t));
    case EasingType::Linear:
    default:
        return t;
    }
}

/// @brief カメラの方を向く行列を作る。
Matrix4x4 MakeBillboardMatrix(const Vector3& scale, const Vector3& rotate, const Vector3& translate, const Vector3& cameraPos)
{
    Vector3 toCamera = cameraPos - translate;
    if (Length(toCamera) < 0.0001f) {
        toCamera = {0.0f, 0.0f, -1.0f};
    }
    Vector3 forward = Normalize(toCamera);
    Vector3 up = {0.0f, 1.0f, 0.0f};
    if (std::fabs(Dot(forward, up)) > 0.98f) {
        up = {1.0f, 0.0f, 0.0f};
    }
    Vector3 right = Normalize(Cross(forward, up));
    up = Normalize(Cross(right, forward));

    const float c = std::cos(rotate.z);
    const float s = std::sin(rotate.z);
    Vector3 spunRight = right * c + up * s;
    Vector3 spunUp = up * c - right * s;

    Matrix4x4 result = MakeIdentity4x4();
    result.m[0][0] = spunRight.x * scale.x;
    result.m[0][1] = spunRight.y * scale.x;
    result.m[0][2] = spunRight.z * scale.x;
    result.m[1][0] = spunUp.x * scale.y;
    result.m[1][1] = spunUp.y * scale.y;
    result.m[1][2] = spunUp.z * scale.y;
    result.m[2][0] = forward.x * scale.z;
    result.m[2][1] = forward.y * scale.z;
    result.m[2][2] = forward.z * scale.z;
    result.m[3][0] = translate.x;
    result.m[3][1] = translate.y;
    result.m[3][2] = translate.z;
    return result;
}

/// @brief 進む向きに合わせる粒なら、画面の中での進む向きへ回す。それ以外は今の向きのまま。
Vector3 FaceVelocity(const ParticleState& particle, const Vector3& cameraPos)
{
    Vector3 rotate = particle.transform.rotate;
    const bool followsVelocity = particle.alignToVelocity || (particle.neonRadiance && particle.neonShape == NeonParticleShape::Spark);
    if (!particle.isBillboard || !followsVelocity || Length(particle.velocity) <= 0.0001f) {
        return rotate;
    }
    Vector3 toCamera = cameraPos - particle.transform.translate;
    if (Length(toCamera) < 0.0001f) {
        toCamera = {0.0f, 0.0f, -1.0f};
    }

    Vector3 forward = Normalize(toCamera);
    Vector3 up = {0.0f, 1.0f, 0.0f};
    if (std::fabs(Dot(forward, up)) > 0.98f) {
        up = {1.0f, 0.0f, 0.0f};
    }
    Vector3 right = Normalize(Cross(up, forward));
    up = Normalize(Cross(forward, right));

    float velocityX = Dot(particle.velocity, right);
    float velocityY = Dot(particle.velocity, up);
    if (std::fabs(velocityX) > 0.0001f || std::fabs(velocityY) > 0.0001f) {
        rotate.z = std::atan2(velocityY, velocityX) - (kPi * 0.5f);
    }
    return rotate;
}
} // namespace

void CpuParticleSimulation::Initialize(DirectXCommon& dxCommon, SrvManager& srvManager)
{
    srvManager_ = &srvManager;
    // 更新した行列を毎フレーム書き込むため Upload にする。
    instancingResource_ = dxCommon.CreateBufferResource(sizeof(ParticleRenderData) * kMaxParticles);
    instancingResource_->Map(0, nullptr, reinterpret_cast<void**>(&instancingData_));
    instancingSrv_ = srvManager.Allocate();
    srvManager.CreateSRVforStructuredBuffer(instancingSrv_, instancingResource_.Get(), kMaxParticles, sizeof(ParticleRenderData));
}

void CpuParticleSimulation::Emit(const ParticleEmitterConfig& config, const Vector3& position, uint32_t count)
{
    ParticleEmitterConfig placed = config;
    placed.position = position;
    std::vector<ParticleState> particles;
    particles.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        particles.push_back(factory_.Make(placed));
    }
    EmitBatch(particles);
}

void CpuParticleSimulation::EmitBatch(const std::vector<ParticleState>& particles)
{
    for (const ParticleState& particle : particles) {
        if (particles_.size() >= kMaxParticles) {
            particles_.erase(particles_.begin());
        }
        particles_.push_back(particle);
    }
}

void CpuParticleSimulation::Clear()
{
    particles_.clear();
    instanceCount_ = 0;
}

void CpuParticleSimulation::Update(float deltaTime, const ParticleView& view)
{
    if (!instancingData_) {
        return;
    }

    for (ParticleState& particle : particles_) {
        particle.currentTime += deltaTime;
        particle.velocity += particle.acceleration * deltaTime;
        if (particle.neonRadiance) {
            particle.velocity *= std::exp(-NeonParticleDrag(particle.neonShape) * deltaTime);
        }
        particle.transform.translate += particle.velocity * deltaTime;
        particle.transform.rotate += particle.angularVelocity * deltaTime;
    }

    std::erase_if(particles_, [](const ParticleState& active) {
        return active.currentTime >= active.lifeTime;
    });

    instanceCount_ = 0;
    for (const ParticleState& particle : particles_) {
        if (instanceCount_ >= kMaxParticles) {
            break;
        }

        float t = particle.lifeTime > 0.0f ? particle.currentTime / particle.lifeTime : 1.0f;
        float easedT = ApplyEasing(t, particle.easingType);
        const float scaleT = particle.neonRadiance ? t : easedT;
        Vector3 scale = Lerp(particle.startScaleVector, particle.endScaleVector, scaleT);
        Vector4 color = Lerp(particle.startColor, particle.endColor, particle.neonRadiance ? t : easedT);
        if (particle.neonRadiance) {
            const float fade = NeonParticleFade(t, particle.neonShape);
            color.w = particle.startColor.w + (particle.endColor.w - particle.startColor.w) * fade;
        }

        const Vector3 rotate = FaceVelocity(particle, view.cameraPosition);
        Matrix4x4 worldMatrix = particle.isBillboard ? MakeBillboardMatrix(scale, rotate, particle.transform.translate, view.cameraPosition)
                                                     : MakeAffineMatrix(scale, rotate, particle.transform.translate);
        Matrix4x4 worldInverseTransposeMatrix = Transpose(Inverse(worldMatrix));
        Matrix4x4 worldViewProjectionMatrix = Multiply(worldMatrix, view.viewProjection);

        instancingData_[instanceCount_].wvp = worldViewProjectionMatrix;
        instancingData_[instanceCount_].world = worldMatrix;
        instancingData_[instanceCount_].worldInverseTranspose = worldInverseTransposeMatrix;
        // この同次座標の要素は、シェーダーの通常の3x3では使われない。
        instancingData_[instanceCount_].worldInverseTranspose.m[3][3] =
            particle.neonRadiance ? 2.0f + static_cast<float>(particle.neonShape) : 1.0f;
        instancingData_[instanceCount_].color = color;
        ++instanceCount_;
    }
}

void CpuParticleSimulation::Draw(ID3D12GraphicsCommandList* commandList, UINT instancingRoot, UINT indexCount)
{
    srvManager_->SetGraphicsRootDescriptorTable(instancingRoot, instancingSrv_);
    commandList->DrawIndexedInstanced(indexCount, instanceCount_, 0, 0, 0);
}

} // namespace myEngine
