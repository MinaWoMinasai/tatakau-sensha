#include "game/run/session/SurvivorPracticeBuild.h"
#include "game/run/session/SurvivorHero.h"
#if defined(USE_IMGUI)
#include "externals/imgui/imgui.h"
#endif
#include <array>

namespace gameplay {

#if defined(USE_IMGUI)
namespace {
/// @brief 機体を選ぶ。替えたら真。
bool DrawHeroes(const survivor::SpawnConfig& config, const SurvivorHero& hero, const std::function<void(size_t)>& chooseHero)
{
    bool changed = false;
    for (size_t i = 0; i < config.heroes.heroes.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        const bool current = hero.GetIndex() == static_cast<int>(i);
        if (ImGui::RadioButton(config.heroes.heroes[i].name.c_str(), current) && !current) {
            chooseHero(i);
            changed = true;
        }
    }
    return changed;
}

/// @brief 技の強化の段。変えたら真。
bool DrawUpgrades(SurvivorHero& hero)
{
    static constexpr std::array<const char*, survivor::kUpgradeTargets> kTargets{"主武器", "Q"};
    bool changed = false;
    for (int target = 0; target < static_cast<int>(kTargets.size()); ++target) {
        const int max = survivor::MaxUpgradeTier(hero.Hero(), target);
        int tier = hero.Build().UpgradeTier(target);
        if (max > 0 && ImGui::SliderInt(kTargets[static_cast<size_t>(target)], &tier, 0, max)) {
            hero.Build().SetUpgradeTier(target, tier);
            changed = true;
        }
    }
    return changed;
}

void DrawSubWeapons(SurvivorHero& hero)
{
    for (size_t i = 0; i < survivor::kSubWeaponCount; ++i) {
        int tier = hero.GetSubWeaponTiers()[i];
        if (ImGui::SliderInt(survivor::GetSubWeaponInfo(static_cast<survivor::SubWeapon>(i)).name, &tier, 0, survivor::kMaxSubWeaponTier)) {
            hero.SetSubWeaponTier(i, tier);
        }
    }
    if (ImGui::Button("副武器を全部0にする")) {
        hero.SetAllSubWeaponTiers(0);
    }
}

/// @brief パークの段。変えたら真。
bool DrawPerks(SurvivorHeroBuild& build)
{
    bool changed = false;
    for (size_t i = 0; i < build.Perks().size(); ++i) {
        const survivor::PerkDefinition& perk = build.Perks()[i];
        ImGui::PushID(perk.key.c_str());
        int tier = build.PerkTier(i);
        if (ImGui::SliderInt(perk.name.c_str(), &tier, 0, build.PerkMaxTier(i))) {
            build.SetPerkTier(i, tier);
            changed = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", perk.text.c_str());
        }
        ImGui::PopID();
    }
    if (ImGui::Button("パークを全部0にする")) {
        build.ClearPerks();
        changed = true;
    }
    return changed;
}
} // namespace
#endif

bool DrawPracticeBuild(const survivor::SpawnConfig& config, SurvivorHero& hero, const std::function<void(size_t)>& chooseHero)
{
#if defined(USE_IMGUI)
    ImGui::SeparatorText("機体");
    const bool heroChanged = DrawHeroes(config, hero, chooseHero);
    bool rebuild = false;
    if (ImGui::TreeNode("技の強化")) {
        rebuild |= DrawUpgrades(hero);
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("副武器")) {
        DrawSubWeapons(hero);
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("パーク")) {
        rebuild |= DrawPerks(hero.Build());
        ImGui::TreePop();
    }
    if (rebuild) {
        hero.Rebuild(false);
    }
    return heroChanged;
#else
    (void)config;
    (void)hero;
    (void)chooseHero;
    return false;
#endif
}

} // namespace gameplay
