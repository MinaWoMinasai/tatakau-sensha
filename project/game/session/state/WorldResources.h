#pragma once
#include "ParticleManager.h"
#include "game/session/GameplayTypes.h"

namespace gameplay {
/// @brief 1回のプレイが使う、自機・敵・場・描画の資源。GameWorld が持ち、ほかへは読み取り専用の参照で配る。
struct WorldResources {
    // エンジンの共通の部品（始めに SessionBootstrap が入れる。持ち主はエンジン）。
    myEngine::Object3dCommon* object3dCommon = nullptr;
    myEngine::ParticleManager* particles = nullptr;

    std::unique_ptr<myEngine::DebugCamera> debugCamera;
    std::unique_ptr<myEngine::Camera> camera;

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    std::unique_ptr<NeonSkinnedPreview> neonSkinnedPreview_;
#endif

    std::unique_ptr<myEngine::Object3d> enemyObject_;
    std::unique_ptr<myEngine::Object3d> playerObject_;

    // 入力
    myEngine::Input* input_ = nullptr;

    // プレイヤー
    std::unique_ptr<Player> player_;

    // 敵
    std::unique_ptr<Enemy> enemy_;

    // 経験値敵
    std::unique_ptr<EnemyManager> enemyManager_;

    // ステージ
    std::unique_ptr<Stage> stage_;

    // 弾マネージャ
    std::unique_ptr<BulletManager> bulletManager_;

    // 衝突マネージャ
    std::unique_ptr<CollisionManager> collisionManager_;
    std::unique_ptr<myEngine::RingManager> collisionDebugRingManager_;
    std::unique_ptr<myEngine::NeonGridRenderer> neonGridRenderer_;
    std::unique_ptr<NeonProjectileRenderer> neonProjectileRenderer_;
    std::unique_ptr<myEngine::Skybox> skybox_;
    std::unique_ptr<myEngine::ObjectPostEffect> neonGridPostEffect_;
    std::unique_ptr<myEngine::ObjectPostEffect> bulletTrailPostEffect_;
    std::unique_ptr<myEngine::ObjectPostEffect> particlePostEffect_;
    std::unique_ptr<myEngine::ObjectPostEffect> playerPostEffect_;
    std::unique_ptr<myEngine::ObjectPostEffect> enemyPostEffect_;
    std::unique_ptr<myEngine::ObjectPostEffect> expEnemyPostEffect_;
    std::unique_ptr<myEngine::ObjectPostEffect> sharedObjectBloomPostEffect_;
    std::unique_ptr<myEngine::ObjectPostEffect> stagePostEffect_;

    /// @brief 今の画面を、デバッグカメラから見ているか。
    bool UsesDebugCamera() const
    {
        return object3dCommon->GetIsDebugCamera();
    }

    // 今の画面を見ているカメラ（通常かデバッグ）の行列と位置。
    myEngine::Matrix4x4 GetViewMatrix() const
    {
        return UsesDebugCamera() ? debugCamera->GetViewMatrix() : camera->GetViewMatrix();
    }

    myEngine::Matrix4x4 GetProjectionMatrix() const
    {
        return UsesDebugCamera() ? debugCamera->GetProjectionMatrix() : camera->GetProjectionMatrix();
    }

    myEngine::Matrix4x4 GetViewProjectionMatrix() const
    {
        return UsesDebugCamera() ? debugCamera->GetViewProjectionMatrix() : camera->GetViewProjectionMatrix();
    }

    myEngine::Vector3 GetEyePosition() const
    {
        return UsesDebugCamera() ? debugCamera->GetEyePosition() : camera->GetTranslate();
    }
};
} // namespace gameplay
