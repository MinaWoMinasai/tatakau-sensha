#pragma once

namespace gameplay {
/// @brief 開発用の表示の切り替え（F7〜F12 と、デバッグ画面の項目）。ゲームの結果には関わらない。
struct DeveloperView {
#ifdef USE_IMGUI
    bool showPostProfileOverlay = true;
#else
    bool showPostProfileOverlay = false;
#endif
    int postProfileMode = 0;
    bool showGameDebugConsole = true;
    bool showParticleEditor = false;
    bool showLevelEditorPreview = false;
    bool showCollisionDebug = false;
    bool showCollisionDebugBullets = true;
    bool showBulletStatusDebugOverlay = false;
    bool showBulletStatusDebugTable = true;
    int bulletStatusDebugMaxLabels = 40;
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    int developerStageSurfaceDebugView = -1;
    int developerStageSurfaceSSAO = -1;
    int developerStageSurfaceSSR = -1;
    bool developerStageTilt = false;
    float developerStageTiltDegrees = 18.0f;
    int developerBloomComparisonMode = -1;
    int developerToneMappingMode = -1;
    bool developerBloomFreeze = false;
#endif
};
} // namespace gameplay
