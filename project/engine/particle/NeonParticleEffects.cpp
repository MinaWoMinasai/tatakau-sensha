#include "NeonParticleEffects.h"
#include "Calculation.h"
#include "ParticleSimulation.h"
#include <algorithm>
#include <cmath>

namespace myEngine {

void NeonParticleEffects::EmitHit(ParticleSimulation& simulation, const Vector3& position)
{
    const ParticleEmitterConfig* base = library_.Find("HitSpark");
    if (!base) {
        return;
    }

    ParticleEmitterConfig config = *base;
    constexpr uint32_t kSparkCount = 18;
    const bool useOutline = mode_ != NeonTriangleEffectMode::LegacyModel;
    const bool useLegacy = mode_ != NeonTriangleEffectMode::Outline;
    std::vector<ParticleState> legacyParticles;
    legacyParticles.reserve(useLegacy ? kSparkCount : 0u);

    for (uint32_t i = 0; i < kSparkCount; ++i) {
        float angle = (2.0f * kPi * static_cast<float>(i) / static_cast<float>(kSparkCount)) + factory_.Rand(-0.18f, 0.18f);
        Vector3 radial = {std::cos(angle), std::sin(angle), 0.0f};
        Vector3 dir = Normalize(radial * factory_.Rand(0.45f, 1.0f) + factory_.RandomUnitVector() * factory_.Rand(0.55f, 1.15f));
        if (useLegacy) {
            ParticleState particle = factory_.Make(config);
            particle.velocity = dir * factory_.Rand(config.speedMin, config.speedMax);
            particle.transform.translate = position + factory_.Rand(Vector3{-0.18f, -0.18f, -0.04f}, Vector3{0.18f, 0.18f, 0.04f});
            particle.transform.rotate.z = angle - (kPi * 0.5f);
            particle.angularVelocity = {0.0f, 0.0f, factory_.Rand(-10.0f, 10.0f)};
            particle.startScaleVector *= 1.8f;
            particle.endScaleVector *= 1.8f;
            legacyParticles.push_back(particle);
        }
        if (!useOutline) {
            continue;
        }
        NeonTriangleEvent event{};
        event.position = position + factory_.Rand(Vector3{-0.18f, -0.18f, -0.04f}, Vector3{0.18f, 0.18f, 0.04f});
        event.velocity = dir * factory_.Rand(config.speedMin, config.speedMax);
        event.radius = factory_.Rand(0.12f, 0.28f);
        event.rotation = angle - (kPi * 0.5f);
        event.angularVelocity = factory_.Rand(-10.0f, 10.0f);
        event.lineWidth = factory_.Rand(0.03f, 0.055f);
        event.lifeTime = factory_.Rand(config.lifeTimeMin, config.lifeTimeMax);
        event.tiltRad = factory_.Rand(-0.95f, 0.95f);
        event.trailCopies = 0;
        event.isBillboard = false;
        event.color = config.startColor;
        triangles_.push_back(event);
    }
    simulation.EmitBatch(legacyParticles);
}

void NeonParticleEffects::EmitDeath(ParticleSimulation& simulation, const Vector3& position, const Vector4& primaryColor,
                                    const Vector4& secondaryColor, float strength, float shakeScale)
{
    strength = std::clamp(strength, 0.2f, 2.0f);
    // バーストの前に小さな着火点を1つだけ出す。重なり合っていた巨大な三角形の
    // チャージ演出の代わりで、対象の位置を見やすいまま保つ。
    const float size = 0.6f + strength * 0.65f;
    if (mode_ != NeonTriangleEffectMode::Outline) {
        ParticleEmitterConfig config{};
        config.position = position;
        config.gravity = {};
        config.lifeTimeMin = config.lifeTimeMax = 0.065f;
        config.startScaleMin = config.startScaleMax = {size * 0.20f, size * 0.20f, size * 0.20f};
        config.endScaleMin = config.endScaleMax = {size * 0.72f, size * 0.72f, size * 0.72f};
        config.startColor = {1.7f, 1.7f, 1.7f, 1.0f};
        config.endColor = {primaryColor.x, primaryColor.y, primaryColor.z, 0.0f};
        config.neonRadiance = true;
        config.neonShape = NeonParticleShape::Flash;
        config.isBillboard = true;
        ParticleState particle = factory_.Make(config);
        particle.velocity = particle.angularVelocity = {};
        simulation.EmitBatch({particle});
    }
    if (mode_ != NeonTriangleEffectMode::LegacyModel) {
        NeonTriangleEvent event{};
        event.position = position;
        event.radius = size * 0.20f;
        event.endRadius = size * 0.72f;
        event.lifeTime = 0.065f;
        event.color = {1.7f, 1.7f, 1.7f, 1.0f};
        event.shape = NeonParticleShape::Flash;
        event.isBillboard = true;
        triangles_.push_back(event);
    }
    pendingBursts_.push_back({position, primaryColor, secondaryColor, strength, 0.045f, (std::max)(0.0f, shakeScale)});
}

void NeonParticleEffects::EmitDeathBurst(ParticleSimulation& simulation, const Vector3& position, const Vector4& primaryColor,
                                         const Vector4& secondaryColor, float strength)
{
    const bool useOutline = mode_ != NeonTriangleEffectMode::LegacyModel;
    const bool useModel = mode_ != NeonTriangleEffectMode::Outline;
    const float size = 0.6f + strength * 0.65f;
    std::vector<ParticleState> particles;
    // どちらの描画モードも同じ動き・配色・シルエットを使う。
    auto emit = [&](NeonParticleShape shape, const Vector3& velocity, float startSize, float endSize, float life, float rotation,
                    float spin, const Vector4& color, bool billboard) {
        if (useModel) {
            ParticleEmitterConfig config{};
            config.position = position;
            config.gravity = {};
            config.lifeTimeMin = config.lifeTimeMax = life;
            config.startScaleMin = config.startScaleMax = {startSize, startSize, startSize};
            config.endScaleMin = config.endScaleMax = {endSize, endSize, endSize};
            config.startColor = color;
            config.endColor = {color.x * 0.65f, color.y * 0.65f, color.z * 0.65f, 0.0f};
            config.neonRadiance = true;
            config.neonShape = shape;
            config.isBillboard = billboard;
            ParticleState particle = factory_.Make(config);
            particle.velocity = velocity;
            particle.transform.rotate = {billboard ? 0.0f : factory_.Rand(-0.55f, 0.55f), 0.0f, rotation};
            particle.angularVelocity = {0.0f, 0.0f, spin};
            particles.push_back(particle);
        }
        if (useOutline) {
            NeonTriangleEvent event{};
            event.position = position;
            event.velocity = velocity;
            event.radius = startSize;
            event.endRadius = endSize;
            event.lifeTime = life;
            event.rotation = rotation;
            event.angularVelocity = spin;
            event.lineWidth = shape == NeonParticleShape::Ring ? 0.048f : 0.030f;
            event.color = color;
            event.shape = shape;
            event.isBillboard = billboard;
            event.tiltRad = billboard ? 0.0f : factory_.Rand(-0.55f, 0.55f);
            triangles_.push_back(event);
        }
    };
    const Vector4 white{1.8f, 1.8f, 1.8f, 1.0f};
    Vector4 ringColor = primaryColor;
    ringColor.w = 0.75f;
    emit(NeonParticleShape::Flash, {}, size * 0.80f, size * 2.35f, 0.14f, 0.0f, 0.0f, white, true);
    emit(NeonParticleShape::Ring, {}, size * 0.75f, size * 5.2f, 0.42f, 0.0f, 0.0f, ringColor, true);
    const uint32_t count = static_cast<uint32_t>(std::lround(16.0f + 24.0f * strength));
    for (uint32_t i = 0; i < count; ++i) {
        const float angle = 2.0f * kPi * static_cast<float>(i) / count + factory_.Rand(-0.13f, 0.13f);
        const Vector3 direction{std::cos(angle), std::sin(angle), factory_.Rand(-0.10f, 0.10f)};
        const bool spark = i % 4 == 0;
        const bool sliver = i % 4 == 1;
        const NeonParticleShape shape = spark ? NeonParticleShape::Spark : sliver ? NeonParticleShape::Sliver : NeonParticleShape::Shard;
        Vector4 color = i % 5 == 0 ? secondaryColor : primaryColor;
        color.w = spark ? 0.85f : 0.95f;
        const float radius = spark ? factory_.Rand(0.34f, 0.70f) : factory_.Rand(0.28f, 0.74f) * size;
        emit(shape, direction * (spark ? factory_.Rand(12.0f, 23.0f) : factory_.Rand(6.5f, 18.0f)), radius,
             radius * (spark ? 0.05f : 0.58f), spark ? factory_.Rand(0.12f, 0.23f) : factory_.Rand(0.56f, 1.12f),
             spark ? angle - kPi * 0.5f : factory_.Rand(0.0f, 2.0f * kPi), spark ? 0.0f : factory_.Rand(-8.0f, 8.0f), color, spark);
    }
    simulation.EmitBatch(particles);
}

void NeonParticleEffects::Update(ParticleSimulation& simulation, float deltaTime)
{
    for (PendingBurst& pending : pendingBursts_) {
        pending.timer -= deltaTime;
        if (pending.timer <= 0.0f) {
            EmitDeathBurst(simulation, pending.position, pending.primaryColor, pending.secondaryColor, pending.strength);
            if (pending.strength >= 0.75f) {
                pulses_.push_back({pending.position, pending.strength, pending.shake});
            }
        }
    }

    std::erase_if(pendingBursts_, [](const PendingBurst& pending) {
        return pending.timer <= 0.0f;
    });
}

void NeonParticleEffects::EmitImpact(ParticleSimulation& simulation, const Vector3& position, const Vector3& impactNormal,
                                     const Vector4& color, uint32_t count)
{
    const ParticleEmitterConfig* base = library_.Find("NeonImpactSpark");
    if (!base || count == 0) {
        return;
    }
    const bool useOutline = mode_ != NeonTriangleEffectMode::LegacyModel;
    const bool useLegacy = mode_ != NeonTriangleEffectMode::Outline;
    if (useLegacy) {
        ParticleEmitterConfig legacyConfig = *base;
        legacyConfig.position = position;
        legacyConfig.startColor = color;
        legacyConfig.endColor = {color.x * 0.35f, color.y * 0.35f, color.z * 0.35f, 0.0f};
        legacyConfig.startScaleMin *= 1.8f;
        legacyConfig.startScaleMax *= 1.8f;
        legacyConfig.endScaleMin *= 1.8f;
        legacyConfig.endScaleMax *= 1.8f;

        Vector3 legacyNormal = impactNormal;
        legacyNormal.z = 0.0f;
        legacyNormal = Length(legacyNormal) < 0.0001f ? Vector3{1.0f, 0.0f, 0.0f} : Normalize(legacyNormal);
        const Vector3 legacyTangent = {-legacyNormal.y, legacyNormal.x, 0.0f};
        std::vector<ParticleState> particles;
        particles.reserve(count);
        for (uint32_t i = 0; i < count; ++i) {
            ParticleState particle = factory_.Make(legacyConfig);
            Vector3 direction = legacyNormal * factory_.Rand(0.55f, 1.35f) + legacyTangent * factory_.Rand(-0.95f, 0.95f) +
                                Vector3{0.0f, 0.0f, factory_.Rand(-0.18f, 0.18f)};
            direction = Normalize(direction);
            particle.velocity = direction * factory_.Rand(legacyConfig.speedMin, legacyConfig.speedMax);
            particle.transform.translate += direction * factory_.Rand(0.0f, 0.18f);
            particle.transform.rotate.z = std::atan2(direction.y, direction.x) + factory_.Rand(-0.6f, 0.6f);
            particle.angularVelocity = {0.0f, 0.0f, i % 4 == 0 ? factory_.Rand(-8.0f, 8.0f) : 0.0f};
            particle.neonShape = i % 4 == 0 ? NeonParticleShape::Sliver : NeonParticleShape::Spark;
            particles.push_back(particle);
        }
        simulation.EmitBatch(particles);
    }
    if (!useOutline) {
        return;
    }

    ParticleEmitterConfig config = *base;
    config.position = position;
    config.startColor = color;
    config.endColor = {color.x * 0.35f, color.y * 0.35f, color.z * 0.35f, 0.0f};

    Vector3 normal = impactNormal;
    normal.z = 0.0f;
    if (Length(normal) < 0.0001f) {
        normal = {1.0f, 0.0f, 0.0f};
    } else {
        normal = Normalize(normal);
    }
    const Vector3 tangent = {-normal.y, normal.x, 0.0f};
    const uint32_t triangleCount = (std::min)(count, 18u);
    for (uint32_t i = 0; i < triangleCount; ++i) {
        Vector3 direction = normal * factory_.Rand(0.55f, 1.25f) + tangent * factory_.Rand(-0.85f, 0.85f);
        if (Length(direction) < 0.0001f) {
            direction = normal;
        }
        direction = Normalize(direction);
        NeonTriangleEvent event{};
        event.position = position + factory_.Rand(Vector3{-0.12f, -0.12f, -0.03f}, Vector3{0.12f, 0.12f, 0.03f});
        event.velocity = direction * factory_.Rand(5.5f, 14.0f);
        event.radius = i % 4 == 0 ? factory_.Rand(0.24f, 0.42f) : factory_.Rand(0.30f, 0.64f);
        event.endRadius = event.radius * 0.10f;
        event.shape = i % 4 == 0 ? NeonParticleShape::Sliver : NeonParticleShape::Spark;
        event.rotation = std::atan2(direction.y, direction.x) - kPi * 0.5f;
        event.angularVelocity = i % 4 == 0 ? factory_.Rand(-8.0f, 8.0f) : 0.0f;
        event.lineWidth = factory_.Rand(0.028f, 0.072f);
        event.lifeTime = factory_.Rand(0.18f, 0.46f);
        event.tiltRad = factory_.Rand(-0.85f, 0.85f);
        event.trailCopies = 0;
        event.isBillboard = false;
        event.color = color;
        triangles_.push_back(event);
    }
}

void NeonParticleEffects::EmitMovement(const Vector3& position, const Vector3& movementDirection)
{
    if (mode_ == NeonTriangleEffectMode::LegacyModel) {
        return;
    }
    Vector3 backward = movementDirection;
    backward.z = 0.0f;
    if (Length(backward) < 0.0001f) {
        backward = {0.0f, 1.0f, 0.0f};
    } else {
        backward = Normalize(backward) * -1.0f;
    }
    const Vector3 side = {-backward.y, backward.x, 0.0f};
    NeonTriangleEvent event{};
    event.position = position + side * factory_.Rand(-0.32f, 0.32f) + Vector3{0.0f, 0.0f, factory_.Rand(-0.08f, 0.08f)};
    event.velocity = backward * factory_.Rand(0.8f, 2.4f) + side * factory_.Rand(-1.2f, 1.2f);
    event.radius = factory_.Rand(0.10f, 0.22f);
    event.rotation = factory_.Rand(0.0f, kPi * 2.0f);
    event.angularVelocity = factory_.Rand(-5.0f, 5.0f);
    event.lineWidth = factory_.Rand(0.018f, 0.034f);
    event.lifeTime = factory_.Rand(0.16f, 0.30f);
    event.tiltRad = factory_.Rand(-1.0f, 1.0f);
    event.trailCopies = 0;
    event.isBillboard = false;
    event.color = {0.20f, 0.95f, 1.15f, 0.30f};
    triangles_.push_back(event);
}

} // namespace myEngine
