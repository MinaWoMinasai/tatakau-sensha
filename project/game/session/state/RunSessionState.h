#pragma once
#include "game/session/GameplayTypes.h"
#include "game/run/SurvivorHeroes.h"

namespace gameplay {
/// @brief 1回のプレイの、場面をまたがない実行状態（画面の写真・特殊攻撃の見た目など）を保持する。
struct RunSessionState {
    std::unordered_map<const ExpEnemy*, std::pair<uint64_t, uint64_t>> guardAudioCounts_;

    /// @brief 宿敵（ボス）が戦っているか。
    bool rivalActive_ = false;

    Microsoft::WRL::ComPtr<ID3D12Resource> tankRunCaptureReadback_;

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT tankRunCaptureLayout_{};

    std::string tankRunCapturePath_;

    bool tankRunCaptureCopied_ = false;

    std::vector<SpecialCombatFlash> specialCombatFlashes_;

    std::vector<BuildCombatFlash> buildCombatFlashes_;

    std::vector<SpecialProjectileVisual> specialProjectileVisuals_;

    float railChargeAudioAge_ = 0;
};
} // namespace gameplay
