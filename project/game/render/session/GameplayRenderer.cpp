#include "game/render/session/GameplayRenderer.h"
#include "game/session/GameplaySystems.h"
#include "game/weapon/CombatTypes.h"
#include "RuntimeProfiler.h"
#include "StartupTrace.h"
#include "game/ui/TankCombatNeonGeometry.h"
#include "game/effects/TankSpecialNeonGeometry.h"
#include "CollisionConfig.h"
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

#include "game/session/GameplayHelpers.h"

namespace gameplay {

using namespace detail;

void GameplayRenderer::Draw()
{
    myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
}

void GameplayRenderer::DrawPostEffect3D()
{
    world_.performanceMonitor->ResetPostProfileEntries();
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    // Bloom::PreDraw直後は3枚のScene MRT + D24S8。ObjectPostEffect captureより先に描く。
    if (world_.resources.neonSkinnedPreview_) {
        world_.resources.neonSkinnedPreview_->Draw();
    }
    if (world_.gameplayQueries->IsNeonShowcaseActive()) {
        return;
    }
#endif
    ExpEnemy::SetShapeNeonRenderMode(world_.visuals->expEnemyNeonRenderMode);
    if (world_.resources.skybox_) {
    }
    myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
    const bool useGridPost =
        world_.visuals->enableNeonGridPostEffect && world_.performanceMonitor->IsPostProfileCategoryEnabled("Grid");
    const bool useStagePost =
        world_.visuals->enableStagePostEffect && world_.performanceMonitor->IsPostProfileCategoryEnabled("Stage");
    const bool useBulletTrailPost =
        world_.visuals->enableBulletTrailPostEffect && world_.performanceMonitor->IsPostProfileCategoryEnabled("BulletTrail");
    const bool usePlayerPost = world_.visuals->enablePlayerPostEffect && world_.performanceMonitor->IsPostProfileCategoryEnabled("Player");
    const bool useEnemyPost = world_.visuals->enableEnemyPostEffect && world_.performanceMonitor->IsPostProfileCategoryEnabled("Enemy");
    const bool useExpEnemyPost =
        world_.visuals->enableExpEnemyPostEffect && world_.performanceMonitor->IsPostProfileCategoryEnabled("ExpEnemy");
    auto profile = [this](const char* name, bool active, auto&& drawFunc) {
        myEngine::RuntimeProfiler::GpuScope gpuScope(name);
        const auto start = std::chrono::steady_clock::now();
        drawFunc();
        const auto end = std::chrono::steady_clock::now();
        const float ms = std::chrono::duration<float, std::milli>(end - start).count();
        world_.performanceMonitor->AddPostProfileEntry(name, ms, active);
        myEngine::RuntimeProfiler::Get().AddCpu(name, ms);
    };

    stagesurface::Settings surface = world_.visuals->stageSurface;
    surface.enabled = surface.enabled;
    stagesurface::Sanitize(surface);
    // 床の明かり（自機のまわりの光）も、ランの見た目で弱められる（計画書 p9 の H1）。
    surface.floorLocalIntensity *= world_.runLook->floorLight;
    surface.floorLightIntensity *= world_.runLook->floorLight;
    if (world_.resources.player_ && world_.resources.player_->IsDead()) {
        surface.floorLocalIntensity = 0.0f;
    }
    const bool surfaceBlocks = surface.enabled && surface.blocksEnabled;
    if (surface.enabled && world_.resources.stage_) {
        profile("Stage Surfaces", true, [&]() {
            myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNone);
            const auto center = world_.resourceNeonRenderer->GetFloorVisibilityCenter();
            const auto lightPosition = world_.resources.player_ ? world_.resources.player_->GetWorldPosition() : center;
            const auto floors = world_.resources.stage_->DrawSurfaceFloor(surface, center, 38.0f, 24.0f, lightPosition);
            const auto blocks =
                world_.resources.stage_->DrawSurfaceBlocks(surface, center, 38.0f, 24.0f, world_.visuals->showStageNormalBlockBodies);
            auto& diagnostics = myEngine::RuntimeProfiler::Get();
            diagnostics.SetCounter("Stage surface floor draws", floors);
            diagnostics.SetCounter("Stage surface block draws", blocks);
            diagnostics.SetCounter("Stage surface triangles", floors * 2u + world_.resources.stage_->GetSurfaceTriangles());
            myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
        });
    }
    world_.bossPresentation->DrawNeonBossVisual();
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
#endif

    if (world_.visuals->expEnemyNeonRenderMode == 3) {
        profile("Exp Fill", true, [&]() {
            myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
            world_.resourceNeonRenderer->DrawExpEnemyNeonFillModels();
            world_.resourceNeonRenderer->DrawExpEnemyNeonDepthLines();
            myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
        });
    }

    if (useGridPost) {
        profile("Grid Post", true, [&]() {
            if (surface.enabled) {
                world_.resources.neonGridPostEffect_->BeginCaptureWithCurrentDepth(true);
            } else {
                world_.resources.neonGridPostEffect_->BeginCapture();
            }
            world_.stageNeonRenderer->DrawNeonGridPass(false);
            world_.resources.neonGridPostEffect_->EndCaptureAdditiveOnly();
            myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
        });
    } else {
        profile("Grid Draw", false, [&]() {
            world_.stageNeonRenderer->DrawNeonGridPass(false);
            myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
        });
    }
    if (world_.visuals->fillActorNeonBodies &&
        (world_.visuals->playerNeonRenderMode == 1 || world_.visuals->bossNeonRenderMode == 1)) {
        profile("Actor Bodies", true, [&]() {
            // Bloomをかけた線の上に黒い光沢の球を描き、その上にもう一度リングを描く。
            world_.actorNeonRenderer->DrawActorNeonBodyFillPass(true, ActorNeonRenderer::BodySet::RoundActors);
            myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
        });
    }
    world_.performanceMonitor->AddPostProfileEntry("Actor Neon Fill", 0.0f, false);

    profile("Base Objects", true, [&]() {
        world_.resources.player_->Draw(world_.visuals->playerNeonRenderMode == 0);
        if (!world_.bossPresentation->UseNeonBossVisual() && !world_.bossPresentation->UsesBossTank() &&
            world_.combat.combatFlow_.GetState() != GameFlowState::BossDefeatSequence) {
            world_.resources.enemy_->Draw(world_.visuals->bossNeonRenderMode == 0);
        }
        world_.resources.enemyManager_->Draw(true);
        world_.resources.bulletManager_->Draw();
        world_.levelRuntime->DrawLevelItems();
        if (!surfaceBlocks) {
            world_.resources.stage_->DrawVisible(world_.resourceNeonRenderer->GetFloorVisibilityCenter(), 38.0f, 24.0f,
                                                 world_.visuals->showStageNormalBlockBodies);
        }
    });
    world_.performanceMonitor->AddPostProfileEntry("Stage Glow", 0.0f, useStagePost);
    if (world_.visuals->showStageBlockNeonOutlines || world_.visuals->showStageDamageBlockNeonOutlines) {
        if (useGridPost) {
            profile("Stage Block Neon", true, [&]() {
                world_.resources.neonGridPostEffect_->BeginCaptureWithCurrentDepth(surface.enabled);
                world_.stageNeonRenderer->DrawStageBlockNeonPass();
                world_.resources.neonGridPostEffect_->EndCaptureAdditiveOnly();
                myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
            });
        } else {
            profile("Stage Block Neon", false, [&]() {
                world_.stageNeonRenderer->DrawStageBlockNeonPass();
                myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
            });
        }
    } else {
        world_.performanceMonitor->AddPostProfileEntry("Stage Block Neon", 0.0f, false);
    }

    {
        myEngine::Matrix4x4 vp = myEngine::Object3dCommon::GetInstance()->GetIsDebugCamera()
                                     ? world_.resources.debugCamera->GetViewProjectionMatrix()
                                     : world_.resources.camera->GetViewProjectionMatrix();
        const bool hasTrailContent = world_.resources.bulletManager_->GetBulletCount() != 0 ||
                                     world_.resources.bulletManager_->HasDrawableTrails();
        // どちらのキャプチャ分岐よりも前に、このフレーム用の不変な先端バッチを1つ用意する。
        const auto view = myEngine::Object3dCommon::GetInstance()->GetIsDebugCamera() ? world_.resources.debugCamera->GetViewMatrix()
                                                                                      : world_.resources.camera->GetViewMatrix();
        const auto cameraWorld = myEngine::Inverse(view);
        const myEngine::Vector3 forward{cameraWorld.m[2][0], cameraWorld.m[2][1], cameraWorld.m[2][2]};
        world_.resources.neonProjectileRenderer_->BeginFrame(world_.resources.bulletManager_->GetBulletPtrs(), forward);
        if (useBulletTrailPost && hasTrailContent) {
            profile("Trail Post", true, [&]() {
                if (surface.enabled) {
                    world_.resources.bulletTrailPostEffect_->BeginCaptureWithCurrentDepth(true);
                } else {
                    world_.resources.bulletTrailPostEffect_->BeginCapture();
                }
                world_.resources.bulletManager_->DrawTrails(vp);
                world_.resources.neonProjectileRenderer_->Draw(vp);
                myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
                world_.resources.bulletManager_->Draw();
                world_.resources.bulletTrailPostEffect_->EndCaptureAdditiveOnly();
                myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
            });
        } else {
            profile("Trail Draw", false, [&]() {
                world_.resources.bulletManager_->DrawTrails(vp);
                world_.resources.neonProjectileRenderer_->Draw(vp);
                myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
            });
        }
    }

    const bool useSharedObjectBloom =
        useStagePost || (usePlayerPost && !(world_.presentation.slowMotionPostActive_ && world_.visuals->keepPlayerColorDuringSlow)) ||
        useEnemyPost || useExpEnemyPost;
    if (useSharedObjectBloom) {
        profile("Shared Glow", true, [&]() {
            const myEngine::Vector3 currentCameraPos = world_.resourceNeonRenderer->GetFloorVisibilityCenter();
            world_.resources.sharedObjectBloomPostEffect_->BeginCapture();
            myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
            if (useStagePost && !surfaceBlocks) {
                world_.resources.stage_->DrawVisible(currentCameraPos, 38.0f, 24.0f, world_.visuals->showStageNormalBlockBodies);
            }
            if (usePlayerPost && world_.visuals->playerNeonRenderMode == 0 &&
                !(world_.presentation.slowMotionPostActive_ && world_.visuals->keepPlayerColorDuringSlow)) {
                world_.resources.player_->DrawBodyOnly();
            }
            if (useEnemyPost && !world_.bossPresentation->UseNeonBossVisual() && !world_.bossPresentation->UsesBossTank() &&
                world_.visuals->bossNeonRenderMode == 0 && world_.combat.combatFlow_.GetState() != GameFlowState::BossDefeatSequence) {
                world_.resources.enemy_->DrawBodyOnly();
            }
            if (useExpEnemyPost) {
                world_.resources.enemyManager_->DrawBodyOnlyVisible(currentCameraPos, world_.visuals->expEnemyPostVisibleHalfWidth,
                                                                    world_.visuals->expEnemyPostVisibleHalfHeight);
            }
            world_.resources.sharedObjectBloomPostEffect_->EndCaptureBloomOnly();
            myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
        });
    } else {
        world_.performanceMonitor->AddPostProfileEntry("Shared Glow", 0.0f, false);
    }

    if (world_.developerView->showCollisionDebug) {
        myEngine::Matrix4x4 vp = myEngine::Object3dCommon::GetInstance()->GetIsDebugCamera()
                                     ? world_.resources.debugCamera->GetViewProjectionMatrix()
                                     : world_.resources.camera->GetViewProjectionMatrix();
        profile("Collision", true, [&]() {
            world_.resources.collisionDebugRingManager_->DrawAll(vp);
        });
    }

    const bool hasDrawableParticles = myEngine::ParticleManager::GetInstance()->HasDrawableParticles();
    if (world_.visuals->enableParticlePostEffect && hasDrawableParticles) {
        profile("Particle Glow", true, [&]() {
            world_.resources.particlePostEffect_->BeginCaptureWithCurrentDepth(surface.enabled);
            myEngine::ParticleManager::GetInstance()->Draw();
            world_.resources.particlePostEffect_->EndCaptureAdditiveOnly();
            myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
        });
    } else {
        profile("Particles", hasDrawableParticles, [&]() {
            myEngine::ParticleManager::GetInstance()->Draw();
        });
    }
    auto& diagnostics = myEngine::RuntimeProfiler::Get();
    if (diagnostics.IsRecording()) {
        const auto counts = world_.resources.bulletManager_->GetBulletCounts();
        const auto trails = world_.resources.bulletManager_->GetTrailDrawStats();
        diagnostics.SetCounter("Bullets: player", static_cast<double>(counts.player));
        diagnostics.SetCounter("Bullets: enemy", static_cast<double>(counts.enemy + counts.hostileExpEnemy));
        diagnostics.SetCounter("Enemies", static_cast<double>(world_.resources.enemyManager_->GetEnemyCount()));
        diagnostics.SetCounter("Particle count", myEngine::ParticleManager::GetInstance()->GetActiveCount());
        diagnostics.SetCounter("Trails (drawable)", static_cast<double>(trails.drawableInstances));
        diagnostics.SetCounter("Trail vertices", static_cast<double>(trails.generatedVertices));
        diagnostics.SetCounter("Trail draw calls", trails.drawCalls);
        diagnostics.SetCounter("Trail upload bytes", static_cast<double>(trails.uploadedBytes));
        diagnostics.SetCounter("Trail truncated vertices", static_cast<double>(trails.truncatedVertices));
    }
}

void GameplayRenderer::DrawAfterPostEffect3D()
{
    if (world_.gameplayQueries->IsNeonShowcaseActive()) {
        return;
    }
    world_.gameplayHud->DrawGameTextBloom();
    if (!world_.bossPresentation->UseNeonBossVisual() && !world_.bossPresentation->UsesBossTank() && world_.combat.combatFlow_.GetState() == GameFlowState::BossDefeatSequence &&
        world_.visuals->enableEnemyPostEffect && world_.visuals->bossNeonRenderMode == 0) {
        myEngine::BloomParam savedBossParam = world_.resources.enemyPostEffect_->GetParam();
        myEngine::BloomParam defeatParam = savedBossParam;
        const float progress =
            world_.combat.combatFlow_.GetBossDefeatDuration() > 0.0f
                ? (std::clamp)(1.0f - world_.combat.combatFlow_.GetTimer() / world_.combat.combatFlow_.GetBossDefeatDuration(), 0.0f, 1.0f)
                : 1.0f;
        defeatParam.dissolveThreshold = progress;
        defeatParam.dissolveEdgeWidth = 0.075f;
        defeatParam.dissolveEdgeColor = {1.0f, 0.22f, 0.08f};
        // 消えていくシルエットを読み取れるように保つ。遅れて来る全画面の明滅が、
        // ディゾルブの縁を白飛びさせずに後の衝撃の閃光を担う。
        defeatParam.intensity = savedBossParam.intensity * 0.70f;
        world_.resources.enemyPostEffect_->SetParam(defeatParam);
        world_.resources.enemyPostEffect_->BeginCapture();
        myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
        world_.resources.enemy_->DrawBodyOnly();
        world_.resources.enemyPostEffect_->EndCaptureToBackBuffer();
        myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
        world_.resources.enemyPostEffect_->SetParam(savedBossParam);
    }

    if (!world_.visuals->enablePlayerPostEffect || world_.visuals->playerNeonRenderMode != 0 ||
        !world_.presentation.slowMotionPostActive_ || !world_.visuals->keepPlayerColorDuringSlow ||
        world_.combat.combatFlow_.GetState() != GameFlowState::Playing) {
        return;
    }

    myEngine::BloomParam savedParam = world_.resources.playerPostEffect_->GetParam();
    myEngine::BloomParam slowParam = savedParam;
    if (slowParam.chromAbAmount < world_.visuals->slowPlayerChromAbAmount) {
        slowParam.chromAbAmount = world_.visuals->slowPlayerChromAbAmount;
    }
    if (slowParam.distortionAmount < world_.visuals->slowPlayerDistortionAmount) {
        slowParam.distortionAmount = world_.visuals->slowPlayerDistortionAmount;
    }
    if (slowParam.glitchAmount < world_.visuals->slowPlayerGlitchAmount) {
        slowParam.glitchAmount = world_.visuals->slowPlayerGlitchAmount;
    }
    world_.resources.playerPostEffect_->SetParam(slowParam);

    world_.resources.playerPostEffect_->BeginCapture();
    myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);
    world_.resources.player_->DrawBodyOnly();
    world_.resources.playerPostEffect_->EndCaptureToBackBuffer();
    myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::kNormal);

    world_.resources.playerPostEffect_->SetParam(savedParam);
}

void GameplayRenderer::DrawShadow()
{
    // 影用の共通設定（PSOの切り替えなど）は Object3dCommon 側で行う

    // 影を落としたいモデルだけを描画
}
} // namespace gameplay
