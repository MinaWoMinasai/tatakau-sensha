#pragma once
#include "ParticleEffectLibrary.h"
#include "ParticleFactory.h"
#include <utility>
#include <vector>

namespace myEngine {

class ParticleSimulation;

/// @brief 三角形パーティクルの描き方。
enum class NeonTriangleEffectMode : uint32_t {
    Outline = 0,
    LegacyModel = 1,
    Hybrid = 2
};

/// @brief 画面効果へ渡すパルスの強度・時間などを表す。
struct ScreenPulseEvent {
    Vector3 position{};
    float strength = 1.0f;
    /// @brief カメラのゆれの倍率（光と画面のゆがみには掛けない）。
    float shake = 1.0f;
};

/// @brief ネオン三角形の発生位置・色・動作を表す。
struct NeonTriangleEvent {
    Vector3 position{};
    Vector3 velocity{};
    float radius = 0.35f;
    float rotation = 0.0f;
    float angularVelocity = 0.0f;
    float lineWidth = 0.055f;
    float lifeTime = 0.35f;
    float tiltRad = 0.0f;
    uint32_t trailCopies = 0;
    bool isBillboard = false;
    NeonParticleShape shape = NeonParticleShape::Triangle;
    float endRadius = -1.0f;
    Vector4 color{1.0f, 0.4f, 1.0f, 1.0f};
};

/// @brief 命中・撃破・移動のネオンの演出。粒と、線で描く三角形と、画面の光の合図を組み合わせて出す。
class NeonParticleEffects {
public:
    NeonParticleEffects(ParticleFactory& factory, const ParticleEffectLibrary& library) : factory_(factory), library_(library) {}

    /// @brief 三角形パーティクルの描き方を決める。
    void SetMode(NeonTriangleEffectMode mode)
    {
        mode_ = mode;
    }

    /// @brief 命中の演出を出す。
    void EmitHit(ParticleSimulation& simulation, const Vector3& position);
    /// @brief 撃破の演出を出す。小さな着火点を出し、少し後に破裂させる。
    /// @param shakeScale 強い光のときに起きるカメラのゆれの倍率（光と画面のゆがみはそのまま）。
    void EmitDeath(ParticleSimulation& simulation, const Vector3& position, const Vector4& primaryColor, const Vector4& secondaryColor,
                   float strength, float shakeScale);
    /// @brief 衝撃の演出を、当たった面の向きへ出す。
    void EmitImpact(ParticleSimulation& simulation, const Vector3& position, const Vector3& impactNormal, const Vector4& color,
                    uint32_t count);
    /// @brief 移動の演出を、進む向きの後ろへ出す。
    void EmitMovement(const Vector3& position, const Vector3& movementDirection);
    /// @brief 待っている破裂を進め、時間が来たものを出す。
    void Update(ParticleSimulation& simulation, float deltaTime);

    /// @brief たまっている画面の光の合図を取り出す。
    std::vector<ScreenPulseEvent> ConsumePulses()
    {
        return std::exchange(pulses_, {});
    }

    /// @brief たまっている、線で描く三角形を取り出す。
    std::vector<NeonTriangleEvent> ConsumeTriangles()
    {
        return std::exchange(triangles_, {});
    }

private:
    /// @brief 少し待ってから出す、撃破の破裂。
    struct PendingBurst {
        Vector3 position{};
        Vector4 primaryColor{};
        Vector4 secondaryColor{};
        float strength = 1.0f;
        float timer = 0.28f;
        float shake = 1.0f;
    };

    /// @brief 撃破の破裂を、待たずにすぐ出す。
    void EmitDeathBurst(ParticleSimulation& simulation, const Vector3& position, const Vector4& primaryColor, const Vector4& secondaryColor,
                        float strength);

    ParticleFactory& factory_;
    const ParticleEffectLibrary& library_;
    NeonTriangleEffectMode mode_ = NeonTriangleEffectMode::Outline;
    std::vector<PendingBurst> pendingBursts_;
    std::vector<ScreenPulseEvent> pulses_;
    std::vector<NeonTriangleEvent> triangles_;
};

} // namespace myEngine
