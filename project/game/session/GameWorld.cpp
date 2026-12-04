#include "game/session/GameplaySystems.h"

namespace gameplay {
GameWorld::GameWorld()
    : performanceMonitor(std::make_unique<PerformanceMonitor>(*this)), sessionBootstrap(std::make_unique<SessionBootstrap>(*this)),
      combatFramePipeline(std::make_unique<CombatFramePipeline>(*this)), combatTutorial(std::make_unique<CombatTutorial>(*this)),
      combatFlow(std::make_unique<CombatFlow>(*this)), classConfigWatcher(std::make_unique<ClassConfigWatcher>(*this)),
      gameplayQueries(std::make_unique<GameplayQueries>(*this)), gameplayRenderer(std::make_unique<GameplayRenderer>(*this)),
      combatEffects(std::make_unique<CombatEffects>(*this)), stageNeonRenderer(std::make_unique<StageNeonRenderer>(*this)),
      playerAttackEffects(std::make_unique<PlayerAttackEffects>(*this)), actorNeonRenderer(std::make_unique<ActorNeonRenderer>(*this)),
      resourceNeonRenderer(std::make_unique<ResourceNeonRenderer>(*this)), levelRuntime(std::make_unique<LevelRuntime>(*this)),
      gameplaySettings(std::make_unique<GameplaySettings>(*this)), gameplayHud(std::make_unique<GameplayHud>(*this)),
      gameplayEditor(std::make_unique<GameplayEditor>(*this)), titleDemoController(std::make_unique<TitleDemoController>(*this)),
      survivorRunController(std::make_unique<SurvivorRunController>(*this)), runCapture(std::make_unique<RunCapture>(*this)), runVisualSettings(std::make_unique<RunVisualSettings>(*this)), bossPresentation(std::make_unique<BossPresentation>(*this)),
      depthEncounter(std::make_unique<DepthEncounter>(*this))
{
}

GameWorld::~GameWorld()
{
    depthEncounter->RestoreNeonDepthCamera();
    ExpEnemy::SetEnemyKillCallback(nullptr);
    ExpEnemy::SetPlayerDefeatCallback(nullptr);
    ExpEnemy::SetPlayerExpDropCallback(nullptr);
    ExpEnemy::SetPlayerDamageCallback(nullptr);
    // 無限の場の HUD が隠した開発用の窓（計画書 p9 の H4）を戻す。
    myEngine::Object3dCommon::GetInstance()->SetDebugUiEnabled(true);
    Enemy::SetDamageCallback(nullptr);
    ExpEnemy::SetShapeNeonRenderMode(0);
}
} // namespace gameplay
