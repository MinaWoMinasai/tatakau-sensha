#pragma once
#include "game/debug/session/DeveloperView.h"
#include "game/render/session/CameraShake.h"
#include "game/render/settings/NeonVisualSettings.h"
#include "game/render/settings/RunNeonLook.h"
#include "game/session/EditableValues.h"
#include "game/session/state/TitleDemoState.h"
#include "game/session/state/RunSessionState.h"
#include "game/session/state/WorldResources.h"
#include "game/session/state/CombatUiState.h"
#include "game/session/state/NeonPresentationState.h"
#include "game/session/state/ValidationState.h"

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

/// @brief 1回のプレイが所有する共有資源と実行状態。処理は各担当クラスが行う。
struct GameWorld {
    /// @brief 全担当を同じワールドへ接続する。
    GameWorld();
    /// @brief 担当クラスと共有資源を解放する。
    ~GameWorld();
    GameWorld(const GameWorld&) = delete;
    GameWorld& operator=(const GameWorld&) = delete;
    TitleDemoState demo;
    RunSessionState run;
    WorldResources resources;
    CombatUiState combat;
    NeonPresentationState presentation;
    ValidationState validation;
    /// @brief 見た目の設定（設定ファイルとデバッグ画面が書き換える）。
    EditableValues<NeonVisualSettings> visuals;
    /// @brief ランごとのネオン管の見た目（SurvivorNeonLook が毎フレーム書き換える）。
    EditableValues<RunNeonLook> runLook;
    /// @brief 開発用の表示の切り替え。
    EditableValues<DeveloperView> developerView;
    CameraShake cameraShake;

    std::unique_ptr<PerformanceMonitor> performanceMonitor;
    std::unique_ptr<SessionBootstrap> sessionBootstrap;
    std::unique_ptr<CombatFramePipeline> combatFramePipeline;
    std::unique_ptr<CombatFlow> combatFlow;
    std::unique_ptr<GameplayQueries> gameplayQueries;
    std::unique_ptr<GameplayRenderer> gameplayRenderer;
    std::unique_ptr<CombatEffects> combatEffects;
    std::unique_ptr<StageNeonRenderer> stageNeonRenderer;
    std::unique_ptr<PlayerAttackEffects> playerAttackEffects;
    std::unique_ptr<ActorNeonRenderer> actorNeonRenderer;
    std::unique_ptr<ResourceNeonRenderer> resourceNeonRenderer;
    std::unique_ptr<LevelRuntime> levelRuntime;
    std::unique_ptr<GameplaySettings> gameplaySettings;
    std::unique_ptr<GameplayHud> gameplayHud;
    std::unique_ptr<GameplayEditor> gameplayEditor;
    std::unique_ptr<TitleDemoController> titleDemoController;
    std::unique_ptr<SurvivorRunController> survivorRunController;
    std::unique_ptr<RunCapture> runCapture;
    std::unique_ptr<RunVisualSettings> runVisualSettings;
    std::unique_ptr<BossPresentation> bossPresentation;
};
} // namespace gameplay
