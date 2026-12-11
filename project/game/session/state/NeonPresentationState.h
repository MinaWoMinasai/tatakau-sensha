#pragma once
#include <string>
#include "game/session/GameplayTypes.h"
#include "game/render/settings/StageSurfaceSettings.h"

namespace gameplay {
/// @brief NeonPresentationStateに属する資源と実行状態を保持する。
struct NeonPresentationState {
    // 演出確認用のBloom解説: [B]で表示を切り替え、[V]でフレームを止める。
    // 0: すべて、1: オフ、2..6: ピラミッドの1レベル（1/2 .. 1/32）、7: Bloom成分のみ。
    int bloomView_ = 0;
    bool bloomViewFreeze_ = false;
    float bloomViewLabelTimer_ = 0.0f;
    /// @brief 最後に見た F12 のブルームの切り替えの回数（PresentationToggles::bloomSerial）。
    uint32_t bloomToggleSeen_ = 0;
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    bool developerStageTiltApplied_ = false;
    myEngine::Vector3 developerStageBaseCamera_{};
    myEngine::Vector3 developerStageBaseRotation_{};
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

    bool slowMotionPostActive_ = false;

    float sceneFadeBlurTimer_ = 0.0f;

    float sceneFadeBlurDuration_ = 2.0f;

    float sceneFadeBlurIntensity_ = 0.0f;

    PostEffectPulse deathPostPulse_{};

    float deathPostPulseTimer_ = 0.0f;

    float deathPostPulseScale_ = 1.0f;

    std::string postEffectConfigStatus_;

    std::string visualConfigStatus_;

    // 育つ戦車の試作のスタミナの割合（負なら出さない）と、尽きて張れない間か。
    float playerStaminaRatio_ = -1.0f;
    bool playerStaminaExhausted_ = false;
    // 機体の Q のゲージの表示（計画書 p4 の K0。負なら出さない）。
    float heroUltimateRatio_ = -1.0f;
    // Q のゲージが満タンの間の明るさ（脈打つ。進行側が毎フレーム決める）。
    float heroUltimateGlow_ = 1.0f;

    float stageDamageBlockPulseTime_ = 0.0f;

    float playerAfterimageSpawnTimer_ = 0.0f;

    std::vector<PlayerNeonAfterimage> playerNeonAfterimages_;

    std::vector<PlayerMine> playerMines_;

    std::vector<PlayerMineExplosion> playerMineExplosions_;

    std::vector<NeonTriangleParticle> neonTriangleParticles_;

};
} // namespace gameplay
