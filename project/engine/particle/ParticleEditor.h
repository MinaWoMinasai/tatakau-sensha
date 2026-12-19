#pragma once
#include "ParticleEmitterConfig.h"
#include <string>

namespace myEngine {

class ParticleEffectLibrary;
class ParticleManager;

/// @brief 粒の設定を画面で編集する窓（ImGui）。
class ParticleEditor {
public:
    /// @brief 編集画面を描く。
    void Draw(ParticleManager& particles);

private:
    /// @brief 編集画面で触る設定を切り替える。
    void Select(const ParticleEffectLibrary& library, const std::string& effectName);

    std::string effectName_ = "HitSpark";
    ParticleEmitterConfig config_;
    bool selected_ = false;
};

} // namespace myEngine
