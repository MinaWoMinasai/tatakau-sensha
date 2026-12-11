#include "game/run/session/SurvivorRunController.h"
#if defined(USE_IMGUI)
#include "externals/imgui/imgui.h"
#endif
#include <array>

// 試す場（計画書 p13 の A3）の窓のうち、機体・技の強化・副武器・パークを選ぶ所。的と威力の数字は SurvivorPractice.cpp。

namespace gameplay {
bool SurvivorRunController::DrawPracticeBuild()
{
    bool heroChanged = false;
#if defined(USE_IMGUI)
    ImGui::SeparatorText("機体");
    const auto& heroes = config_.heroes.heroes;
    for (size_t i = 0; i < heroes.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        if (ImGui::RadioButton(heroes[i].name.c_str(), hero_ == static_cast<int>(i)) && hero_ != static_cast<int>(i)) {
            // 機体を替えると、強化・副武器・パークは0からになる（StartHero）。試す場では、まだ解放していない機体も選べる。
            const std::string before = config_.heroes.start;
            config_.heroes.start = heroes[i].key;
            StartHero();
            config_.heroes.start = before;
            heroChanged = true;
        }
    }
    bool rebuild = false;
    if (ImGui::TreeNode("技の強化")) {
        static constexpr std::array<const char*, survivor::kUpgradeTargets> kTargets{"主武器", "Q"};
        for (size_t i = 0; i < survivor::kUpgradeTargets; ++i) {
            const int max = survivor::MaxUpgradeTier(Hero(), static_cast<int>(i));
            if (max > 0) {
                rebuild |= ImGui::SliderInt(kTargets[i], &upgradeTiers_[i], 0, max);
            }
        }
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("副武器")) {
        for (size_t i = 0; i < survivor::kSubWeaponCount; ++i) {
            const auto& info = survivor::GetSubWeaponInfo(static_cast<survivor::SubWeapon>(i));
            int tier = GetSubWeaponTiers()[i];
            if (ImGui::SliderInt(info.name, &tier, 0, survivor::kMaxSubWeaponTier)) {
                SetSubWeaponTier(i, tier);
            }
        }
        if (ImGui::Button("副武器を全部0にする")) {
            SetAllSubWeaponTiers(0);
        }
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("パーク")) {
        for (size_t i = 0; i < Perks().size(); ++i) {
            const survivor::PerkDefinition& perk = Perks()[i];
            ImGui::PushID(perk.key.c_str());
            int tier = PerkTier(i);
            if (ImGui::SliderInt(perk.name.c_str(), &tier, 0, PerkMaxTierOf(i))) {
                SetPerkTier(i, tier);
                rebuild = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", perk.text.c_str());
            }
            ImGui::PopID();
        }
        if (ImGui::Button("パークを全部0にする")) {
            perkTiers_.clear();
            rebuild = true;
        }
        ImGui::TreePop();
    }
    if (rebuild) {
        RebuildHero(false);
    }
#endif
    return heroChanged;
}
} // namespace gameplay
