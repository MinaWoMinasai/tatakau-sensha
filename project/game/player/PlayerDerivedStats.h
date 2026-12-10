#pragma once
#include <algorithm>

// アクターに依存しない実行時の値。Playerはソース互換の別名を持っている。
struct TankPlayerStats {
    float reloadSpeed = 10.0f;
    float bulletDamage = 1.0f;
    float bulletSpeed = 0.3f;
    float moveSpeed = 0.2f;
    float maxHp = 10000.0f;
    float staminaRecovery = 1.0f;
    float stamina = 3.0f;
    float maxStamina = 3.0f;
    float bodyDamage = 3.0f;
};

/// @brief 基礎性能を、使える範囲に収める。
/// @param minimumReloadFrames 装填にかかる時間の下限（60FPS のフレーム数）。
inline TankPlayerStats ClampPlayerStats(TankPlayerStats stats, float minimumReloadFrames)
{
    stats.maxHp = (std::max)(1.0f, stats.maxHp);
    stats.reloadSpeed = (std::max)({0.05f, minimumReloadFrames, stats.reloadSpeed});
    stats.bulletDamage = (std::max)(0.1f, stats.bulletDamage);
    stats.bulletSpeed = (std::max)(0.01f, stats.bulletSpeed);
    stats.moveSpeed = (std::max)(0.01f, stats.moveSpeed);
    stats.maxStamina = (std::max)(0.0f, stats.maxStamina);
    stats.stamina = (std::min)(stats.stamina, stats.maxStamina);
    return stats;
}

// 再計算には旧来の「最大HP増加分を回復する」規則がある。回復しないと明示した呼び出し側は、
// 切り出し前と同じく、この規則の後で直前のHPに戻し続ける。
inline int ResolvePlayerRecalculatedHp(int hp, int oldMaximum, int newMaximum, bool healToFull)
{
    const bool wasFullHp = oldMaximum > 0 && hp >= oldMaximum;
    return healToFull || wasFullHp ? newMaximum : (std::clamp)(hp, 0, newMaximum);
}
