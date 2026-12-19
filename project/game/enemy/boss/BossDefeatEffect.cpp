#include "game/enemy/boss/BossDefeatEffect.h"
#include "Calculation.h"
#include "Object3d.h"
#include "ParticleManager.h"
#include <algorithm>
#include <cmath>

namespace boss {
namespace {
constexpr float kEffectSeconds = 2.0f;
constexpr float kChargeSeconds = 0.28f;
constexpr float kChargeScale = 0.18f;
constexpr float kChargeBrightness = 1.6f;
constexpr float kParticleSize = 1.35f;
constexpr myEngine::Vector3 kBodyColor{0.72f, 0.08f, 0.035f};
} // namespace

void DefeatEffect::Start(const myEngine::Vector3& position)
{
    myEngine::ParticleManager::GetInstance()->EmitNeonDeathEffect(position, {1.55f, 0.22f, 0.48f, 1.0f}, {1.30f, 0.92f, 0.18f, 0.0f},
                                                                  kParticleSize);
    playing_ = true;
    chargeTimer_ = kChargeSeconds;
    effectTimer_ = kEffectSeconds;
}

void DefeatEffect::Stop()
{
    playing_ = false;
    chargeTimer_ = effectTimer_ = 0.0f;
}

void DefeatEffect::Update(float deltaTime)
{
    if (!playing_) {
        return;
    }
    chargeTimer_ = (std::max)(0.0f, chargeTimer_ - deltaTime);
    effectTimer_ -= deltaTime;
    if (effectTimer_ <= 0.0f) {
        playing_ = false;
    }
}

void DefeatEffect::Draw(myEngine::Object3d& object, const myEngine::Transform& transform) const
{
    if (!playing_) {
        return;
    }
    const float progress = (std::clamp)(1.0f - chargeTimer_ / kChargeSeconds, 0.0f, 1.0f);
    const float charge = chargeTimer_ > 0.0f ? std::sin(progress * myEngine::kPi) : 0.0f;
    myEngine::Transform chargeTransform = transform;
    chargeTransform.scale = transform.scale * (1.0f + charge * kChargeScale);
    const myEngine::Vector4 savedColor = object.GetColor();
    const bool savedLighting = object.IsLightingEnabled();
    object.SetTransform(chargeTransform);
    object.SetLighting(false);
    object.SetColor({kBodyColor.x + (kChargeBrightness - kBodyColor.x) * charge, kBodyColor.y + (kChargeBrightness - kBodyColor.y) * charge,
                     kBodyColor.z + (kChargeBrightness - kBodyColor.z) * charge, savedColor.w});
    object.Update();
    object.Draw();
    object.SetTransform(transform);
    object.SetColor(savedColor);
    object.SetLighting(savedLighting);
    object.Update();
}
} // namespace boss
