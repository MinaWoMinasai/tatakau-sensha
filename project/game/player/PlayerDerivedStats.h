#pragma once
#include <algorithm>
#include <array>
#include "TankRunModifiers.h"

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

/// @brief 強化1段階あたりの能力値の上昇率。
struct PlayerUpgradeRates {
    float staminaRecovery = 0.08f, maxHp = 0.10f, bodyDamage = 0.10f;
    float bulletSpeed = 0.08f, bulletDamage = 0.10f, reload = 0.07f, moveSpeed = 0.06f;
    float minimumReloadFrames = 3.0f;
};

// この境界を越えるのは合成に使う値だけ。ここではアクター、入力、
// リソース、UIへのアクセスは行わない。プロファイルはスタイル選択時にコピーする。
struct PlayerDerivedStatsInput {
    TankPlayerStats base{};
    std::array<int, 7> upgradeLevels{};
    PlayerUpgradeRates upgradeRates{};
    TankRunTuning runTuning{};
    bool runEnabled = false;
    float previousStamina = 3.0f;
};

// 合成順を保つ: クラスの基本値 -> 強化 -> ラン -> 範囲制限。
inline TankPlayerStats CalculatePlayerDerivedStats(const PlayerDerivedStatsInput& input)
{
    TankPlayerStats stats = input.base;
    stats.staminaRecovery *= 1.0f + input.upgradeRates.staminaRecovery * static_cast<float>(input.upgradeLevels[0]);
    stats.maxHp *= 1.0f + input.upgradeRates.maxHp * static_cast<float>(input.upgradeLevels[1]);
    stats.bodyDamage *= 1.0f + input.upgradeRates.bodyDamage * static_cast<float>(input.upgradeLevels[2]);
    stats.bulletSpeed *= 1.0f + input.upgradeRates.bulletSpeed * static_cast<float>(input.upgradeLevels[3]);
    stats.bulletDamage *= 1.0f + input.upgradeRates.bulletDamage * static_cast<float>(input.upgradeLevels[4]);
    stats.reloadSpeed *= (std::max)(0.05f, 1.0f - input.upgradeRates.reload * static_cast<float>(input.upgradeLevels[5]));
    stats.reloadSpeed = (std::max)(input.upgradeRates.minimumReloadFrames, stats.reloadSpeed);
    stats.moveSpeed *= 1.0f + input.upgradeRates.moveSpeed * static_cast<float>(input.upgradeLevels[6]);
    stats.bulletDamage *= input.runTuning.damage;
    stats.bulletSpeed *= input.runTuning.bulletSpeed;
    stats.reloadSpeed *= input.runTuning.reloadInterval;
    stats.moveSpeed *= input.runTuning.moveSpeed;
    stats.staminaRecovery *= input.runTuning.staminaRecovery;
    stats.maxHp *= input.runTuning.maxHp;
    stats.bodyDamage *= input.runTuning.bodyDamage;
    stats.maxStamina += input.runTuning.extraStamina;
    if (input.runEnabled) {
        stats.stamina = input.previousStamina;
    }
    stats.maxHp = (std::max)(1.0f, stats.maxHp);
    stats.reloadSpeed = (std::max)(0.05f, stats.reloadSpeed);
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