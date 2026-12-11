#pragma once
#include <cstdint>

namespace boss {
/// @brief 捕食で回復・成長する条件と、獲物を追う距離の設定。距離はワールド単位。
struct GrowthConfig {
    bool expEnemyHostile = false;
    uint32_t expEnemyContactDamage = 12;
    int healOnExpEnemyKill = 30;
    int killsPerLevel = 3;
    int maxHpGainPerLevel = 20;
    uint32_t damageGainPerLevel = 2;
    bool levelingModeEnabled = true;
    float levelingEnterPlayerDistance = 24.0f;
    float levelingExitPlayerDistance = 16.0f;
    float levelingSearchRadius = 80.0f;
    float aimTurnHalfSeconds = 1.0f;

    /// @brief 値を使える範囲に収めた設定を返す。
    GrowthConfig Clamped() const;
    /// @brief 自機が遠い間、経験値の敵を狩りに行く設定か。
    bool CanHunt() const
    {
        return expEnemyHostile && levelingModeEnabled;
    }
};

/// @brief 経験値の敵を倒して回復し、決まった数ごとにレベルが上がる。回復と最大HPの伸びには上限がある。
class Growth {
public:
    /// @brief 設定を範囲に収めて使う。
    void SetConfig(const GrowthConfig& config)
    {
        config_ = config.Clamped();
    }
    const GrowthConfig& GetConfig() const
    {
        return config_;
    }

    /// @brief 最大HP maxHp の遭遇戦を、レベル1から始める。
    void Reset(int maxHp);
    /// @brief 1体倒した。hp と maxHp を増やす。
    /// @return レベルが上がったら true。
    bool RegisterKill(uint32_t expValue, int& hp, int& maxHp);

    int GetLevel() const
    {
        return level_;
    }
    uint32_t GetExp() const
    {
        return exp_;
    }

private:
    void Heal(int amount, int& hp, int maxHp);

    GrowthConfig config_{};
    int level_ = 1;
    int kills_ = 0;
    uint32_t exp_ = 0;
    // 遭遇戦の始めの最大HP（成長の上限の基準）と、捕食で回復できる残りの量。
    int baseMaxHp_ = 200;
    int healBudget_ = 100;
};
} // namespace boss
