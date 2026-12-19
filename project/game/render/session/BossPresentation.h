#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief BossPresentationの処理を担当し、同じプレイの共有状態を借用する。
class BossPresentation {
public:
    explicit BossPresentation(GameWorld& world) : world_(world) {}

    /// @brief ネオン表示のボスを更新する。
    void UpdateNeonBossVisual(float deltaTime);

    /// @brief ネオン表示のボスを使うかを返す。
    bool UseNeonBossVisual() const;
    /// @brief 無限の場で、宿敵を履帯戦車の形で描くか（計画書 p12 の E1）。真なら、3D のボスと前の丸いボス・モデルは描かない。
    bool UsesBossTank() const;

    /// @brief ネオン表示のボスを描画する。
    void DrawNeonBossVisual();

    /// @brief 3D のボスを作る（重いモデルを読む。履帯戦車の形で描くときは作らない）。
    void CreateModel();

    /// @brief ボスの頭を画面の上へ向けて置くか。
    void SetUpright(bool upright, float scale);

private:
    GameWorld& world_;
    // 演出は戦闘の状態を持たない。Enemyのスナップショットは衝突解決の後で使う。
    std::unique_ptr<NeonBossVisual> neonBossVisual_;
    BossVisualBridge bossVisualBridge_;
};
} // namespace gameplay
