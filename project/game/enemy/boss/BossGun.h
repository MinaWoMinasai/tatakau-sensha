#pragma once
#include "MathTypes.h"
#include <cstdint>

class AttackController;

namespace boss {
/// @brief 射撃の設定。bulletSpeedは60FPS基準の1フレーム当たり、cooldownは秒、spreadAngleDegは度で指定する。
struct AttackConfig {
    /// @brief 通常の発射方法。Sniperは照準方向を0度にした高速弾で、即時命中のレイ判定ではない。
    enum class Pattern {
        Spread = 0,
        Ring = 1,
        Sniper = 2,
        Alternating = 3,
    };
    float bulletSpeed = 0.4f;
    int bulletCount = 2;
    float spreadAngleDeg = 30.0f;
    float cooldown = 0.15f;
    uint32_t damage = 10;
    float bulletHp = 0.0f;
    float bulletPenetration = 0.0f;
    bool randomSpread = true;
    Pattern pattern = Pattern::Spread;

    /// @brief 値を、撃てる範囲に収めた設定を返す。
    AttackConfig Clamped() const;
};

/// @brief ボスのふつうの射撃。見えている間だけ待ち時間を進め、設定した撃ち方で撃つ。
class Gun {
public:
    /// @brief 設定を範囲に収めて使う。
    void SetConfig(const AttackConfig& config);
    const AttackConfig& GetConfig() const
    {
        return config_;
    }
    void SetDamage(uint32_t damage)
    {
        config_.damage = damage;
    }

    /// @brief 待ち時間を最大に戻し、左右の振り分けをやり直す。
    void Reset();
    /// @brief 待ち時間を進め、撃つ番なら true。遮られている間は撃たず、待ち時間を戻していく。
    bool Advance(bool targetVisible, float deltaTime);
    /// @brief origin から direction へ撃つ。
    void Fire(AttackController& attack, const myEngine::Vector3& origin, const myEngine::Vector3& direction);

private:
    AttackConfig config_{};
    float timer_ = 0.0f;
    int alternatingIndex_ = 0;
};
} // namespace boss
