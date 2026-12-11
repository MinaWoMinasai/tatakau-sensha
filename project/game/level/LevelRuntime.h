#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief LevelRuntimeの処理を担当し、同じプレイの共有状態を借用する。
class LevelRuntime {
public:
    explicit LevelRuntime(GameWorld& world) : world_(world) {}

    /// @brief レベルファイルを読み込む。
    bool LoadLevelFile(LevelData& outLevel) const;

    /// @brief レベルデータを再読込または再装填する。
    void ReloadLevelData(bool resetSpawnPositions);

    /// @brief Appliedレベルデータを消去する。
    void ClearAppliedLevelData();

    /// @brief レベルデータを現在の状態へ適用する。
    void ApplyLevelData(const LevelData& levelData);

    /// @brief レベル性能調整を現在の状態へ適用する。
    void ApplyLevelBalance(const nlohmann::json& balanceJson);

    /// @brief レベル項目を追加する。
    bool AddLevelItem(const LevelObject& levelObject);

    /// @brief レベル項目を更新する。
    void UpdateLevelItems();

    /// @brief レベル項目を描画する。
    void DrawLevelItems();

    /// @brief 今の場のデータ。
    const LevelData& GetLevelData() const
    {
        return currentLevelData_;
    }

    /// @brief ボスの段階と、もう始まったか。
    const std::vector<RuntimeBossPhase>& GetBossPhases() const
    {
        return levelBossPhases_;
    }

    /// @brief 場に置く飾りの物体を足す。
    void AddLevelVisual(LevelVisualObject visual)
    {
        levelItems_.push_back(std::move(visual));
    }

    /// @brief HP の割合が届いた、まだ始まっていない段階を、始まったことにして返す。
    std::vector<LevelBossPhase> TakeReachedBossPhases(float hpRate);

    /// @brief 調整した値を、今の場のデータに入れる（ゲームへ効かせるのは ApplyLevelBalance）。
    void SetBalance(const nlohmann::json& balance)
    {
        currentLevelData_.balance = balance;
    }

private:
    GameWorld& world_;
    LevelData currentLevelData_;
    std::vector<LevelVisualObject> levelItems_;
    std::vector<RuntimeBossPhase> levelBossPhases_;
};
} // namespace gameplay
