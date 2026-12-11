#pragma once
#include "ExpGuardCombat.h"
#include "game/exp/role/ExpEnemyRole.h"

namespace expenemy {
/// @brief 離れて予告し、決まった間隔で一度だけ効果を出す役割の共通部分。効果は派生クラスが書く。
class SupportRole : public Role {
public:
    /// @brief 間隔と距離の値。
    struct Params {
        float period;
        float warning;
        float firstDelay;
        bool staggerFirst;
        float startDistance;
        float preferredDistance;
        float approachSpeed;
    };

    /// @brief 見た目の値。
    struct Look {
        myEngine::Vector4 signal;
        int sides;
        float effectRadius;
        bool markers; ///< 出てくる場所の印を付けるか。
    };

    SupportRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition, const Params& params, const Look& look);

    void AdvanceEffects(float deltaTime) override;
    void Draw(const RolePainter& painter) const override;
    bool IsAimLocked() const override;

protected:
    void Act(const Context& context) override;
    bool IsBraced() const override;

    /// @brief 効果を出してよいか。
    virtual bool CanPulse() const
    {
        return true;
    }

    /// @brief 予告が終わったとき、1回だけ呼ばれる。
    virtual void Pulse(const Context& context) = 0;

private:
    void DrawEffectRing(const RolePainter& painter) const;

    const Params& params_;
    const Look& look_;
    expguard::PulseCycle pulse_{};
    float flashTimer_ = 0.0f;
};

/// @brief 近くの自機の装置を妨害する。
class JammerRole final : public SupportRole {
public:
    JammerRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition);

protected:
    void Pulse(const Context& context) override;
};

/// @brief 突進する味方を召喚する。生成と登録は EnemyManager が行う。
class SummonerRole final : public SupportRole {
public:
    SummonerRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition);
    SummonLedger* GetSummons() override;

protected:
    bool CanPulse() const override;
    void Pulse(const Context& context) override;

private:
    SummonLedger summons_{};
};
} // namespace expenemy
