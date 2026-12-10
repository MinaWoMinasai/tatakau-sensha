// Playerの描画と見た目（本体・砲塔・ネオン表示の配置・透明度・残像やパーティクル・機体の見た目の表示用データ）。
#include "game/player/combat/PlayerSystems.h"
#include "FixedTimestep.h"
#include "game/player/actor/Player.h"
#include "game/weapon/CombatTypes.h"
#include "Player.h"
#include "game/player/PlayerMovement.h"
#include "game/enemy/visual/NeonDepthPlacement.h"
#include "StartupTrace.h"
#include "Stage.h"
#include "game/exp/ExpEnemy.h"
#include "game/enemy/actor/Enemy.h"
#include "game/exp/EnemyManager.h"
#include "Audio.h"
#include "game/ui/NeonTextEffect.h"
#include "ObjectPostEffect.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numbers>
#include <nlohmann/json.hpp>

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace {
/// @brief 係数を0〜1に制限し、2つのRGBA色を線形補間して返す。
myEngine::Vector4 LerpColor(const myEngine::Vector4& a, const myEngine::Vector4& b, float t)
{
    t = (std::clamp)(t, 0.0f, 1.0f);
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
}
} // namespace

void Player::Draw(bool drawBody)
{
    if (drawBody) {
        DrawBodyOnly();
    }
}

void Player::DrawBodyOnly()
{
    if (isDead_) {
        if (deathChargeTimer_ <= 0.0f) {
            return;
        }

        const float progress = 1.0f - deathChargeTimer_ / deathChargeDuration_;
        const float charge = progress * progress;
        myEngine::Transform chargeTransform = worldTransform_;
        chargeTransform.scale = worldTransform_.scale * (1.0f + charge * 0.65f);
        const myEngine::Vector4 savedColor = object_->GetColor();
        const bool savedLighting = object_->IsLightingEnabled();
        object_->SetTransform(chargeTransform);
        object_->SetLighting(false);
        object_->SetColor({2.4f, 2.4f, 2.4f, 1.0f});
        object_->Update();
        object_->Draw();
        object_->SetTransform(worldTransform_);
        object_->SetColor(savedColor);
        object_->SetLighting(savedLighting);
        object_->Update();
        return;
    }

    if (!isDead_) {
        // 無敵時間中は点滅

        if (invincibleTimer_ > 0.0f) {
            if (static_cast<int>(invincibleTimer_ * 10) % 5 == 0) {
                // 透明度を下げる
                SetVehicleAlpha(0.5f);
                if (damageFeedbackTimer_ > 0.0f) {
                    myEngine::Transform drawTransform = worldTransform_;
                    const float t = damageFeedbackTimer_ / damageFeedbackDuration_;
                    const float pulse = std::sin(t * 3.14159265f) * 0.10f;
                    drawTransform.scale = worldTransform_.scale * (1.0f + pulse);
                    object_->SetTransform(drawTransform);
                    object_->Update();
                }
                object_->Draw();
                DrawBarrels();
                return;
            }
        }
        SetVehicleAlpha(1.0f);
        if (damageFeedbackTimer_ > 0.0f) {
            myEngine::Transform drawTransform = worldTransform_;
            const float t = damageFeedbackTimer_ / damageFeedbackDuration_;
            const float pulse = std::sin(t * 3.14159265f) * 0.10f;
            drawTransform.scale = worldTransform_.scale * (1.0f + pulse);
            object_->SetTransform(drawTransform);
            object_->Update();
        }
        object_->Draw();
        DrawBarrels();
    }
}

void Player::InitializeBarrels()
{
    barrels_.clear();
    barrels_.reserve(mainGun_.barrels.size());
    for (const GunBarrelConfig& config : mainGun_.barrels) {
        BarrelModel barrel{};
        barrel.object = std::make_unique<myEngine::Object3d>();
        barrel.object->Initialize();
        barrel.object->SetModel("gunBarrel.obj");
        barrel.object->SetColor(myEngine::Vector4(0.48f, 0.86f, 0.22f, 1.0f));
        baseBarrelColor_ = myEngine::Vector4(0.48f, 0.86f, 0.22f, 1.0f);
        barrel.transform = myEngine::InitWorldTransform();
        barrel.transform.scale = config.scale;
        barrels_.push_back(std::move(barrel));
    }
}

void Player::UpdateBarrelLayout()
{
    if (barrels_.empty()) {
        return;
    }

    const myEngine::Vector3 forward = myEngine::NormalizeOr(dir_, myEngine::Vector3{1.0f, 0.0f, 0.0f});
    const myEngine::Vector3 right = {-forward.y, forward.x, 0.0f};
    const float recoilReturn = 0.055f;

    // barrels_ は主砲を替えるたびに作り直すので、数は mainGun_.barrels と同じ。
    for (size_t i = 0; i < barrels_.size(); ++i) {
        BarrelModel& barrel = barrels_[i];
        const GunBarrelConfig& barrelConfig = mainGun_.barrels[i];

        barrel.recoilOffset = (std::max)(0.0f, barrel.recoilOffset - recoilReturn * dt_ * myEngine::kFixedStepsPerSecond);
        barrel.muzzleFlashTimer = (std::max)(0.0f, barrel.muzzleFlashTimer - dt_);
        barrel.localOffset = forward * (barrelConfig.offset.x - barrel.recoilOffset) + right * barrelConfig.offset.y +
                             myEngine::Vector3{0.0f, 0.0f, barrelConfig.offset.z};
        barrel.transform.translate = worldTransform_.translate + barrel.localOffset;
        barrel.transform.rotate = worldTransform_.rotate;
        barrel.transform.rotate.z += barrelConfig.angleDeg * 3.1415926535f / 180.0f;
        barrel.transform.scale = barrelConfig.scale;
        barrel.object->SetTransform(barrel.transform);
        barrel.object->Update();
    }
}

void Player::DrawBarrels()
{
    for (BarrelModel& barrel : barrels_) {
        barrel.object->Draw();
    }
}

void Player::SetVehicleAlpha(float alpha)
{
    float flash = 0.0f;
    if (damageFeedbackTimer_ > 0.0f && damageFeedbackDuration_ > 0.0f) {
        const float t = damageFeedbackTimer_ / damageFeedbackDuration_;
        flash = t * t * 0.75f;
    }
    myEngine::Vector4 vehicleColor = LerpColor(baseVehicleColor_, {1.0f, 1.0f, 1.0f, baseVehicleColor_.w}, flash);
    vehicleColor.w = alpha;
    object_->SetColor(vehicleColor);
    for (BarrelModel& barrel : barrels_) {
        if (barrel.object) {
            myEngine::Vector4 barrelColor = LerpColor(baseBarrelColor_, {1.0f, 1.0f, 1.0f, baseBarrelColor_.w}, flash);
            barrelColor.w = alpha;
            barrel.object->SetColor(barrelColor);
        }
    }
}

void Player::SpawnParticles()
{
    myEngine::Vector3 center = GetWorldPosition();
    myEngine::ParticleManager::GetInstance()->EmitNeonDeathEffect(center, {1.45f, 1.30f, 0.72f, 1.0f}, {0.08f, 1.25f, 1.55f, 0.0f}, 1.0f);
    deathChargeTimer_ = deathChargeDuration_;
    deathEffectTimer_ = 1.85f;
}

void Player::UpdateParticles(float deltaTime)
{
    deathChargeTimer_ = (std::max)(0.0f, deathChargeTimer_ - deltaTime);
    deathEffectTimer_ -= deltaTime;
    if (deathEffectTimer_ <= 0.0f) {
        isExploding_ = false;
    }
}

void Player::SpawnAfterimage()
{
    myEngine::Vector3 position = GetWorldPosition();
    myEngine::Vector3 moveDirection = velocity_;
    moveDirection.z = 0.0f;
    if (myEngine::Length(moveDirection) > 0.001f) {
        position -= myEngine::Normalize(moveDirection) * 0.65f;
    }
    myEngine::ParticleManager::GetInstance()->Emit("DashDust", position, 1);
    myEngine::ParticleManager::GetInstance()->EmitNeonMovementEffect(position, moveDirection);
}

std::vector<Player::NeonBarrelLayout> Player::GetNeonBarrelLayouts() const
{
    std::vector<NeonBarrelLayout> layouts;
    layouts.reserve(mainGun_.barrels.size());
    for (size_t i = 0; i < mainGun_.barrels.size(); ++i) {
        const GunBarrelConfig& barrel = mainGun_.barrels[i];
        NeonBarrelLayout layout{};
        layout.offset = barrel.offset;
        layout.scale = barrel.scale;
        layout.angleRad = barrel.angleDeg * 3.1415926535f / 180.0f;
        layout.shape = barrel.shape;
        if (i < barrels_.size()) {
            layout.recoilOffset = barrels_[i].recoilOffset;
            layout.muzzleFlashRatio =
                kMuzzleFlashDuration > 0.0f ? (std::clamp)(barrels_[i].muzzleFlashTimer / kMuzzleFlashDuration, 0.0f, 1.0f) : 0.0f;
        }
        layouts.push_back(layout);
    }
    return layouts;
}

Player::NeonBodyLayout Player::GetNeonBodyLayout() const
{
    NeonBodyLayout layout{};
    layout.shape = mainGun_.bodyShape;
    return layout;
}

float Player::GetDamageFeedbackRatio() const
{
    if (damageFeedbackDuration_ <= 0.0f) {
        return 0.0f;
    }
    return (std::clamp)(damageFeedbackTimer_ / damageFeedbackDuration_, 0.0f, 1.0f);
}

