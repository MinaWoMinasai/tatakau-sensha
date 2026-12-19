#pragma once
#include "game/debug/session/DeveloperView.h"
#include "game/render/session/CameraShake.h"
#include "game/render/settings/NeonVisualSettings.h"
#include "game/render/settings/RunNeonLook.h"
#include "game/session/EditableValues.h"
#include "game/session/state/WorldResources.h"

namespace gameplay {
class PerformanceMonitor;
class SessionBootstrap;
class CombatFramePipeline;
class CombatFlow;
class GameplayQueries;
class GameplayRenderer;
class CombatEffects;
class StageNeonRenderer;
class PlayerAttackEffects;
class ActorNeonRenderer;
class ResourceNeonRenderer;
class LevelRuntime;
class GameplaySettings;
class GameplayHud;
class GameplayEditor;
class TitleDemoController;
class SurvivorRunController;
class RunCapture;
class RunVisualSettings;
class BossPresentation;

/// @brief 1回のプレイの部品をつなぐ。状態は各担当クラスが持ち、ほかのクラスは関数を通して読む。
struct GameWorld {
    /// @brief 全担当を同じワールドへ接続する。
    GameWorld();
    /// @brief 担当クラスと共有資源を解放する。
    ~GameWorld();
    GameWorld(const GameWorld&) = delete;
    GameWorld& operator=(const GameWorld&) = delete;

private:
    // 各担当クラスより先に作り、後に壊す。
    WorldResources resources_;

public:
    /// @brief 自機・敵・場・描画の資源。中身は使えるが、差し替えはできない。
    const WorldResources& resources = resources_;

    /// @brief 資源を作って入れる。使うのは、始めに1度だけ作る SessionBootstrap だけ。
    WorldResources& EditResources()
    {
        return resources_;
    }

    /// @brief 見た目の設定（設定ファイルとデバッグ画面が書き換える）。
    EditableValues<NeonVisualSettings> visuals;
    /// @brief ランごとのネオン管の見た目（SurvivorNeonLook が毎フレーム書き換える）。
    EditableValues<RunNeonLook> runLook;
    /// @brief 開発用の表示の切り替え。
    EditableValues<DeveloperView> developerView;
    CameraShake cameraShake;
    /// @brief 画面の演出（被弾・ダッシュ・撃破の、減速と色とゆがみ）。
    ScreenEffectDirector screenEffects;

    const std::unique_ptr<PerformanceMonitor> performanceMonitor;
    const std::unique_ptr<SessionBootstrap> sessionBootstrap;
    const std::unique_ptr<CombatFramePipeline> combatFramePipeline;
    const std::unique_ptr<CombatFlow> combatFlow;
    const std::unique_ptr<GameplayQueries> gameplayQueries;
    const std::unique_ptr<GameplayRenderer> gameplayRenderer;
    const std::unique_ptr<CombatEffects> combatEffects;
    const std::unique_ptr<StageNeonRenderer> stageNeonRenderer;
    const std::unique_ptr<PlayerAttackEffects> playerAttackEffects;
    const std::unique_ptr<ActorNeonRenderer> actorNeonRenderer;
    const std::unique_ptr<ResourceNeonRenderer> resourceNeonRenderer;
    const std::unique_ptr<LevelRuntime> levelRuntime;
    const std::unique_ptr<GameplaySettings> gameplaySettings;
    const std::unique_ptr<GameplayHud> gameplayHud;
    const std::unique_ptr<GameplayEditor> gameplayEditor;
    const std::unique_ptr<TitleDemoController> titleDemoController;
    const std::unique_ptr<SurvivorRunController> survivorRunController;
    const std::unique_ptr<RunCapture> runCapture;
    const std::unique_ptr<RunVisualSettings> runVisualSettings;
    const std::unique_ptr<BossPresentation> bossPresentation;
};
} // namespace gameplay
