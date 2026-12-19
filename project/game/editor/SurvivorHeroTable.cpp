#include "game/editor/SurvivorHeroTable.h"
#include "game/run/SurvivorShop.h"
#include "game/run/SurvivorTraitInfo.h"
#if defined(USE_IMGUI)
#include "externals/imgui/imgui.h"
#endif
#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdio>

namespace survivor {
#if defined(USE_IMGUI)
namespace {
/// @brief 技の部品を選ぶ。その場所（主武器か必殺技か）に付けられる種類だけを並べる。変えたら true。
bool KindCombo(const char* id, AbilitySlot slot, AbilityDefinition& ability)
{
    bool changed = false;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo(id, GetAbilityInfo(ability.kind).label)) {
        for (size_t i = 0; i < static_cast<size_t>(AbilityKind::Count); ++i) {
            const AbilityKind kind = static_cast<AbilityKind>(i);
            const AbilityInfo& info = GetAbilityInfo(kind);
            if (kind != AbilityKind::None && info.slot != slot) {
                continue;
            }
            if (ImGui::Selectable(info.label, kind == ability.kind)) {
                // 空きの枠に部品を入れたら、名前の空きを部品の名前で埋める（後で下の数値の所で直せる）。
                if (ability.kind == AbilityKind::None || ability.name.empty()) {
                    ability.name = info.label;
                }
                ability.kind = kind;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

/// @brief 主武器（設定の weapons のキー）を選ぶ。
bool WeaponCombo(const SpawnConfig& config, HeroDefinition& hero)
{
    const char* current = hero.primary.c_str();
    for (const auto& weapon : config.weapons) {
        if (weapon.key == hero.primary) {
            current = weapon.name.c_str();
        }
    }
    bool changed = false;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##primary", current)) {
        for (const auto& weapon : config.weapons) {
            if (ImGui::Selectable(weapon.name.c_str(), weapon.key == hero.primary)) {
                hero.primary = weapon.key;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

/// @brief 固有パッシブ（パークの鍵）を選ぶ。どの機体用のパークでも選べる。
bool PerkCombo(HeroDefinition& hero, const std::vector<PerkDefinition>& perks)
{
    const PerkDefinition* current = FindPerk(perks, hero.innatePerk);
    bool changed = false;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##innate", current ? current->name.c_str() : "なし")) {
        if (ImGui::Selectable("なし", !current)) {
            hero.innatePerk.clear();
            changed = true;
        }
        for (const PerkDefinition& perk : perks) {
            ImGui::PushID(perk.key.c_str());
            if (ImGui::Selectable(perk.name.c_str(), current == &perk)) {
                hero.innatePerk = perk.key;
                changed = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", perk.text.c_str());
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    return changed;
}

/// @brief 固有の働きの種類を選ぶ。変えたら true。
bool TraitCombo(TraitDefinition& trait)
{
    bool changed = false;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##trait", GetTraitInfo(trait.kind).label)) {
        for (size_t i = 0; i < static_cast<size_t>(TraitKind::Count); ++i) {
            const TraitKind kind = static_cast<TraitKind>(i);
            const TraitInfo& info = GetTraitInfo(kind);
            if (ImGui::Selectable(info.label, kind == trait.kind)) {
                trait.kind = kind;
                trait.name = kind == TraitKind::None ? std::string() : std::string(info.label);
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

/// @brief 固有の働きの数値と、今の値での説明文。
bool DrawTrait(TraitDefinition& trait)
{
    const TraitInfo& info = GetTraitInfo(trait.kind);
    if (trait.kind == TraitKind::None || !ImGui::TreeNode(("固有の働き：" + trait.name + "（" + info.label + "）").c_str())) {
        return false;
    }
    bool changed = false;
    for (const auto& number : info.numbers) {
        changed |= ImGui::DragFloat(number.label, &(trait.*number.value), number.step, number.low, number.high, number.format);
    }
    ImGui::TextWrapped("%s", info.describe(trait).c_str());
    ImGui::TreePop();
    return changed;
}

/// @brief 表の1行：左に項目の名前、右に機体ごとの欄。draw は機体1つの欄を描き、変えたら true を返す。
template <class Draw>
bool Row(const char* label, SpawnConfig& config, Draw draw)
{
    bool changed = false;
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextUnformatted(label);
    for (size_t i = 0; i < config.heroes.heroes.size(); ++i) {
        ImGui::TableSetColumnIndex(static_cast<int>(i) + 1);
        ImGui::PushID(static_cast<int>(i));
        ImGui::PushID(label);
        ImGui::SetNextItemWidth(-FLT_MIN);
        changed |= draw(config.heroes.heroes[i]);
        ImGui::PopID();
        ImGui::PopID();
    }
    return changed;
}

bool DrawTable(SpawnConfig& config)
{
    auto& heroes = config.heroes.heroes;
    if (heroes.empty()) {
        ImGui::TextDisabled("機体がありません。");
        return false;
    }
    bool changed = false;
    const ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame;
    if (!ImGui::BeginTable("heroes", static_cast<int>(heroes.size()) + 1, flags)) {
        return false;
    }
    ImGui::TableSetupColumn("項目", ImGuiTableColumnFlags_WidthFixed, 150.0f);
    for (const auto& hero : heroes) {
        ImGui::TableSetupColumn(hero.name.c_str());
    }
    ImGui::TableHeadersRow();

    const float commonWalk = config.heroes.walkSpeed;
    changed |= Row("最大HP", config, [](HeroDefinition& hero) { return ImGui::DragInt("##v", &hero.maxHp, 0.5f, 0, 1000, hero.maxHp > 0 ? "%d" : "自機の値"); });
    changed |= Row("歩きの速さ（毎秒）", config, [commonWalk](HeroDefinition& hero) {
        char common[32];
        std::snprintf(common, sizeof(common), "共通 %.2f", commonWalk);
        return ImGui::DragFloat("##v", &hero.walkSpeed, 0.02f, 0.0f, 12.0f, hero.walkSpeed > 0.0f ? "%.2f" : common);
    });
    changed |= Row("会心率（土台）", config, [](HeroDefinition& hero) { return ImGui::SliderFloat("##v", &hero.critChance, 0.0f, 0.9f, "%.2f"); });
    changed |= Row("主武器", config, [&config](HeroDefinition& hero) { return WeaponCombo(config, hero); });
    changed |= Row("主武器の熱の倍率", config, [](HeroDefinition& hero) {
        return ImGui::DragFloat("##v", &hero.primaryHeatScale, 0.01f, 0.0f, 8.0f, hero.primaryHeatScale > 0.0f ? "%.2f" : "武器の値");
    });
    changed |= Row("左クリック（部品）", config, [](HeroDefinition& hero) { return KindCombo("##kind", AbilitySlot::Primary, hero.primaryAbility); });
    changed |= Row("Q（必殺技）", config, [](HeroDefinition& hero) { return KindCombo("##kind", AbilitySlot::Ultimate, hero.ultimate); });
    changed |= Row("Q のゲージの量", config, [](HeroDefinition& hero) { return ImGui::DragFloat("##v", &hero.ultimateCharge, 5.0f, 1.0f, 20000.0f, "%.0f"); });
    changed |= Row("固有パッシブ", config, [&config](HeroDefinition& hero) { return PerkCombo(hero, config.shop.perks); });
    changed |= Row("固有パッシブの段", config, [](HeroDefinition& hero) {
        if (hero.innatePerk.empty()) {
            ImGui::TextDisabled("-");
            return false;
        }
        return ImGui::SliderInt("##v", &hero.innatePerkTier, 1, 10);
    });
    changed |= Row("固有の働き", config, [](HeroDefinition& hero) { return TraitCombo(hero.trait); });
    changed |= Row("色", config, [](HeroDefinition& hero) { return ImGui::ColorEdit3("##v", hero.look.color.data(), ImGuiColorEditFlags_NoInputs); });
    changed |= Row("斬撃の塗り", config, [](HeroDefinition& hero) {
        int fill = static_cast<int>(hero.look.slashFill);
        const bool edited = ImGui::Combo("##v", &fill, "黒\0薄い色\0");
        hero.look.slashFill = static_cast<SlashFill>(fill);
        return edited;
    });
    changed |= Row("解放の値段", config, [](HeroDefinition& hero) { return ImGui::DragInt("##v", &hero.unlockCost, 10.0f, 0, 100000, hero.unlockCost > 0 ? "%d" : "最初から"); });
    ImGui::EndTable();
    return changed;
}

/// @brief 選んだ機体の技の数値（部品ごとに使う値だけが並ぶ）。
bool DrawAbilities(SpawnConfig& config, int& selected)
{
    auto& heroes = config.heroes.heroes;
    if (heroes.empty()) {
        return false;
    }
    selected = (std::min)(selected, static_cast<int>(heroes.size()) - 1);
    ImGui::SeparatorText("技の数値");
    for (size_t i = 0; i < heroes.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        ImGui::RadioButton(heroes[i].name.c_str(), &selected, static_cast<int>(i));
    }
    HeroDefinition& hero = heroes[static_cast<size_t>(selected)];
    bool changed = false;
    ImGui::PushID(hero.key.c_str());
    char name[64];
    std::snprintf(name, sizeof(name), "%s", hero.name.c_str());
    if (ImGui::InputText("機体の名前", name, sizeof(name))) {
        hero.name = name;
        changed = true;
    }
    changed |= DrawAbilityEditor("左クリック", hero.primaryAbility);
    changed |= DrawAbilityEditor("Q", hero.ultimate);
    changed |= DrawTrait(hero.trait);
    ImGui::PopID();
    return changed;
}
} // namespace
#endif

TuningPanelResult DrawHeroTable(SpawnConfig& config, bool& open, const std::string& status)
{
    TuningPanelResult result;
#if defined(USE_IMGUI)
    if (!open || !ImGui::GetCurrentContext()) {
        return result;
    }
    ImGui::SetNextWindowPos({500, 90}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({720, 620}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("機体の表 / F3", &open)) {
        ImGui::End();
        return result;
    }
    ImGui::TextDisabled("変えた値は出撃している機体にすぐ効く（最大HPは満タンに戻さない）。保存で設定ファイルに書く。");
    if (ImGui::Button("保存")) {
        result.saveRequested = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("再読込")) {
        result.reloadRequested = true;
    }
    if (!status.empty()) {
        ImGui::SameLine();
        ImGui::TextUnformatted(status.c_str());
    }
    if (!config.heroes.enabled) {
        ImGui::TextDisabled("この設定では機体を使いません。");
    } else {
        result.changed |= DrawTable(config);
        ImGui::TextDisabled("左クリックの部品がなしなら、主武器の欄の武器で撃つ。");
        static int selected = 0;
        result.changed |= DrawAbilities(config, selected);
    }
    ImGui::End();
#else
    (void)config;
    (void)open;
    (void)status;
#endif
    return result;
}
} // namespace survivor
