#pragma once
#include <algorithm>

// そのランの間だけの、自機の主砲の効果。空の値なら、元のゲームのルールは変わらない。
/// @brief ランで形態・武器から入る自機の主砲の効果を保持する。
struct TankRunModifiers {
    bool enabled = false;
    /// @brief 主砲の弾が壁で跳ね返る回数（反射砲）。0 なら跳ね返らない。
    int survivorWallBounces = 0;
    /// @brief 当てた敵に印を付け、次の弾で起爆する（形態の効果）。
    bool markDetonation = false;
    /// @brief 主砲の弾が近くの敵へ曲がる（誘導の武器）。
    bool homing = false;
    /// @brief 誘導の強さ（0.1〜5）。
    float homingPower = 1.0f;
};

/// @brief 誘導の弾が1秒に曲がる角度（ラジアン）を返す。誘導が無ければ0。
inline constexpr float TankHomingTurnRate(const TankRunModifiers& modifiers)
{
    if (!modifiers.enabled || !modifiers.homing) {
        return 0.0f;
    }
    const float p = modifiers.homingPower;
    return 1.6f * (p == p ? (std::clamp)(p, 0.1f, 5.0f) : 1.0f);
}

// アクターと、描画を使わない回帰テストで共有する。勢いは両方の軸で保つので、横向きの
// ダッシュは、動いている戦車の進路を急に切り替えずに曲げる。
/// @brief ダッシュの勢いを返す。
inline constexpr float TankDashMomentum(float previous, float direction, float speed)
{
    return previous * 0.20f + direction * speed;
}
