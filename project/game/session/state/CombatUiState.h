#pragma once
#include "game/session/GameplayTypes.h"
#include "FixedTimestep.h"

namespace gameplay {
/// @brief CombatUiStateに属する資源と実行状態を保持する。
struct CombatUiState {
    // 終了フラグ
    bool finished_ = false;

    std::string nextSceneName_ = "TITLE";

    std::unique_ptr<Fade> fade_ = nullptr;

    Phase phase_ = Phase::kFadeIn;

    std::unique_ptr<myEngine::TextLabel> postProfileText_;

    std::unique_ptr<myEngine::TextLabel> flowBannerText_;

    // Bloom比較用の見出し（演出確認用）。
    std::unique_ptr<myEngine::TextLabel> bloomViewText_;

    std::unique_ptr<myEngine::TextLabel> eventCalloutText_;

    std::unique_ptr<NeonTextEffect> gameTextNeonEffect_;

    std::array<std::vector<myEngine::VertexData>, 4> hpBarBackgroundVertices_;

    std::array<std::vector<myEngine::VertexData>, 4> hpBarFillVertices_;

    std::vector<myEngine::VertexData> staminaBarFillVertices_;

    std::array<std::vector<myEngine::VertexData>, 4> hpBarOutlineVertices_;

    std::unordered_map<const void*, HpBarVisibility> hpBarVisibility_;

    std::array<HpBarMaterialBuffer, 13> hpBarMaterials_;

    Microsoft::WRL::ComPtr<ID3D12Resource> hpBarVertexResource_;

    D3D12_VERTEX_BUFFER_VIEW hpBarVertexBufferView_{};

    myEngine::VertexData* hpBarVertexData_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> hpBarTransformResource_;

    myEngine::TransformationMatrixWithShadow* hpBarTransformData_ = nullptr;

    size_t followHpBarIndex_ = 0;

    float timeScale_ = 1.0f;

    // 1.0 が通常、0.2 なら 5倍スロー
    float finalDeltaTime = myEngine::kFixedStepSeconds;

    CombatFlowController combatFlow_;

    ScreenEffectDirector screenEffectDirector_{};

    float playTime_ = 0.0f;

    float eventCalloutTimer_ = 0.0f;

    int resultSelection_ = 0;

    int damageTaken_ = 0;

    int defeatedEnemies_ = 0;

    int previousPlayerHp_ = -1;

    bool previousDashing_ = false;

    bool bossDefeatHandled_ = false;

    bool playerDeathHandled_ = false;

};
} // namespace gameplay
