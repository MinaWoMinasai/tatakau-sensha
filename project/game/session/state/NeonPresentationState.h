#pragma once
#include "game/session/GameplayTypes.h"
#include "game/render/settings/StageSurfaceSettings.h"

namespace gameplay {
/// @brief 最終ボスの登場・戦闘・撃破のカメラワークと画面演出の進行状態（表示のみ）。
struct BossCinematicState {
    bool cameraInitialized = false;
    myEngine::Vector3 focus{};
    float distanceScale = 1.0f;
    float tiltDegrees = 14.0f;
    float introTime = 0.0f;
    bool introSeen = false;
    bool revealFired = false;
    float defeatTime = -1.0f;
    myEngine::Vector3 defeatFocus{};
    int burstsFired = 0;
    bool finaleFired = false;
    float letterbox = 0.0f;
    int titleMode = 0; // 0: なし、1: 登場、2: 撃破
    float titleAlpha = 0.0f;
    float titleAge = 0.0f;
};

/// @brief NeonPresentationStateに属する資源と実行状態を保持する。
struct NeonPresentationState {
    BossCinematicState bossCinematic_;
    // 演出確認用のBloom解説: [B]で表示を切り替え、[V]でフレームを止める。
    // 0: すべて、1: オフ、2..6: ピラミッドの1レベル（1/2 .. 1/32）、7: Bloom成分のみ。
    int bloomView_ = 0;
    bool bloomViewFreeze_ = false;
    float bloomViewLabelTimer_ = 0.0f;
    /// @brief 最後に見た F12 のブルームの切り替えの回数（PresentationToggles::bloomSerial）。
    uint32_t bloomToggleSeen_ = 0;
    stagesurface::Settings stageSurface_;
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    int developerStageSurfaceDebugView_ = -1;
    int developerStageSurfaceSSAO_ = -1, developerStageSurfaceSSR_ = -1;
    bool developerStageTilt_ = false, developerStageTiltApplied_ = false;
    float developerStageTiltDegrees_ = 18.0f;
    myEngine::Vector3 developerStageBaseCamera_{}, developerStageBaseRotation_{};
#endif
    bool enableExpEnemyPostEffect_ = true;

    bool enableStagePostEffect_ = false;

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    int developerBloomComparisonMode_ = -1;
#endif

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    int developerToneMappingMode_ = -1;
#endif

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    bool developerBloomFreeze_ = false;
#endif

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    NeonShowcaseCapture developerGameCapture_;
#endif

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    myEngine::BloomParam developerCompositeParams_{};
#endif

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    bool developerCompositeParamsAvailable_ = false;
#endif

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    unsigned developerGameCaptureNumber_ = 0;
#endif

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    std::string developerGameCaptureDirectory_;
#endif

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    char developerGameCaptureLabel_[64] = "game_bloom";
#endif

#ifdef USE_IMGUI
    bool showPostProfileOverlay_ = true;
#endif

#if !(defined(USE_IMGUI))
    bool showPostProfileOverlay_ = false;
#endif

    int postProfileMode_ = 0;

    std::array<PostProfileEntry, 16> postProfileEntries_;

    size_t postProfileEntryCount_ = 0;

    std::array<float, 16> postProfileAccumulatedMs_{};

    std::array<float, 16> postProfileAverageMs_{};

    int postProfileAccumulatedFrames_ = 0;

    IScene::RenderProfile renderProfile_{};

#if defined(USE_IMGUI) && !defined(NDEBUG)
    int performanceCaptureFrameCount_ = 30;
#endif

#if defined(USE_IMGUI) && !defined(NDEBUG)
    std::array<char, 128> performanceCaptureLabel_{};
#endif

#if defined(USE_IMGUI) && !defined(NDEBUG)
    bool performanceCaptureActive_ = false;
#endif

#if defined(USE_IMGUI) && !defined(NDEBUG)
    bool performanceCaptureSkipCurrentFrame_ = false;
#endif

#if defined(USE_IMGUI) && !defined(NDEBUG)
    PerformanceCaptureConditions performanceCaptureConditions_{};
#endif

#if defined(USE_IMGUI) && !defined(NDEBUG)
    std::vector<PerformanceCaptureFrame> performanceCaptureFrames_;
#endif

#if defined(USE_IMGUI) && !defined(NDEBUG)
    std::string performanceCaptureLastCsvPath_;
#endif

#if defined(USE_IMGUI) && !defined(NDEBUG)
    std::string performanceCaptureStatus_;
#endif

#if defined(USE_IMGUI) && !defined(NDEBUG)
    Player::UpgradeHudDebugSnapshot upgradeHudAfterPlayerUpdate_{};
#endif

#if defined(USE_IMGUI) && !defined(NDEBUG)
    Player::UpgradeHudDebugSnapshot upgradeHudAfterCollision_{};
#endif

    bool stagePostCacheValid_ = false;

    myEngine::Vector3 stagePostCacheCameraPos_{};

    float stagePostCacheRefreshPixels_ = 48.0f;

    float expEnemyPostVisibleHalfWidth_ = 20.0f;

    float expEnemyPostVisibleHalfHeight_ = 10.0f;

    bool slowMotionPostActive_ = false;

    bool keepPlayerColorDuringSlow_ = true;

    float slowPlayerChromAbAmount_ = 0.035f;

    float slowPlayerDistortionAmount_ = 0.018f;

    float slowPlayerGlitchAmount_ = 0.015f;

    float sceneFadeBlurTimer_ = 0.0f;

    float sceneFadeBlurDuration_ = 2.0f;

    float sceneFadeBlurIntensity_ = 0.0f;

    bool playerDeathShakeStarted_ = false;

    float cameraShakeTimer_ = 0.0f;

    float cameraShakeDuration_ = 0.65f;

    float cameraShakePower_ = 0.0f;

    /// @brief 遠征の熱の高まり（0〜1、オーバーヒート中は脈打つ）。床の格子・壁・自機の色と画面の赤みに使う。
    float heatTint_ = 0.0f;

    bool showCollisionDebug_ = false;

    bool showCollisionDebugBullets_ = true;

    bool showBulletStatusDebugOverlay_ = false;

    bool showBulletStatusDebugTable_ = true;

    int bulletStatusDebugMaxLabels_ = 40;

    bool debugPlayerNoDamage_ = false;

    bool showGameDebugConsole_ = true;

    bool showParticleEditor_ = false;

    bool showPlayerClassEditor_ = false;

    bool showNeonGrid_ = true;

    bool showActorLocalGrid_ = true;

    bool showLevelEditorPreview_ = false;

    bool enableNeonGridPostEffect_ = true;

    bool enableBulletTrailPostEffect_ = true;

    bool enableParticlePostEffect_ = true;

    bool enableDeathPostPulse_ = true;

    PostEffectPulse deathPostPulse_{};

    float deathPostPulseTimer_ = 0.0f;

    float deathPostPulseDuration_ = 0.62f;

    float deathPostPulseScale_ = 1.0f;

    float deathPostBloomBoost_ = 0.65f;

    float deathPostChromAbAmount_ = 0.006f;

    float deathPostShockwaveStrength_ = 0.012f;

    float deathPostShockwaveWidth_ = 0.055f;

    float deathPostShockwaveMaxRadius_ = 0.72f;

    std::string postEffectConfigStatus_;

    std::string visualConfigStatus_;

    float worldGridSpacing_ = 2.0f;

    float worldGridLineWidth_ = 0.075f;

    myEngine::Vector4 worldGridColor_ = {0.12f, 0.42f, 1.0f, 0.15f};

    float actorGridRadius_ = 5.4f;

    float actorGridSpacing_ = 1.0f;

    float actorGridLineWidth_ = 0.1f;

    float neonLineSoftEdgeRatio_ = 0.42f;

    float neonLineCoreIntensity_ = 1.35f;

    myEngine::Vector4 playerGridColor_ = {0.50f, 1.0f, 0.35f, 1.0f};

    /// @brief 自機の武器の切り替えのディゾルブの進み（0 で無し、大きいほど消えている）と、境目の光の色（育つ戦車の試作）。
    float playerSwapDissolve_ = 0.0f;
    // 育つ戦車の試作のスタミナの割合（負なら出さない）と、尽きて張れない間か。
    float playerStaminaRatio_ = -1.0f;
    bool playerStaminaExhausted_ = false;
    // 機体の技の表示（計画書 p4 の K0）。右クリック・Shift・E の使えるまでの進み（1 で使える、負なら出さない）と、Q のゲージ（負なら出さない）。
    std::array<float, 3> heroAbilityReady_{-1.0f, -1.0f, -1.0f};
    float heroUltimateRatio_ = -1.0f;
    // Q のゲージが満タンの間の明るさ（脈打つ。進行側が毎フレーム決める）。
    float heroUltimateGlow_ = 1.0f;
    myEngine::Vector4 playerSwapDissolveColor_ = {1.9f, 0.35f, 1.3f, 1.0f};

    myEngine::Vector4 enemyGridColor_ = {1.0f, 0.18f, 0.24f, 1.0f};

    myEngine::Vector4 expEnemyGridColor_ = {1.0f, 0.32f, 0.58f, 1.0f};

    bool showStageBlockNeonOutlines_ = true;

    bool showStageNormalBlockBodies_ = true;

    float stageBlockNeonLineWidth_ = 0.10f;

    float stageBlockNeonDepthBias_ = 0.035f;

    myEngine::Vector4 stageBlockNeonColor_ = {0.55f, 1.0f, 0.32f, 1.0f};

    bool showStageDamageBlockNeonOutlines_ = true;

    myEngine::Vector4 stageDamageBlockNeonColor_ = {1.20f, 0.035f, 0.02f, 1.0f};

    float stageDamageBlockPulseSpeed_ = 5.0f;

    float stageDamageBlockPulseMin_ = 0.45f;

    float stageDamageBlockPulseMax_ = 1.35f;

    float stageDamageBlockPulseTime_ = 0.0f;

    bool cullActorLocalGrid_ = true;

    int maxExpEnemyLocalGrids_ = 18;

    bool showNeonTriangleDemo_ = true;

    int expEnemyNeonRenderMode_ = 0;

    /// @brief ランごとのネオン管の見た目（計画書 p9 の H1。無限の場が毎フレーム決める）。既定値なら今まで通り。
    /// 経験値の敵の輪郭：芯の白さが負ならアクターと同じ輪郭。色の明るさ（倍）。
    /// 背景の格子・アクターのまわりの格子・壁の線・床の明かりの明るさ（倍）。画面全体のブルーム（倍）。
    struct RunNeonLook {
        float enemyCoreWhite = -1.0f;
        float enemyCoreIntensity = 2.8f;
        float enemyHaloIntensity = 0.5f;
        float enemyHaloWidth = 2.1f;
        float enemyColor = 1.0f;
        /// @brief 敵の中を黒い平面にするか、線の太さ・背景の雲・画面の端の色ずれ（倍）（計画書 p10）。
        bool enemyFlatBody = false;
        float enemyLine = 1.0f;
        float nebula = 1.0f;
        float colorShift = 1.0f;
        /// @brief 画面の残像と走査線（倍）、前のコマと混ぜるか（TAA）、敵の線の近いにじみの強さと広さ（計画書 p10 の13章）。
        float persistence = 1.0f;
        float scanline = 1.0f;
        bool temporal = true;
        float nearGlow = 0.0f;
        float nearGlowRadius = 0.5f;
        float worldGrid = 1.0f;
        float localGrid = 1.0f;
        float enemyGrid = 1.0f;
        float walls = 1.0f;
        float floorLight = 1.0f;
        float bloom = 1.0f;
        /// @brief 小さい敵の HP バーを出すか（計画書 p9 の H2。中ボス・大きい敵はいつも出す）。
        bool smallEnemyHpBars = true;
        /// @brief 自機のまわりの HP と Q の弧を出すか、開発用の窓（BloomAndVignette）を隠すか（計画書 p9 の H4）。
        bool playerHpArc = true;
        bool playerUltimateArc = true;
        bool playerStaminaArcs = true; // バリアと近接のスタミナの弧（Q だけの遊び方では使わない）
        bool hideDevWindows = false;
        /// @brief 被弾の「ダメージ」の文字を出すかと、被弾の揺れの倍率（計画書 p9 の H3）。
        bool hurtText = true;
        float hurtShake = 1.0f;
        /// @brief 爆発・破片・副武器を管の線で描くか、その線の太さ・明るさ・破片と火花と輪の割合、自機のまわりを薄くする所（計画書 p10 の16章の M3）。
        bool tubeEffects = false;
        float effectLine = 1.0f;
        float effectBrightness = 0.9f;
        float effectDebris = 1.0f;
        float effectSparks = 1.0f;
        float effectRing = 1.0f;
        float effectGlow = 0.0f;
        float effectBirth = 1.0f;
        float effectFlash = 0.0f;
        bool effectEdges = false;
        /// @brief 割れて飛ぶ辺と、脇役の割合（計画書 p10 の23章。意味は SurvivorLoot.h の EffectLook）。
        float edgeSpeed = 9.0f;
        float edgeVary = 0.6f;
        float edgeHold = 0.42f;
        int edgeBlink = 2;
        float edgeGap = 0.07f;
        float edgeShift = 0.18f;
        float edgeBright = 1.15f;
        float edgeDrag = 3.2f;
        float edgeLong = 1.3f;
        bool calmBlink = false;
        float effectSoft = 1.0f;
        float effectSoftLife = 1.0f;
        float effectOverlap = 0.0f;
        float tankPlate = 1.0f;
        float tankPlateFeather = 0.0f;
        float effectClearRadius = 0.0f;
        float effectClearAlpha = 1.0f;
        myEngine::Vector3 effectClearCenter{};
        /// @brief 自機の戦車を、光を重ねた後にもう一度描くか。
        bool tankTopMost = false;
        /// @brief 自機を履帯戦車で描くか、その線・明るさ・近いにじみ・大きさ（倍）と色（計画書 p10 の16章の M1）。
        bool playerTank = false;
        float tankLine = 1.0f;
        float tankBrightness = 1.0f;
        float tankNearGlow = 0.6f;
        float tankScale = 1.0f;
        myEngine::Vector4 tankColor{0.25f, 1.0f, 0.55f, 1.0f};
        /// @brief 車体の向き（ラジアン）、左右の履帯が進んだ長さ、今の速さ。
        float tankHullAngle = -1.5707963f;
        float tankTreadLeft = 0.0f;
        float tankTreadRight = 0.0f;
        float tankSpeed = 0.0f;
        /// @brief 宿敵を履帯戦車で描くか、その大きさ（自機の見た目に対する倍）・明るさ・色と、車体の向き・履帯・速さ（計画書 p12 の E1）。
        bool bossTank = false;
        float bossTankScale = 1.8f;
        float bossTankBrightness = 1.0f;
        myEngine::Vector4 bossTankColor{2.0f, 0.25f, 0.2f, 1.0f};
        float bossHullAngle = -1.5707963f;
        float bossTreadLeft = 0.0f;
        float bossTreadRight = 0.0f;
        float bossSpeed = 0.0f;
    } runNeonLook_;

    float expEnemyNeonSquareSize_ = 1.8f;

    float expEnemyNeonTriangleRadius_ = 1.05f;

    float expEnemyNeonPentagonRadius_ = 1.05f;

    float expEnemyNeonShooterRadius_ = 0.95f;

    float expEnemyNeonLineWidth_ = 0.12f;

    int playerNeonRenderMode_ = 0;

    int bossNeonRenderMode_ = 0;

    float playerNeonBillboardRadius_ = 1.05f;

    float bossNeonBillboardRadius_ = 1.35f;

    float actorNeonBillboardLineWidth_ = 0.12f;

    float playerNeonEmission_ = 1.0f, bossNeonEmission_ = 1.0f;

    float bossNeonBarrelForwardOffset_ = 0.92f;

    float bossNeonBarrelSideOffset_ = 0.0f;

    float bossNeonBarrelLengthScale_ = 1.15f;

    float bossNeonBarrelWidthScale_ = 0.24f;

    float bossNeonBarrelAngleDeg_ = 0.0f;

    bool fillActorNeonBodies_ = true;

    myEngine::Vector4 actorNeonBodyFillColor_ = {0.006f, 0.010f, 0.016f, 0.92f};

    float playerDashCurrentAlpha_ = 0.58f;

    float playerAfterimageAlpha_ = 0.42f;

    float playerAfterimageInterval_ = 0.045f;

    float playerAfterimageLifetime_ = 0.30f;

    float playerAfterimageSpawnTimer_ = 0.0f;

    bool showPlayerIdleMeleeSaber_ = true;

    bool enablePlayerMeleeRibbonTrail_ = false;

    float playerIdleSaberSideOffset_ = 0.72f;

    float playerIdleSaberForwardOffset_ = 0.18f;

    float playerIdleSaberLength_ = 1.18f;

    float playerIdleSaberAngleDeg_ = 58.0f;

    float playerIdleSaberHiltLength_ = 0.24f;

    float playerIdleSaberBladeWidth_ = 0.08f;

    float playerIdleSaberOuterWidthScale_ = 2.65f;

    float playerIdleSaberCoreWidthScale_ = 0.30f;

    float playerMeleeBladeOuterWidthScale_ = 2.35f;

    float playerMeleeBladeHaloWidthScale_ = 1.05f;

    float playerMeleeBladeCoreWidthScale_ = 0.26f;

    float playerMeleeTrailWidthScale_ = 1.0f;

    float playerMeleeTrailAlphaScale_ = 1.0f;

    float playerMeleeAfterimageAlphaScale_ = 1.0f;

    std::vector<PlayerNeonAfterimage> playerNeonAfterimages_;

    std::vector<PlayerLaserBeam> playerLaserBeams_;

    std::vector<PlayerMine> playerMines_;

    std::vector<PlayerMineExplosion> playerMineExplosions_;

    std::vector<PlayerMeleeSlash> playerMeleeSlashes_;

    std::vector<MeleeComboVisualProfile> playerMeleeComboVisuals_ = {
        {-75.0f, 45.0f, 0.92f, 0.96f, 0.90f, -0.04f, -105.0f, 58.0f, {0.90f, 1.05f, 1.10f, 1.0f}},
        {70.0f, -55.0f, 1.00f, 1.02f, 1.00f, 0.05f, 110.0f, 58.0f, {1.08f, 0.94f, 1.08f, 1.0f}},
        {-145.0f, 135.0f, 1.28f, 1.16f, 1.30f, 0.00f, -178.0f, 58.0f, {1.12f, 1.02f, 0.82f, 1.0f}}};

    std::vector<NeonTriangleParticle> neonTriangleParticles_;

    float neonParticleTriangleGlowWidthScale_ = 3.2f;

    float neonParticleTriangleCoreWidthScale_ = 0.28f;

    float neonParticleTriangleBrightness_ = 1.45f;

    float neonParticleTriangleTrailSpacing_ = 0.48f;

    float neonParticleTriangleBirthScale_ = 0.52f;

    int neonParticleTriangleTrailCopies_ = 3;

    int neonTriangleEffectMode_ = 0;

    myEngine::Vector3 neonTriangleDemoCenter_ = {30.0f, 30.0f, 1.2f};

    float neonTriangleDemoRadius_ = 2.2f;
};
} // namespace gameplay
