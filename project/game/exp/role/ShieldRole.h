#pragma once
#include "game/exp/role/GunRole.h"

namespace expenemy {
/// @brief 撃ちながら正面に盾を構える役割の共通部分。盾の重さで、ゆっくりしか向きを変えられない。
class ShieldRole : public GunRole {
public:
    using GunRole::GunRole;

    void AdvanceEffects(float deltaTime) override;
    void Draw(const RolePainter& painter) const override;

protected:
    myEngine::Vector3 TurnTo(const myEngine::Vector3& aim, const myEngine::Vector3& desired, float deltaTime) const override;

    /// @brief 盾で受けた。光らせ、まだ光っていなければ normal の向きの位置に火花を出す。
    void Flash(const myEngine::Vector3& sparkPosition, const myEngine::Vector3& normal, const myEngine::Vector4& sparkColor);
    /// @brief 盾の張り出す角度（片側）。
    virtual float HalfAngle() const = 0;
    /// @brief 盾の色。flash は受けた直後の光の残り（0〜1）。
    virtual myEngine::Vector4 ShieldColor(float flash) const = 0;

private:
    float flashTimer_ = 0.0f;
};

/// @brief 正面のダメージを減らす盾。
class ShieldGuardRole final : public ShieldRole {
public:
    using ShieldRole::ShieldRole;
    uint32_t ReduceDamage(uint32_t amount, const Hit& hit, bool melee) override;

protected:
    float HalfAngle() const override;
    myEngine::Vector4 ShieldColor(float flash) const override;
};

/// @brief 正面の弾を跳ね返す装甲。
class ReflectArmorRole final : public ShieldRole {
public:
    using ShieldRole::ShieldRole;
    bool TryReflect(const Hit& hit) override;

protected:
    float HalfAngle() const override;
    myEngine::Vector4 ShieldColor(float flash) const override;
};
} // namespace expenemy
