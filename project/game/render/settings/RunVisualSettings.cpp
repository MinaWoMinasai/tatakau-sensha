#include "game/render/settings/RunVisualSettings.h"
#include "game/session/GameplaySystems.h"
#include <initializer_list>
#include <fstream>
#include <cstdlib>

namespace gameplay {

void RunVisualSettings::InitializeTankRunVisuals()
{
    auto& visuals = world_.visuals.Edit();
    visuals.stageSurface.enabled = true;
    // ステージの見た目は、古い制作用の目印とは独立している。
    // 保存された旧来のスイッチは、このランの既定値でも再起動後でも保持する必要がある。
    try {
        std::ifstream file("resources/configs/gameVisuals.json");
        nlohmann::json visual;
        file >> visual;
        if (visual.is_object() && visual.contains("stageSurface")) {
            world_.gameplaySettings->ApplyGameVisualConfig(nlohmann::json{{"stageSurface", visual["stageSurface"]}});
        }
    }
    catch (...) { /* Existing config load reports parse errors; defaults remain usable. */
    }

    // ベクターモニター風のアリーナ: 細い発光線だけで描いた黒いステージ。
    // 床のグリッドは暗い青の格子、壁は明るいシアンのワイヤーフレームで、
    // 各アクターは自分の周りの床の格子を自分の色で染める。
    visuals.worldGridLineWidth = 0.040f;
    visuals.worldGridColor = {0.16f, 0.24f, 0.95f, 0.55f};
    visuals.showNeonGrid = true;
    visuals.showActorLocalGrid = true;
    visuals.actorGridSpacing = visuals.worldGridSpacing;
    visuals.actorGridRadius = 9.0f;
    visuals.actorGridLineWidth = 0.055f;
    visuals.playerGridColor = {0.45f, 1.25f, 0.30f, 0.85f};
    visuals.enemyGridColor = {1.30f, 0.16f, 0.24f, 0.80f};
    visuals.expEnemyGridColor = {1.20f, 0.26f, 0.62f, 0.55f};
    visuals.maxExpEnemyLocalGrids = 8;
    visuals.stageBlockNeonLineWidth = 0.085f;
    visuals.stageBlockNeonColor = {0.24f, 0.62f, 1.70f, 1.0f};
    visuals.stageDamageBlockNeonColor = {1.45f, 0.10f, 0.20f, 1.0f};
    visuals.actorNeonBillboardLineWidth = 0.15f;
    visuals.actorNeonBodyFillColor = {0.006f, 0.010f, 0.016f, 0.92f};
    visuals.playerNeonRenderMode = 1;
    visuals.bossNeonRenderMode = 1;
    visuals.expEnemyNeonRenderMode = 1;
    visuals.fillActorNeonBodies = true;
    visuals.showStageBlockNeonOutlines = true;
    visuals.showStageDamageBlockNeonOutlines = true;
    visuals.neonLineSoftEdgeRatio = 0.42f;
    visuals.neonLineCoreIntensity = 1.35f;

    visuals.enableNeonGridPostEffect = true;
    visuals.enableBulletTrailPostEffect = true;
    visuals.enableParticlePostEffect = true;
    world_.developerView.Edit().postProfileMode = 0;

    // これらはポストプロセスで生成する輪郭で、戦車、資源の形、アリーナの形状に
    // 意図して描いている枠線とは別のもの。
    const auto removeGeneratedOutline = [](myEngine::ObjectPostEffect* effect) {
        if (!effect) {
            return;
        }
        myEngine::BloomParam param = effect->GetParam();
        param.outlineWidth = 0.0f;
        param.outlineBloomIntensity = 0.0f;
        param.outlineBloomWidth = 0.0f;
        param.outlineColor = {0.0f, 0.0f, 0.0f};
        param.depthOutlineEnabled = 0.0f;
        param.depthOutlineScale = 0.0f;
        effect->SetParam(param);
    };
    for (myEngine::ObjectPostEffect* effect :
         {world_.resources.playerPostEffect_.get(), world_.resources.enemyPostEffect_.get(), world_.resources.expEnemyPostEffect_.get(),
          world_.resources.stagePostEffect_.get(), world_.resources.neonGridPostEffect_.get(),
          world_.resources.bulletTrailPostEffect_.get(), world_.resources.particlePostEffect_.get(),
          world_.resources.sharedObjectBloomPostEffect_.get()}) {
        removeGeneratedOutline(effect);
    }
    const auto restoreEmitterBloom = [](myEngine::ObjectPostEffect* effect, float intensity) {
        if (!effect) {
            return;
        }
        myEngine::BloomParam param = effect->GetParam();
        param.threshold = 0.0f;
        param.intensity = intensity;
        param.gaussianIntensity = 0.0f;
        param.fullScreenBoxBlurBlend = 0.0f;
        effect->SetParam(param);
    };
    // 蛍光体の残光で既に軌跡が残るため、弾はハローを締めた鋭い破線のままにする。
    restoreEmitterBloom(world_.resources.bulletTrailPostEffect_.get(), 1.4f);
    restoreEmitterBloom(world_.resources.particlePostEffect_.get(), 1.65f);
    restoreEmitterBloom(world_.resources.neonGridPostEffect_.get(), 1.0f);

    visuals.gameTextOutlineEnabled = false;
    visuals.gameTextNeonEnabled = true;
    world_.gameplayHud->ApplyGameTextAppearance();
    // 上のランの既定値は移行時の基準のまま。F3で明示的に保存した値はその既定値より優先され、
    // このエディタで一度も保存していない古い環境の見た目を変えずに、
    // 作成した内容が再起動後も残る。
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    // 再現可能なA/B比較用フィクスチャ。保存されることはなく、Releaseにもコンパイルされない。
    char testMode[16]{};
    if (GetEnvironmentVariableA("MYENGINE_STAGE_SURFACE_TEST_MODE", testMode, sizeof(testMode)) > 0) {
        const std::string mode(testMode);
        if (mode == "phase1") {
            visuals.stageSurface = stagesurface::Phase1Settings();
        }
        auto& surface = visuals.stageSurface;
        if (mode == "legacy" || mode == "floor" || mode == "blocks" || mode == "full") {
            surface.enabled = mode != "legacy";
            surface.floorEnabled = mode == "floor" || mode == "full";
            surface.blocksEnabled = mode == "blocks" || mode == "full";
        }
    }
    auto overrideInt = [](const char* name, int& target, int high) {
        char value[16]{};
        const auto length = GetEnvironmentVariableA(name, value, sizeof(value));
        if (!length || length >= sizeof(value)) {
            return;
        }
        char* end = nullptr;
        const long parsed = std::strtol(value, &end, 10);
        if (end != value && *end == '\0' && parsed >= -1 && parsed <= high) {
            target = static_cast<int>(parsed);
        }
    };
    overrideInt("MYENGINE_STAGE_SURFACE_TEST_DEBUG", world_.developerView.Edit().developerStageSurfaceDebugView, 13);
    overrideInt("MYENGINE_STAGE_SURFACE_TEST_SSAO", world_.developerView.Edit().developerStageSurfaceSSAO, 1);
    overrideInt("MYENGINE_STAGE_SURFACE_TEST_SSR", world_.developerView.Edit().developerStageSurfaceSSR, 1);
    overrideInt("MYENGINE_STAGE_SURFACE_TEST_BLOOM", world_.developerView.Edit().developerBloomComparisonMode, 3);
    int tilt = 0;
    overrideInt("MYENGINE_STAGE_SURFACE_TEST_TILT", tilt, 1);
    world_.developerView.Edit().developerStageTilt = tilt == 1;
    int localLight = -1;
    overrideInt("MYENGINE_STAGE_SURFACE_TEST_LIGHT", localLight, 1);
    if (localLight >= 0) {
        visuals.stageSurface.floorLocalLight = localLight == 1;
    }
#endif
}

} // namespace gameplay
