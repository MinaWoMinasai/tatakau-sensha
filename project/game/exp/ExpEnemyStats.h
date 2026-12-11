#pragma once
#include <cstdint>

namespace tankcontent {
struct Enemy;
}

namespace expenemy {
/// @brief 接触ダメージと射撃・索敵の共通設定。間隔は秒、弾速は60FPS基準の1フレーム当たりの距離。
struct Balance {
    uint32_t contactDamage = 12;
    uint32_t shooterContactDamage = 20;
    uint32_t shooterBulletDamage = 15;
    float shooterDetectionRadius = 18.0f;
    float shooterTurnSpeed = 5.5f;
    float shooterFireInterval = 1.25f;
    float shooterBulletSpeed = 0.20f;

    /// @brief ダメージ・範囲・速度・間隔に、実装上の下限を適用した設定を返す。
    Balance Clamped() const;
};

/// @brief 個体ごとに上書きされた値（制作データ・召喚された個体）。上書きがなければ共通設定を使う。
struct AuthoredStats {
    bool enabled = false;
    uint32_t contactDamage = 0;
    uint32_t bulletDamage = 1;
    float moveSpeedScale = 1.0f;
    float fireIntervalScale = 1.0f;

    /// @brief 制作定義の値を、決めた範囲に収めて受け取る。
    static AuthoredStats From(const tankcontent::Enemy& definition);

    /// @brief 接触ダメージ。上書きがなければ fallback。
    uint32_t ContactDamageOr(uint32_t fallback) const
    {
        return enabled ? contactDamage : fallback;
    }

    /// @brief 弾のダメージ。上書きがなければ fallback。
    uint32_t BulletDamageOr(uint32_t fallback) const
    {
        return enabled ? bulletDamage : fallback;
    }
};
} // namespace expenemy
