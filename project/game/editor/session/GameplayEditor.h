#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief GameplayEditorの処理を担当し、同じプレイの共有状態を借用する。
class GameplayEditor {
public:
    explicit GameplayEditor(GameWorld& world) : world_(world) {}

    /// @brief ゲームシーンのデバッグ用ImGuiを表示する。
    void DrawGameplayDebugUi();

    /// @brief レベルの敵AIと性能を調整する画面を表示する。
    void DrawLevelEditorBalanceLab(bool embedded = false);

    /// @brief レベルオブジェクトを現在の状態へ適用する。
    void ApplyLevelObject(const LevelObject& levelObject, bool allowBossSpawn);

    /// @brief レベル出現範囲を追加する。
    void AddLevelSpawnArea(const LevelSpawnArea& spawnArea);

    /// @brief レベル出現範囲からのオブジェクトを追加する。
    void AddLevelSpawnAreaFromObject(const LevelObject& levelObject);

    /// @brief HP比が開始閾値以下になった未発動ボス段階を配列順に適用し、追加配置を生成する。
    void UpdateLevelBossPhases();

    /// @brief ボス段階調整値を現在の状態へ適用する。
    void ApplyBossPhaseTuning(const LevelBossPhase& phase);

    /// @brief レベルの演出のプリセットを反映する。
    void ApplyLevelEffectPreset(const nlohmann::json& effectJson);

    /// @brief レベル編集のプレビューを描画待ちに積む。
    void QueueLevelEditorPreview();

    /// @brief レベルのオブジェクトのプレビューを描画待ちに積む。
    void QueueLevelObjectPreview(const LevelObject& levelObject, const myEngine::Vector4& color);

    /// @brief レベルの出現範囲のプレビューを描画待ちに積む。
    void QueueLevelSpawnAreaPreview(const LevelSpawnArea& spawnArea, const myEngine::Vector4& color);

    /// @brief 弾の状態をデバッグ用に画面へ重ねて表示する。
    void DrawBulletStatusDebugOverlay();

    /// @brief 弾の状態をデバッグ用の表で表示する。
    void DrawBulletStatusDebugTable();

private:
    // ゲームデバッグコンソールの中身（GameplayDebugConsole.cpp）。
    /// @brief 「概要」：fps と処理時間、当たり判定などの表示の切り替え。
    void DrawOverviewTab();

    /// @brief 「見た目」：文字・床と壁・ネオン・弾の軌跡。
    void DrawLookTab();

    /// @brief 文字の字体・縁・光り方。
    void DrawGameTextLook();

    /// @brief 床と壁の形・材質・照明。
    void DrawStageSurfaceLook();

    /// @brief 床の格子と、自機・敵・ブロックのネオンの線。
    void DrawNeonLook();

    /// @brief 弾の軌跡の太さ・色・長さ。
    void DrawBulletTrailLook();

    /// @brief 「ポスト」：画面の光と色の効果。
    void DrawPostTab();

    /// @brief 開発用のブルームの見比べと、画面の保存。
    void DrawBloomComparison();

    /// @brief 格子・弾の軌跡・パーティクルの光の強さ。
    void DrawGridAndTrailPost();

    /// @brief 死亡したときの画面の衝撃波。
    void DrawDeathPulsePost();

    /// @brief スロー中の自機の色と乱れ。
    void DrawSlowMotionPost();

    /// @brief 「ツール」：パーティクルの編集と弾の表など。
    void DrawToolsTab();

    GameWorld& world_;
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    unsigned developerGameCaptureNumber_ = 0;
    std::string developerGameCaptureDirectory_;
    char developerGameCaptureLabel_[64] = "game_bloom";
    bool selectNeonSkinnedPreviewTab_ = false;
#endif
};
} // namespace gameplay
