#pragma once
#include "ExpEnemyCombatCycle.h"
#include "game/exp/role/ExpEnemyRole.h"

namespace expenemy {
/// @brief 向きを固定して突進する役割。
class ChargerRole final : public Role {
public:
    ChargerRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition);

    void UpdateTelegraph(const Context& context) override;
    void Draw(const RolePainter& painter) const override;
    bool IsAimLocked() const override;
    bool IsRecovering() const override;
    bool IsDashing() const override;
    void Interrupt() override;
    bool OnTouchPlayer() override;

protected:
    void Act(const Context& context) override;

private:
    void DrawTelegraph(const RolePainter& painter) const;

    ExpEnemyCombatCycle cycle_{};
    float telegraphLength_ = 0.0f;
};
} // namespace expenemy
