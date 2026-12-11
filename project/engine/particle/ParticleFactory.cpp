#include "ParticleFactory.h"
#include "Calculation.h"
#include <algorithm>
#include <cmath>

namespace myEngine {

float ParticleFactory::Rand(float min, float max)
{
    return std::uniform_real_distribution<float>(min, max)(random_);
}

Vector3 ParticleFactory::Rand(const Vector3& min, const Vector3& max)
{
    return {Rand(min.x, max.x), Rand(min.y, max.y), Rand(min.z, max.z)};
}

Vector3 ParticleFactory::RandomUnitVector()
{
    const float z = Rand(-1.0f, 1.0f), angle = Rand(0.0f, 2.0f * kPi);
    const float radius = std::sqrt((std::max)(0.0f, 1.0f - z * z));
    return {radius * std::cos(angle), radius * std::sin(angle), z};
}

ParticleState ParticleFactory::Make(const ParticleEmitterConfig& config)
{
    ParticleState p;
    p.transform.translate = config.position;
    switch (config.emitterShape) {
    case EmitterShape::Sphere:
        p.transform.translate += RandomUnitVector() * Rand(0.0f, config.shapeSize.x);
        break;
    case EmitterShape::Box:
        p.transform.translate += Rand(config.shapeSize * -0.5f, config.shapeSize * 0.5f);
        break;
    case EmitterShape::Point:
    default:
        break;
    }

    p.velocity = Multiply(Rand(config.speedMin, config.speedMax), RandomUnitVector());
    p.acceleration = config.gravity;
    p.angularVelocity = Rand(Vector3{-5, -5, -5}, Vector3{5, 5, 5});
    p.lifeTime = Rand(config.lifeTimeMin, config.lifeTimeMax);
    p.currentTime = 0.0f;
    p.startScale = config.startScale;
    p.endScale = config.endScale;
    p.startScaleVector = Rand(config.startScaleMin, config.startScaleMax);
    p.endScaleVector = Rand(config.endScaleMin, config.endScaleMax);
    p.transform.scale = p.startScaleVector;
    p.transform.rotate = {0.0f, 0.0f, Rand(0.0f, 2.0f * kPi)};
    p.startColor = config.startColor;
    p.endColor = config.endColor;
    p.easingType = config.easingType;
    p.isBillboard = config.isBillboard;
    p.alignToVelocity = config.alignToVelocity;
    p.neonRadiance = config.neonRadiance;
    p.neonShape = config.neonShape;
    if (config.alignToVelocity && Length(p.velocity) > 0.0001f) {
        p.transform.rotate.z = std::atan2(p.velocity.y, p.velocity.x) - (kPi * 0.5f);
    }
    return p;
}

} // namespace myEngine
