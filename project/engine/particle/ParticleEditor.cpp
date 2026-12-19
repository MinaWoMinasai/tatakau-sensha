#include "ParticleEditor.h"
#include "ParticleManager.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace myEngine {

void ParticleEditor::Select(const ParticleEffectLibrary& library, const std::string& effectName)
{
    if (const ParticleEmitterConfig* config = library.Find(effectName)) {
        effectName_ = effectName;
        config_ = *config;
        selected_ = true;
    }
}

void ParticleEditor::Draw([[maybe_unused]] ParticleManager& particles)
{
#ifdef USE_IMGUI
    ParticleEffectLibrary& library = particles.GetLibrary();
    if (!selected_) {
        Select(library, effectName_);
    }
    if (ImGui::Begin("Particle Editor")) {
        if (ImGui::BeginCombo("Effect Name", effectName_.c_str())) {
            for (const auto& [name, config] : library.GetAll()) {
                if (ImGui::Selectable(name.c_str(), name == effectName_)) {
                    Select(library, name);
                    break;
                }
            }
            ImGui::EndCombo();
        }

        ImGui::Text("CPU Active: %u", particles.GetActiveCount());
        ImGui::TextDisabled("GPU: Initialize CS -> Emit CS -> Update CS -> ExecuteIndirect");
        ImGui::TextDisabled("GPU FreeList: enabled / max %u", kMaxParticles);
        bool gpuUpdate = particles.IsUseGpuUpdate();
        if (ImGui::Checkbox("GPU Update", &gpuUpdate)) {
            particles.SetUseGpuUpdate(gpuUpdate);
        }
        ImGui::DragFloat("Speed Min", &config_.speedMin, 0.1f, 0.0f, 200.0f);
        ImGui::DragFloat("Speed Max", &config_.speedMax, 0.1f, 0.0f, 200.0f);
        ImGui::DragFloat("Life Min", &config_.lifeTimeMin, 0.01f, 0.01f, 10.0f);
        ImGui::DragFloat("Life Max", &config_.lifeTimeMax, 0.01f, 0.01f, 10.0f);
        ImGui::DragFloat3("Gravity", &config_.gravity.x, 0.05f);
        ImGui::DragFloat3("Start Scale Min", &config_.startScaleMin.x, 0.01f, 0.0f, 20.0f);
        ImGui::DragFloat3("Start Scale Max", &config_.startScaleMax.x, 0.01f, 0.0f, 20.0f);
        ImGui::DragFloat3("End Scale Min", &config_.endScaleMin.x, 0.01f, 0.0f, 20.0f);
        ImGui::DragFloat3("End Scale Max", &config_.endScaleMax.x, 0.01f, 0.0f, 20.0f);
        ImGui::ColorEdit4("Start Color", &config_.startColor.x);
        ImGui::ColorEdit4("End Color", &config_.endColor.x);
        ImGui::Checkbox("Billboard", &config_.isBillboard);
        ImGui::Checkbox("Align To Velocity", &config_.alignToVelocity);
        ImGui::Checkbox("Neon Radiance", &config_.neonRadiance);

        if (ImGui::Button("Apply")) {
            library.Register(effectName_, config_);
        }
        ImGui::SameLine();
        if (ImGui::Button("GPU Emitter x2048")) {
            library.Register(effectName_, config_);
            particles.Emit(effectName_, {0.0f, 0.0f, 0.0f}, 2048);
        }
        ImGui::SameLine();
        if (ImGui::Button("Sample Hit")) {
            library.Register("HitSpark", config_);
            particles.EmitHitEffect({0.0f, 0.0f, 0.0f});
        }
        ImGui::SameLine();
        if (ImGui::Button("Save")) {
            library.Register(effectName_, config_);
            library.Save();
        }
        ImGui::SameLine();
        if (ImGui::Button("Reload") && library.Load()) {
            Select(library, effectName_);
        }
    }
    ImGui::End();
#endif
}

} // namespace myEngine
