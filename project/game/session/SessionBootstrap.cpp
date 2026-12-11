#include "game/session/SessionBootstrap.h"
#include "game/render/settings/ArenaCameraProfile.h"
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

void SessionBootstrap::Initialize()
{
    myEngine::StartupTrace::Scope scope(world_.titleDemoController->IsTitleDemo() ? "GameScene.Initialize.Demo" : "GameScene.Initialize.Play");
    while (!InitializeStep()) {
    }
}

bool SessionBootstrap::InitializeStep()
{
    myEngine::ModelManager::GetInstance()->PumpPreloads();
    if (!myEngine::ModelManager::GetInstance()->ArePreloadsReady() || !myEngine::TextureManager::GetInstance()->ArePreloadsReady()) {
        return false;
    }
    if (!task_) {
        task_ = Build();
    }
    myEngine::StartupTrace::Scope scope("GameScene.InitializeStep");
    return task_.Advance();
}

myEngine::InitializationTask SessionBootstrap::Build()
{
    myEngine::StartupTrace::Mark(world_.titleDemoController->IsTitleDemo() ? "demo.initialize_begin" : "gameplay.initialize_begin");


    world_.EditResources().input_ = myEngine::Input::GetInstance();
    world_.screenEffects.LoadConfig("resources/configs/screenEffects.json");

    world_.EditResources().debugCamera = std::make_unique<myEngine::DebugCamera>();

    world_.EditResources().camera = std::make_unique<myEngine::Camera>();
    {
        // 再現可能なBloomの比較キャプチャ（シナリオの同じフレームで、1回の実行につき1つの表示）。
        char view[8]{};
        const DWORD length = GetEnvironmentVariableA("MYENGINE_BLOOM_VIEW", view, sizeof(view));
        if (length > 0 && length < sizeof(view) && view[0] >= '0' && view[0] <= '7' && view[1] == '\0') {
            world_.combatFramePipeline->SetBloomView(view[0] - '0');
        }
    }

    myEngine::Camera::Lens lens = world_.resources.camera->GetLens();
    lens.fovY = arenacamera::kFovY;
    world_.resources.camera->SetLens(lens);
    world_.resources.camera->SetTranslate(myEngine::Vector3(17.0f, 21.0f, arenacamera::CameraZ() * 1.45f));

    myEngine::Object3dCommon::GetInstance()->SetDefaultCamera(world_.resources.camera.get());
    myEngine::Object3dCommon::GetInstance()->SetDebugDefaultCamera(world_.resources.debugCamera.get());
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    if (!world_.titleDemoController->IsTitleDemo()) {
        world_.EditResources().neonSkinnedPreview_ = std::make_unique<NeonSkinnedPreview>();
        world_.resources.neonSkinnedPreview_->Initialize(world_.resources.camera.get(), world_.resources.debugCamera.get());
    }
#endif

    co_await std::suspend_always{};
    {
        myEngine::StartupTrace::Mark("GameScene.ObjectPostEffects");
        world_.EditResources().playerPostEffect_ = std::make_unique<myEngine::ObjectPostEffect>();
        world_.resources.playerPostEffect_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                                       myEngine::Object3dCommon::GetInstance()->GetSrvManager(), nullptr, 0.5f);
        {
            myEngine::BloomParam& playerPost = world_.resources.playerPostEffect_->GetParam();
            playerPost.threshold = 0.0f;
            playerPost.intensity = 1.0f;
            ApplyGameplayNeonBloomPreset(playerPost);
            playerPost.outlineWidth = 0.0f;
            playerPost.outlineThreshold = 0.0f;
            playerPost.outlineColor = {0.12f, 1.0f, 0.32f};
            playerPost.outlineBloomIntensity = 0.27f;
            playerPost.outlineBloomWidth = 2.7f;
        }

        co_await std::suspend_always{};
        world_.EditResources().enemyPostEffect_ = std::make_unique<myEngine::ObjectPostEffect>();
        world_.resources.enemyPostEffect_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                                      myEngine::Object3dCommon::GetInstance()->GetSrvManager(), nullptr, 0.5f);
        {
            myEngine::BloomParam& enemyPost = world_.resources.enemyPostEffect_->GetParam();
            enemyPost.intensity = 1.2f;
            ApplyGameplayNeonBloomPreset(enemyPost);
            enemyPost.outlineWidth = 0.0f;
            enemyPost.outlineThreshold = 0.0f;
            enemyPost.outlineColor = {1.0f, 0.2f, 0.1f};
            enemyPost.chromAbAmount = 0.0f;
            enemyPost.outlineBloomIntensity = 0.27f;
            enemyPost.outlineBloomWidth = 2.7f;
        }

        co_await std::suspend_always{};
        world_.EditResources().expEnemyPostEffect_ = std::make_unique<myEngine::ObjectPostEffect>();
        world_.resources.expEnemyPostEffect_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                                         myEngine::Object3dCommon::GetInstance()->GetSrvManager(), nullptr, 0.5f);
        {
            myEngine::BloomParam& expEnemyPost = world_.resources.expEnemyPostEffect_->GetParam();
            expEnemyPost.intensity = 1.0f;
            ApplyGameplayNeonBloomPreset(expEnemyPost);
            expEnemyPost.threshold = 0.0f;
            expEnemyPost.outlineWidth = 0.0f;
            expEnemyPost.outlineThreshold = 0.0f;
            expEnemyPost.outlineColor = {0.9f, 0.15f, 0.98f};
            expEnemyPost.chromAbAmount = 0.0f;
            expEnemyPost.outlineBloomIntensity = 0.27f;
            expEnemyPost.outlineBloomWidth = 2.7f;
        }

        co_await std::suspend_always{};
        world_.EditResources().stagePostEffect_ = std::make_unique<myEngine::ObjectPostEffect>();
        world_.resources.stagePostEffect_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                                      myEngine::Object3dCommon::GetInstance()->GetSrvManager(), nullptr, 0.5f);
        {
            myEngine::BloomParam& stagePost = world_.resources.stagePostEffect_->GetParam();
            stagePost.threshold = 0.0f;
            stagePost.intensity = 0.75f;
            ApplyGameplayNeonBloomPreset(stagePost);
            stagePost.outlineWidth = 0.0f;
            stagePost.outlineThreshold = 0.0f;
            stagePost.outlineColor = {1.0f, 0.55f, 0.58f};
            stagePost.chromAbAmount = 0.0f;
            stagePost.outlineBloomIntensity = 0.0f;
            stagePost.outlineBloomWidth = 0.0f;
        }

        co_await std::suspend_always{};
        world_.EditResources().neonGridPostEffect_ = std::make_unique<myEngine::ObjectPostEffect>();
        world_.resources.neonGridPostEffect_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                                         myEngine::Object3dCommon::GetInstance()->GetSrvManager(), nullptr, 1.0f);
        {
            myEngine::BloomParam& gridPost = world_.resources.neonGridPostEffect_->GetParam();
            gridPost.threshold = 0.0f;
            gridPost.intensity = 1.5f;
            ApplyGameplayNeonBloomPreset(gridPost);
            gridPost.outlineWidth = 0.0f;
            gridPost.outlineThreshold = 0.0f;
            gridPost.outlineBloomIntensity = 0.0f;
            gridPost.outlineBloomWidth = 0.0f;
        }

        co_await std::suspend_always{};
        world_.EditResources().bulletTrailPostEffect_ = std::make_unique<myEngine::ObjectPostEffect>();
        world_.resources.bulletTrailPostEffect_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                                            myEngine::Object3dCommon::GetInstance()->GetSrvManager(), nullptr, 0.5f,
                                                            1.0f // Quality/OFFは弾の芯をフル解像度で保ち、Legacyは元のサイズのままにする。
        );
        {
            myEngine::BloomParam& bulletTrailPost = world_.resources.bulletTrailPostEffect_->GetParam();
            bulletTrailPost.threshold = 0.0f;
            bulletTrailPost.intensity = 2.0f;
            bulletTrailPost.bloomGain = 1.2f;
            bulletTrailPost.bloomScatter = 0.55f;
            bulletTrailPost.bloomRadius = 1.0f;
            bulletTrailPost.outlineWidth = 0.0f;
            bulletTrailPost.outlineThreshold = 0.0f;
            bulletTrailPost.outlineBloomIntensity = 0.0f;
            bulletTrailPost.outlineBloomWidth = 0.0f;
        }

        co_await std::suspend_always{};
        world_.EditResources().particlePostEffect_ = std::make_unique<myEngine::ObjectPostEffect>();
        world_.resources.particlePostEffect_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                                         myEngine::Object3dCommon::GetInstance()->GetSrvManager(), nullptr, 1.0f);
        {
            myEngine::BloomParam& particlePost = world_.resources.particlePostEffect_->GetParam();
            particlePost.threshold = 0.0f;
            particlePost.intensity = 1.65f;
            // 小さく消えていくモデルパーティクルは、HDRの弾の先端より多くのエネルギーが必要。
            ApplyGameplayNeonBloomPreset(particlePost, 2.0f);
            particlePost.outlineWidth = 0.0f;
            particlePost.outlineThreshold = 0.0f;
            particlePost.outlineBloomIntensity = 0.0f;
            particlePost.outlineBloomWidth = 0.0f;
        }

        co_await std::suspend_always{};
        world_.EditResources().sharedObjectBloomPostEffect_ = std::make_unique<myEngine::ObjectPostEffect>();
        world_.resources.sharedObjectBloomPostEffect_->Initialize(
            myEngine::Object3dCommon::GetInstance()->GetDxCommon(), myEngine::Object3dCommon::GetInstance()->GetSrvManager(), nullptr, 0.5f,
            1.0f // Quality/Lightでは細いモデルのエミッターを残し、Legacyは元のキャプチャのままにする。
        );
        {
            myEngine::BloomParam& objectBloomPost = world_.resources.sharedObjectBloomPostEffect_->GetParam();
            objectBloomPost.threshold = 0.0f;
            objectBloomPost.intensity = 1.15f;
            ApplyGameplayNeonBloomPreset(objectBloomPost);
            objectBloomPost.outlineWidth = 0.0f;
            objectBloomPost.outlineThreshold = 0.0f;
            objectBloomPost.outlineBloomIntensity = 0.0f;
            objectBloomPost.outlineBloomWidth = 0.0f;
        }
        world_.gameplaySettings->LoadGamePostEffectConfig();
    }

    co_await std::suspend_always{};
    {
        myEngine::StartupTrace::Mark("GameScene.WorldAndActors");
        world_.EditResources().enemyObject_ = std::make_unique<myEngine::Object3d>();
        world_.resources.enemyObject_->Initialize();

        world_.EditResources().playerObject_ = std::make_unique<myEngine::Object3d>();
        world_.resources.playerObject_->Initialize();

        co_await std::suspend_always{};
        myEngine::TextureManager::GetInstance()->LoadTexture("resources/skybox.dds");
        world_.EditResources().skybox_ = std::make_unique<myEngine::Skybox>();
        world_.resources.skybox_->Initialize("resources/skybox.dds");
        const uint32_t skyboxTextureIndex = myEngine::TextureManager::GetInstance()->GetSrvIndex("resources/skybox.dds");

        co_await std::suspend_always{};
        world_.resources.enemyObject_->SetModel("enemy3D.obj");
        world_.resources.enemyObject_->SetLighting(true);
        world_.resources.enemyObject_->SetEnvironmentMap(skyboxTextureIndex);
        world_.resources.enemyObject_->SetEnvironmentCoefficient(0.75f);
        world_.resources.playerObject_->SetModel("player3D.obj");
        world_.resources.playerObject_->SetColor(myEngine::Vector4(0.48f, 0.86f, 0.22f, 1.0f));

        co_await std::suspend_always{};
        world_.EditResources().stage_ = std::make_unique<Stage>();
        // 壁はここでは作らない。どの場のマップを使うかは後で決まるので、SurvivorRunController が1回だけ作る。
        world_.resources.stage_->LoadDefaultMap();

        co_await std::suspend_always{};
        // 弾マネージャの生成
        world_.EditResources().bulletManager_ = std::make_unique<BulletManager>();
        world_.resources.bulletManager_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                                    myEngine::Object3dCommon::GetInstance());

        LevelData levelData;
        const bool hasLevelData = world_.levelRuntime->LoadLevelFile(levelData);
        myEngine::Vector3 playerSpawnPosition = myEngine::Vector3(30.0f, 30.0f, 0.0f);
        if (hasLevelData) {
            for (const LevelObject& object : levelData.objects) {
                if (object.type == "PlayerSpawn") {
                    if (object.prefab != "Default") {
                        std::cerr << "[LevelLoader] Unsupported PlayerSpawn prefab: " << object.prefab << std::endl;
                    }
                    playerSpawnPosition = object.transform.translate;
                    break;
                }
            }
        }

        co_await std::suspend_always{};
        world_.EditResources().player_ = std::make_unique<Player>();
        world_.resources.player_->Initialize(world_.resources.playerObject_.get(), playerSpawnPosition);
        world_.resources.player_->SetAttackControllerBulletManager(world_.resources.bulletManager_.get());

        co_await std::suspend_always{};
        // 敵キャラの生成
        world_.EditResources().enemy_ = std::make_unique<Enemy>();
        // 敵キャラの初期化
        world_.resources.enemy_->SetPlayer(world_.resources.player_.get());
        myEngine::Vector3 bossSpawnPosition = myEngine::Vector3(20.0f, 20.0f, 0.0f);
        if (hasLevelData) {
            for (const LevelObject& object : levelData.objects) {
                if (object.type == "BossSpawn") {
                    if (object.prefab != "Default") {
                        std::cerr << "[LevelLoader] Unsupported BossSpawn prefab: " << object.prefab << std::endl;
                    }
                    bossSpawnPosition = object.transform.translate;
                    break;
                }
            }
        }
        world_.resources.enemy_->Initialize(world_.resources.enemyObject_.get(), bossSpawnPosition, world_.resources.stage_.get());
        world_.resources.enemy_->SetAttackControllerBulletManager(world_.resources.bulletManager_.get());

        co_await std::suspend_always{};
        // 経験値敵マネージャの生成
        world_.EditResources().enemyManager_ = std::make_unique<EnemyManager>();
        world_.resources.enemyManager_->Initialize(world_.resources.player_.get(), world_.resources.bulletManager_.get(),
                                                   world_.resources.enemy_.get());
        world_.resources.enemy_->SetEnemyManager(world_.resources.enemyManager_.get());
        ExpEnemy::SetEnemyKillCallback([this](uint32_t expValue) {
            if (world_.resources.enemy_) {
                world_.resources.enemy_->RegisterExpEnemyKill(expValue);
            }
        });
        ExpEnemy::SetPlayerDefeatCallback([this](const myEngine::Vector3& position) {
            world_.combatFlow->CountEnemyDefeat();
            world_.survivorRunController->OnEnemyDefeated(position);
        });
        if (hasLevelData) {
            world_.levelRuntime->ApplyLevelData(levelData);
        }
    }

    co_await std::suspend_always{};
    {
        myEngine::StartupTrace::Mark("GameScene.PresentationAndUi");
        // 衝突マネージャの生成
        world_.EditResources().collisionManager_ = std::make_unique<CollisionManager>();
        world_.EditResources().collisionDebugRingManager_ = std::make_unique<myEngine::RingManager>();
        world_.resources.collisionDebugRingManager_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                                                "resources/gradationLine.png");
        world_.EditResources().neonGridRenderer_ = std::make_unique<myEngine::NeonGridRenderer>();
        world_.resources.neonGridRenderer_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                                       "resources/white512x512.png");
        world_.EditResources().neonProjectileRenderer_ = std::make_unique<NeonProjectileRenderer>();
        world_.resources.neonProjectileRenderer_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon());
        world_.gameplaySettings->LoadGameVisualConfig();

        co_await std::suspend_always{};
        world_.combatFlow->StartFadeIn();
        world_.combatFramePipeline->StartSceneBlur();

        co_await std::suspend_always{};
        world_.gameplayHud->InitializePostProfileText();
        world_.gameplayHud->InitializeFollowHpBarBatch();
        co_await std::suspend_always{};
        world_.gameplayHud->InitializeCombatTextUi();
        co_await std::suspend_always{};
        world_.gameplayHud->InitializeGameTextNeon();
        world_.gameplayHud->ApplyGameTextAppearance();
        co_await std::suspend_always{};
    }
    // ランごとのネオン管の見た目（計画書 p9 の H1）は、無限の場が毎フレーム決める。ほかのランでは既定値（今まで通り）。
    world_.runLook.Edit() = {};
    myEngine::ParticleManager::GetInstance()->SetNeonTriangleEffectMode(
        static_cast<myEngine::ParticleManager::NeonTriangleEffectMode>(world_.visuals->neonTriangleEffectMode));
    {
        myEngine::StartupTrace::Mark("GameScene.SurvivorRun");
        auto run = world_.survivorRunController->BuildInitialization();
        while (!run.Advance()) {
            co_await std::suspend_always{};
        }
    }
    co_await std::suspend_always{};
    world_.combatFlow->WatchPlayerHpFrom(world_.resources.player_ ? world_.resources.player_->GetHp() : 0);
    co_await std::suspend_always{};
    if (world_.titleDemoController->IsTitleDemo()) {
        world_.titleDemoController->InitializeTitleDemo();
    }
    // 無限の場で宿敵を赤い履帯戦車で描くときは、3D のボスを作らない（計画書 p12 の E1。重いモデルも読まない）。
    const bool bossTank = world_.survivorRunController->BossTankLook();
    if (!world_.titleDemoController->IsTitleDemo() && !bossTank) {
        world_.bossPresentation->CreateModel();
    }
    myEngine::StartupTrace::Mark(world_.titleDemoController->IsTitleDemo() ? "demo.initialize_ready" : "gameplay.initialize_ready");
}
} // namespace gameplay
