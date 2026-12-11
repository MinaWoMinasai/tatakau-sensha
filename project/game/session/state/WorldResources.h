#pragma once
#include "game/session/GameplayTypes.h"

namespace gameplay {
/// @brief 1回のプレイが使う、自機・敵・場・描画の資源。GameWorld が持ち、ほかへは読み取り専用の参照で配る。
struct WorldResources {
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
};
} // namespace gameplay
