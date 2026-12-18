#include "game/player/actor/PlayerLook.h"
#include "Calculation.h"
#include "Easing.h"
#include "ParticleManager.h"
#include "game/player/combat/PlayerWeapons.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr myEngine::Vector4 kBarrelColor{0.48f, 0.86f, 0.22f, 1.0f};

// 無敵の間の点滅：1秒を10こまに分け、5こまに1回うすくする。
constexpr float kBlinkSteps = 10.0f;
constexpr int kBlinkEvery = 5;
constexpr float kBlinkAlpha = 0.5f;

// 被弾。
constexpr float kDamagePulse = 0.10f;
constexpr float kDamageFlash = 0.75f;

// 倒れる演出。
constexpr float kDefeatChargeSeconds = 0.28f;
constexpr float kDefeatChargeScale = 0.65f;
constexpr myEngine::Vector4 kDefeatChargeColor{2.4f, 2.4f, 2.4f, 1.0f};

// 走る粒。
constexpr float kTrailInterval = 0.08f;
constexpr float kTrailDistance = 0.65f;

/// @brief 色を、明るさ flash のぶん白へ寄せ、透明度を付ける。
myEngine::Vector4 FlashColor(const myEngine::Vector4& base, float flash, float alpha)
{
    myEngine::Vector4 color = myEngine::LerpColor(base, {1.0f, 1.0f, 1.0f, base.w}, flash);
    color.w = alpha;
    return color;
}
} // namespace

void PlayerLook::Initialize(myEngine::Object3d* body)
{
    body_ = body;
    bodyColor_ = body_->GetColor();
}

void PlayerLook::RebuildBarrels(const std::vector<GunBarrelConfig>& barrels)
{
    barrels_.clear();
    barrels_.reserve(barrels.size());
    for (const GunBarrelConfig& config : barrels) {
        Barrel barrel{};
        barrel.object = std::make_unique<myEngine::Object3d>();
        barrel.object->Initialize();
        barrel.object->SetModel("gunBarrel.obj");
        barrel.object->SetColor(kBarrelColor);
        barrel.transform = myEngine::InitWorldTransform();
        barrel.transform.scale = config.scale;
        barrels_.push_back(std::move(barrel));
    }
}

void PlayerLook::PlaceBody(const myEngine::Transform& body)
{
    body_->SetTransform(body);
    body_->Update();
}

void PlayerLook::PlaceBarrels(const myEngine::Transform& body, const myEngine::Vector3& direction, const PlayerWeapons& weapons)
{
    const myEngine::Vector3 forward = myEngine::NormalizeOr(direction, {1.0f, 0.0f, 0.0f});
    const myEngine::Vector3 right{-forward.y, forward.x, 0.0f};
    // 砲塔は主砲を替えるたびに作り直すので、数は主砲の砲身と同じ。
    const std::vector<GunBarrelConfig>& configs = weapons.GetMainGun().barrels;
    for (size_t i = 0; i < barrels_.size(); ++i) {
        Barrel& barrel = barrels_[i];
        const GunBarrelConfig& config = configs[i];
        barrel.transform.translate = body.translate + forward * (config.offset.x - weapons.GetBarrelKick(i).recoil) +
                                     right * config.offset.y + myEngine::Vector3{0.0f, 0.0f, config.offset.z};
        barrel.transform.rotate = body.rotate;
        barrel.transform.rotate.z += myEngine::ToRadians(config.angleDeg);
        barrel.transform.scale = config.scale;
        barrel.object->SetTransform(barrel.transform);
        barrel.object->Update();
    }
}

void PlayerLook::Draw(const myEngine::Transform& body, float invincibleSeconds, float feedback)
{
    const bool blinking = invincibleSeconds > 0.0f && static_cast<int>(invincibleSeconds * kBlinkSteps) % kBlinkEvery == 0;
    ApplyColor(blinking ? kBlinkAlpha : 1.0f, feedback * feedback * kDamageFlash);
    if (feedback > 0.0f) {
        // 当たった瞬間、少しふくらむ。
        myEngine::Transform pulsed = body;
        pulsed.scale = body.scale * (1.0f + std::sin(feedback * myEngine::kPi) * kDamagePulse);
        PlaceBody(pulsed);
    }
    body_->Draw();
    for (const Barrel& barrel : barrels_) {
        barrel.object->Draw();
    }
}

void PlayerLook::ApplyColor(float alpha, float flash)
{
    body_->SetColor(FlashColor(bodyColor_, flash, alpha));
    for (const Barrel& barrel : barrels_) {
        barrel.object->SetColor(FlashColor(kBarrelColor, flash, alpha));
    }
}

void PlayerLook::DrawDefeat(const myEngine::Transform& body)
{
    if (defeatTimer_ <= 0.0f) {
        return;
    }
    const float progress = 1.0f - defeatTimer_ / kDefeatChargeSeconds;
    myEngine::Transform charged = body;
    charged.scale = body.scale * (1.0f + progress * progress * kDefeatChargeScale);
    const myEngine::Vector4 savedColor = body_->GetColor();
    const bool savedLighting = body_->IsLightingEnabled();
    body_->SetLighting(false);
    body_->SetColor(kDefeatChargeColor);
    PlaceBody(charged);
    body_->Draw();
    body_->SetColor(savedColor);
    body_->SetLighting(savedLighting);
    PlaceBody(body);
}

void PlayerLook::StartDefeat(const myEngine::Vector3& position)
{
    myEngine::ParticleManager::GetInstance()->EmitNeonDeathEffect(position, {1.45f, 1.30f, 0.72f, 1.0f}, {0.08f, 1.25f, 1.55f, 0.0f}, 1.0f);
    defeatTimer_ = kDefeatChargeSeconds;
}

void PlayerLook::UpdateDefeat(float deltaTime)
{
    defeatTimer_ = (std::max)(0.0f, defeatTimer_ - deltaTime);
}

void PlayerLook::UpdateTrail(bool running, const myEngine::Vector3& position, const myEngine::Vector3& velocity, float deltaTime)
{
    trailTimer_ = running ? trailTimer_ - deltaTime : 0.0f;
    if (!running || trailTimer_ > 0.0f) {
        return;
    }
    trailTimer_ = kTrailInterval;
    const myEngine::Vector3 flat{velocity.x, velocity.y, 0.0f};
    const myEngine::Vector3 behind = position - myEngine::NormalizeOr(flat, {}, 0.001f) * kTrailDistance;
    myEngine::ParticleManager::GetInstance()->Emit("DashDust", behind, 1);
    myEngine::ParticleManager::GetInstance()->EmitNeonMovementEffect(behind, flat);
}
