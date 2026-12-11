#pragma once
#include "ExpGuardCombat.h"
#include "game/exp/role/ExpEnemyRole.h"

namespace expenemy {
/// @brief 近づいて、予告してから斬る役割。
class BladeRole final : public Role {
public:
    BladeRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition);

    void Draw(const RolePainter& painter) const override;
    bool IsAimLocked() const override;
    bool IsRecovering() const override;

protected:
    void Act(const Context& context) override;
    bool IsBraced() const override;

private:
    void TryHitPlayer(const Context& context);
    /// @brief 刃を構える角度。予告中は引き、攻撃中は振り、隙の間は横に構える。
    float BladeAngle() const;
    /// @brief 斬る範囲の予告と、振った跡。
    void DrawSwing(const RolePainter& painter, float bladeAngle) const;

    expguard::BladeCycle cycle_{};
};
} // namespace expenemy
