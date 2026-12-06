#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// 実戦闘・カードの実演・描画を使わない回帰テストで共有する計算と状態。
// テクスチャやUI、実時間に依存する時計、GPU資源の確保はここへ持ち込まない。
namespace tankspecial {
// 敵の弾の耐久度の基準。
inline constexpr float kOrdinaryEnemyBulletHp = 6.0f;
inline constexpr float kBossEnemyBulletHp = 12.0f;
inline constexpr float kRailMaxChargeSeconds = 1.0f;
inline constexpr float kRailTapDamageScale = 0.65f;
inline constexpr float kRailChargeDamageGain = 4.35f;
inline constexpr float kRailTapSpeedScale = 1.8f;
inline constexpr float kRailChargeSpeedGain = 1.8f;
inline constexpr float kMinAbilityPower = 0.1f;
inline constexpr float kMaxAbilityPower = 5.0f;
inline constexpr float kRailRecoveryReloadScale = 0.8f;
inline constexpr float kRailMinRecoverySeconds = 0.12f;
inline constexpr float kRailMaxRecoverySeconds = 0.35f;

/// @brief レール砲の蓄積時間（秒）と押下継続状態を保持し、入力を離したときに発射用の時間を取り出す。
struct RailCharge {
    float seconds = 0.0f;
    bool held = false;

    /// @brief 蓄積時間を0秒にし、押下継続状態を解除する。
    void Reset()
    {
        seconds = 0;
        held = false;
    }

    /// @brief 押している間に蓄積し、離したときに蓄積時間を返して状態をリセットする。
    /// @param pressed 今回の更新で発射入力が押されているか。押下開始の瞬間だけを示す値ではない。
    /// @param dt 経過時間（秒）。負値は0として扱い、蓄積はkRailMaxChargeSecondsまでに制限する。
    /// @param ready チャージ・発射を受け付けられるか。falseなら入力によらずリセットする。
    /// @return 発射なしは-1。押下後に離した場合は蓄積時間（秒）。0秒も有効な発射結果。
    /// @note 弾の生成は呼び出し側で行う。最大時間まで押しても、離すまでは発射結果を返さない。
    float Step(bool pressed, float dt, bool ready)
    {
        if (!ready) {
            Reset();
            return -1.0f;
        }
        if (pressed) {
            // 入力を離すまで発射を保留する。dtが0でも押下履歴を残すので、離したときの0秒は有効。
            held = true;
            seconds = (std::min)(kRailMaxChargeSeconds, seconds + (std::max)(0.0f, dt));
            return -1.0f;
        }
        if (!held) {
            return -1.0f;
        }
        const float shot = seconds;
        Reset();
        return shot;
    }
};

/// @brief レール砲のダメージ倍率を返す。
/// @param charge 蓄積時間（秒）。計算では0～1に制限し、最大チャージ時間による正規化は行わない。
/// @param power チャージによる加算倍率の強さ。kMinAbilityPower～kMaxAbilityPowerに制限する。
inline float RailDamageScale(float charge, float power = 1)
{
    return kRailTapDamageScale +
           kRailChargeDamageGain * (std::clamp)(charge, 0.0f, 1.0f) * (std::clamp)(power, kMinAbilityPower, kMaxAbilityPower);
}

/// @brief レール砲の弾速倍率を返す。
/// @param charge 蓄積時間（秒）。計算では0～1に制限する。
inline float RailSpeedScale(float charge)
{
    return kRailTapSpeedScale + kRailChargeSpeedGain * (std::clamp)(charge, 0.0f, 1.0f);
}

/// @brief レール砲発射後、次のチャージを受け付けるまでの待ち時間（秒）を返す。
/// @param reload 基準の発射間隔（秒）。倍率を掛け、最小・最大の待ち時間に制限する。
inline float RailRecovery(float reload)
{
    return (std::clamp)(reload * kRailRecoveryReloadScale, kRailMinRecoverySeconds, kRailMaxRecoverySeconds);
}

/// @brief XY平面で点Pに最も近い線分AB上の位置を、AからBへの比率（0～1）で返す。
/// @note 線分の長さの2乗が0.00001以下なら、始点を表す0を返す。
inline float SegmentClosestFraction(float ax, float ay, float bx, float by, float px, float py)
{
    const float dx = bx - ax, dy = by - ay, len = dx * dx + dy * dy;
    return len > .00001f ? (std::clamp)(((px - ax) * dx + (py - ay) * dy) / len, 0.0f, 1.0f) : 0.0f;
}

/// @brief XY平面で線分ABと、中心P・半径radiusの円が接触するか判定する。境界の接触もtrue。
/// @param radius 円の半径。呼び出し側では非負の値を渡す。
inline bool SegmentTouches(float ax, float ay, float bx, float by, float px, float py, float radius)
{
    const float t = SegmentClosestFraction(ax, ay, bx, by, px, py);
    const float x = ax + (bx - ax) * t - px, y = ay + (by - ay) * t - py;
    return x * x + y * y <= radius * radius;
}

/// @brief XY平面で線分ABと軸平行の矩形が交差するか判定する。境界の接触もtrue。
/// @note 矩形は各軸のminがmax以下となる座標を渡す。
inline bool SegmentCrossesBox(float ax, float ay, float bx, float by, float minX, float minY, float maxX, float maxY)
{
    // 線分上の比率[0,1]を各軸の矩形内区間で絞り、共通区間が残るかを調べる。
    float nearT = 0, farT = 1;
    auto slab = [&](float start, float delta, float lo, float hi) {
        // この軸にほぼ動かない線分では、始点が軸の範囲内なら他方の軸の判定へ進める。
        if (std::abs(delta) < .00001f) {
            return start >= lo && start <= hi;
        }
        float a = (lo - start) / delta, b = (hi - start) / delta;
        if (a > b) {
            std::swap(a, b);
        }
        nearT = (std::max)(nearT, a);
        farT = (std::min)(farT, b);
        return nearT <= farT;
    };
    return slab(ax, bx - ax, minX, maxX) && slab(ay, by - ay, minY, maxY);
}

/// @brief 現在の残り秒数と、0～3秒に制限した要求秒数の大きい方を返す。現在値は制限しない。
inline float EmpDuration(float current, float requested)
{
    return (std::max)(current, (std::clamp)(requested, 0.0f, 3.0f));
}

} // namespace tankspecial
