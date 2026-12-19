#pragma once
#include "ExpEnemyMagazineCycle.h"
#include "game/exp/role/ExpEnemyRole.h"

struct ExpEnemyGunRole;

namespace expenemy {
/// @brief 弾倉を使って撃つ役割。好みの距離を保って横へ回り、種類によっては短いダッシュでかわす。
class GunRole : public Role {
public:
    GunRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition);

    void ReloadMagazine(int rounds, float reloadSeconds) override;
    void UpdateTelegraph(const Context& context) override;
    void Draw(const RolePainter& painter) const override;
    bool IsAimLocked() const override;
    bool IsRecovering() const override;
    bool IsDashing() const override;
    void Interrupt() override;

protected:
    void Act(const Context& context) override;
    bool CanTurn() const override;

private:
    /// @brief ダッシュの予告中または実行中か。この間は撃たず、弾倉の周期も止める。
    bool IsManeuvering() const;
    void TryStartDash(const Context& context);
    void AdvanceDash(const Context& context);
    void KeepDistance(const Context& context);
    void Fire(const Context& context);

    void DrawAmmo(const RolePainter& painter) const;
    void DrawTelegraph(const RolePainter& painter) const;
    void DrawReload(const RolePainter& painter) const;
    void DrawDash(const RolePainter& painter) const;
    void DrawMuzzleFlash(const RolePainter& painter) const;

    const ExpEnemyGunRole& params_;
    ExpEnemyMagazineCycle magazine_{};
    float dashCooldown_;
    float dashWarningTimer_ = 0.0f;
    float dashTimer_ = 0.0f;
    myEngine::Vector3 dashDirection_{};
    float muzzleFlashTimer_ = 0.0f;
    float telegraphLength_ = 0.0f;
};
} // namespace expenemy
