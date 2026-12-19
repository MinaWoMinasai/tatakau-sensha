#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief StageNeonRendererの処理を担当し、同じプレイの共有状態を借用する。
class StageNeonRenderer {
public:
    explicit StageNeonRenderer(GameWorld& world) : world_(world) {}

    /// @brief ネオン格子描画パスを描画する。
    void DrawNeonGridPass(bool includeStageBlockOutlines = true);

    /// @brief ステージ地形ブロックネオン描画パスを描画する。
    void DrawStageBlockNeonPass();

    /// @brief 地形ブロックのネオンの輪郭を描画待ちに積む。
    void QueueStageBlockNeonOutlines();

private:
    GameWorld& world_;
};
} // namespace gameplay
