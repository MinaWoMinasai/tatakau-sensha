#include "ParticleEmitterConfig.h"
#include <algorithm>

namespace myEngine {

nlohmann::json ParticleEmitterConfig::ToJson() const
{
    return {{"position", {position.x, position.y, position.z}},
            {"speedMin", speedMin},
            {"speedMax", speedMax},
            {"lifeTimeMin", lifeTimeMin},
            {"lifeTimeMax", lifeTimeMax},
            {"gravity", {gravity.x, gravity.y, gravity.z}},
            {"startScale", startScale},
            {"endScale", endScale},
            {"startScaleMin", {startScaleMin.x, startScaleMin.y, startScaleMin.z}},
            {"startScaleMax", {startScaleMax.x, startScaleMax.y, startScaleMax.z}},
            {"endScaleMin", {endScaleMin.x, endScaleMin.y, endScaleMin.z}},
            {"endScaleMax", {endScaleMax.x, endScaleMax.y, endScaleMax.z}},
            {"startColor", {startColor.x, startColor.y, startColor.z, startColor.w}},
            {"endColor", {endColor.x, endColor.y, endColor.z, endColor.w}},
            {"modelPath", modelPath},
            {"emitterShape", static_cast<uint32_t>(emitterShape)},
            {"shapeSize", {shapeSize.x, shapeSize.y, shapeSize.z}},
            {"easingType", static_cast<uint32_t>(easingType)},
            {"isBillboard", isBillboard},
            {"alignToVelocity", alignToVelocity},
            {"neonRadiance", neonRadiance},
            {"neonShape", static_cast<uint32_t>(neonShape)}};
}

void ParticleEmitterConfig::FromJson(const nlohmann::json& j)
{
    auto readVector3 = [](const nlohmann::json& value, const Vector3& fallback) {
        if (!value.is_array() || value.size() < 3) {
            return fallback;
        }
        return Vector3{value[0].get<float>(), value[1].get<float>(), value[2].get<float>()};
    };
    auto readVector4 = [](const nlohmann::json& value, const Vector4& fallback) {
        if (!value.is_array() || value.size() < 4) {
            return fallback;
        }
        return Vector4{value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), value[3].get<float>()};
    };

    position = readVector3(j.value("position", nlohmann::json::array()), position);
    speedMin = j.value("speedMin", speedMin);
    speedMax = j.value("speedMax", speedMax);
    lifeTimeMin = j.value("lifeTimeMin", lifeTimeMin);
    lifeTimeMax = j.value("lifeTimeMax", lifeTimeMax);
    gravity = readVector3(j.value("gravity", nlohmann::json::array()), gravity);
    startScale = j.value("startScale", startScale);
    endScale = j.value("endScale", endScale);
    startScaleMin = readVector3(j.value("startScaleMin", nlohmann::json::array()), Vector3{startScale, startScale, startScale});
    startScaleMax = readVector3(j.value("startScaleMax", nlohmann::json::array()), Vector3{startScale, startScale, startScale});
    endScaleMin = readVector3(j.value("endScaleMin", nlohmann::json::array()), Vector3{endScale, endScale, endScale});
    endScaleMax = readVector3(j.value("endScaleMax", nlohmann::json::array()), Vector3{endScale, endScale, endScale});
    startColor = readVector4(j.value("startColor", nlohmann::json::array()), startColor);
    endColor = readVector4(j.value("endColor", nlohmann::json::array()), endColor);
    modelPath = j.value("modelPath", modelPath);
    emitterShape = static_cast<EmitterShape>(j.value("emitterShape", static_cast<uint32_t>(emitterShape)));
    shapeSize = readVector3(j.value("shapeSize", nlohmann::json::array()), shapeSize);
    easingType = static_cast<EasingType>(j.value("easingType", static_cast<uint32_t>(easingType)));
    isBillboard = j.value("isBillboard", isBillboard);
    alignToVelocity = j.value("alignToVelocity", alignToVelocity);
    neonRadiance = j.value("neonRadiance", neonRadiance);
    neonShape = static_cast<NeonParticleShape>((std::min)(5u, j.value("neonShape", static_cast<uint32_t>(neonShape))));
}

} // namespace myEngine
