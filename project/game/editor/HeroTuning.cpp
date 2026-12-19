#include "game/editor/TuningSections.h"
#if defined(USE_IMGUI)
#include "game/run/SurvivorAbilityInfo.h"
#include "externals/imgui/imgui.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <string>
#include <string_view>
#include <type_traits>

namespace survivor::tuning {
namespace {
/// @brief 文字の欄。
bool EditText(const char* label, std::string& text)
{
    char buffer[512];
    std::snprintf(buffer, sizeof(buffer), "%s", text.c_str());
    if (!ImGui::InputText(label, buffer, sizeof(buffer))) {
        return false;
    }
    text = buffer;
    return true;
}

/// @brief パークの効き目の組：変える値を一覧から選び、1段ぶんの強さを決める。
bool DrawPerkEffects(PerkDefinition& perk)
{
    bool changed = false;
    for (size_t i = 0; i < perk.effects.size(); ++i) {
        PerkEffect& effect = perk.effects[i];
        ImGui::PushID(static_cast<int>(i));
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 15.0f);
        if (ImGui::BeginCombo("##stat", GetPerkStatInfo(effect.stat).name)) {
            for (size_t n = 0; n < kPerkStatCount; ++n) {
                const PerkStat stat = static_cast<PerkStat>(n);
                // 同じ値を2行に分けても足し算になるだけなので、もう選んだ値は出さない。
                if (stat != effect.stat && perk.Changes(stat)) {
                    continue;
                }
                if (ImGui::Selectable(GetPerkStatInfo(stat).name, stat == effect.stat) && stat != effect.stat) {
                    effect.stat = stat;
                    effect.value = (std::min)(effect.value, GetPerkStatInfo(stat).max);
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
        const PerkStatInfo& info = GetPerkStatInfo(effect.stat);
        changed |= ImGui::DragFloat("##value", &effect.value, info.scale > 1.0f ? 0.002f : 0.1f, 0.0f, info.max, "%.3f",
                                    ImGuiSliderFlags_AlwaysClamp);
        ImGui::SameLine();
        const bool remove = ImGui::SmallButton("消す");
        ImGui::PopID();
        if (remove) {
            perk.effects.erase(perk.effects.begin() + static_cast<std::ptrdiff_t>(i));
            return true;
        }
    }
    if (perk.effects.size() < kPerkStatCount && ImGui::SmallButton("効き目を足す")) {
        for (size_t n = 0; n < kPerkStatCount; ++n) {
            if (!perk.Changes(static_cast<PerkStat>(n))) {
                perk.effects.push_back({static_cast<PerkStat>(n), 0.0f});
                break;
            }
        }
        changed = true;
    }
    return changed;
}
} // namespace

/// @brief 技1つの値。種類ごとに使う値だけを並べる（AbilityInfo::numbers）。
bool DrawAbility(const char* label, AbilityDefinition& ability)
{
    if (ability.kind == AbilityKind::None) {
        return false;
    }
    bool changed = false;
    ImGui::PushID(label);
    if (ImGui::TreeNode((std::string(label) + "：" + ability.name + "（" + GetAbilityInfo(ability.kind).label + "）").c_str())) {
        for (const AbilityNumber& number : GetAbilityInfo(ability.kind).numbers) {
            changed |= ImGui::DragFloat(number.label, &(ability.*number.value), number.step, number.low, number.high, number.format);
        }
        ImGui::TreePop();
    }
    ImGui::PopID();
    return changed;
}

/// @brief 機体の値。変えるとすぐ今の機体に入れ直す（ショップの強化は掛け直す）。
bool DrawHeroes(SpawnConfig& config)
{
    bool changed = false;
    if (!config.heroes.enabled || !ImGui::CollapsingHeader("機体", ImGuiTreeNodeFlags_DefaultOpen)) {
        return false;
    }
    ImGui::TextDisabled("出撃している機体にすぐ効く。最大HPは満タンに戻さない。");
    for (auto& hero : config.heroes.heroes) {
        ImGui::PushID(hero.key.c_str());
        if (ImGui::TreeNode(hero.name.c_str())) {
            changed |= ImGui::DragInt("最大HP（0は自機の値）", &hero.maxHp, 0.5f, 0, 1000);
            changed |= ImGui::DragFloat("Q のゲージの量", &hero.ultimateCharge, 5.0f, 1.0f, 20000.0f, "%.0f");
            changed |= ImGui::DragFloat("主武器の熱の倍率（0は武器の値）", &hero.primaryHeatScale, 0.01f, 0.0f, 8.0f, "%.2f");
            changed |= ImGui::DragInt("解放の値段（0は最初から）", &hero.unlockCost, 10.0f, 0, 100000);
            changed |= DrawAbility("左クリック", hero.primaryAbility);
            changed |= DrawAbility("Q", hero.ultimate);
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    return changed;
}

/// @brief 波・稼ぎ・体力の決まり・ショップの値。
bool DrawWavesAndShop(SpawnConfig& config)
{
    bool changed = false;
    if (!config.heroes.enabled || !ImGui::CollapsingHeader("波・稼ぎ・体力・ショップ")) {
        return false;
    }
    ImGui::SeparatorText("波");
    changed |= ImGui::DragInt("波の数", &config.waves.count, 0.05f, 1, 20);
    changed |= ImGui::DragFloat("1つの波（秒）", &config.waves.seconds, 0.5f, 5.0f, 600.0f, "%.0f");
    changed |= ImGui::DragFloat("ボスが出るまで（秒）", &config.waves.bossDelay, 0.5f, 0.0f, 120.0f, "%.0f");
    ImGui::SeparatorText("倒した敵のレベルポイント");
    changed |= ImGui::DragInt("三角", &config.waves.triangle, 0.1f, 0, 1000);
    changed |= ImGui::DragInt("四角", &config.waves.square, 0.1f, 0, 1000);
    changed |= ImGui::DragInt("五角", &config.waves.pentagon, 0.1f, 0, 1000);
    changed |= ImGui::DragInt("重い四角", &config.waves.heavySquare, 0.2f, 0, 1000);
    changed |= ImGui::DragInt("大五角", &config.waves.bigPentagon, 0.2f, 0, 1000);
    changed |= ImGui::DragInt("敵戦車", &config.waves.tank, 0.2f, 0, 1000);
    changed |= ImGui::DragInt("ボス", &config.waves.boss, 1.0f, 0, 10000);
    ImGui::SeparatorText("スコア（解放ポイント）");
    changed |= ImGui::DragFloat("進んだ波1つ", &config.waves.scorePerWave, 1.0f, 0.0f, 10000.0f, "%.0f");
    changed |= ImGui::DragFloat("稼いだポイント1", &config.waves.scorePerPoint, 0.01f, 0.0f, 10.0f, "%.2f");
    changed |= ImGui::DragFloat("ボス撃破", &config.waves.scoreBoss, 1.0f, 0.0f, 10000.0f, "%.0f");
    changed |= ImGui::DragFloat("初クリア", &config.waves.scoreFirstClear, 1.0f, 0.0f, 10000.0f, "%.0f");
    ImGui::SeparatorText("体力の決まり");
    changed |= ImGui::DragFloat("1回の被弾の上限（最大HPの割合）", &config.health.maxHitRatio, 0.005f, 0.01f, 1.0f, "%.3f");
    changed |= ImGui::DragFloat("1秒の上限（最大HPの割合）", &config.health.maxPerSecondRatio, 0.005f, 0.01f, 1.0f, "%.3f");
    changed |= ImGui::DragFloat("同じ相手の間隔（秒）", &config.health.sameSourceSeconds, 0.01f, 0.0f, 5.0f, "%.2f");
    changed |= ImGui::SliderFloat("触れたときの押し戻し（0 で無し）", &config.health.contactKnockback, 0.0f, 2.0f, "×%.2f");
    changed |= ImGui::SliderFloat("受けた後の無敵（秒、どの相手からも）", &config.health.hurtInvincible, 0.0f, 1.0f, "%.2f");
    changed |= ImGui::DragFloat("傷になる割合", &config.health.woundRatio, 0.01f, 0.0f, 1.0f, "%.2f");
    changed |= ImGui::DragInt("修理の値段", &config.health.repairCost, 1.0f, 0, 10000);
    changed |= ImGui::DragInt("修理で戻る HP", &config.health.repairHeal, 0.5f, 0, 1000);
    ImGui::SeparatorText("ショップ");
    changed |= ImGui::DragInt("並ぶ数", &config.shop.offerCount, 0.05f, 1, 8);
    changed |= ImGui::DragInt("引き直し", &config.shop.rerollCost, 1.0f, 0, 10000);
    changed |= ImGui::DragInt("引き直しの上がり幅", &config.shop.rerollStep, 1.0f, 0, 10000);
    for (size_t i = 0; i < config.shop.upgradePrices.size(); ++i) {
        changed |= ImGui::DragInt(("強化 " + std::to_string(i + 1) + " 段目").c_str(), &config.shop.upgradePrices[i], 1.0f, 0, 10000);
    }
    return changed;
}

/// @brief パーク：一覧の追加・複製・削除と、名前・説明・値段・段の上限・効き目。
bool DrawPerks(SpawnConfig& config)
{
    bool changed = false;
    if (!config.heroes.enabled || !ImGui::CollapsingHeader("パーク")) {
        return false;
    }
    auto& perks = config.shop.perks;
    // まだ使っていない名前を付けて足す。
    auto add = [&](const PerkDefinition& preset) {
        PerkDefinition perk = preset;
        int number = 1;
        while (FindPerk(perks, "perk" + std::to_string(number))) {
            ++number;
        }
        perk.key = "perk" + std::to_string(number);
        perks.push_back(std::move(perk));
        changed = true;
    };
    ImGui::TextDisabled("持っているパークにもすぐ効く。段は、試す場（F4）で上げ下げできる。");
    for (size_t i = 0; i < perks.size(); ++i) {
        PerkDefinition& perk = perks[i];
        if (!ImGui::TreeNode(perk.key.c_str(), "%s%s", perk.name.empty() ? "（名前なし）" : perk.name.c_str(),
                             perk.effects.empty() ? "（効き目なし）" : "")) {
            continue;
        }
        ImGui::TextDisabled("設定での名前：%s", perk.key.c_str());
        changed |= EditText("名前", perk.name);
        changed |= EditText("説明", perk.text);
        changed |= ImGui::DragInt("値段", &perk.price, 1.0f, 0, 10000, "%d", ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::SliderInt("段の上限（0 で共通の上限）", &perk.maxTier, 0, 9, "%d", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SeparatorText("効き目（1段ぶん）");
        changed |= DrawPerkEffects(perk);
        const int last = perk.maxTier > 0 ? (std::min)(perk.maxTier, config.heroes.perkMaxTier) : config.heroes.perkMaxTier;
        ImGui::TextWrapped("Lv1：%s", PerkTotalText(perk, 1).c_str());
        if (last > 1) {
            ImGui::TextWrapped("Lv%d：%s", last, PerkTotalText(perk, last).c_str());
        }
        const bool copy = ImGui::SmallButton("複製");
        ImGui::SameLine();
        const bool remove = ImGui::SmallButton("このパークを消す");
        ImGui::TreePop();
        if (copy) {
            PerkDefinition copied = perk;
            copied.name += "（複製）";
            add(std::move(copied));
            break;
        }
        if (remove) {
            perks.erase(perks.begin() + static_cast<std::ptrdiff_t>(i));
            changed = true;
            break;
        }
    }
    if (ImGui::Button("新しいパークを足す")) {
        add({"", "新しいパーク", "", 150, 0, {{PerkStat::Armor, 10.0f}}});
    }
    return changed;
}

/// @brief 副武器：段で変わらない値と、Lv1〜5 の表と、説明文。値の並びは SurvivorSubWeaponConfig.h の Fields。
bool DrawSubWeapons(SpawnConfig& config)
{
    bool changed = false;
    if (!config.heroes.enabled || !ImGui::CollapsingHeader("副武器")) {
        return false;
    }
    // ラベルを空にしたいとき（表の中）は showLabel を偽にする。ctrl＋クリックで打ち込んだ値も、下限と上限で止める。
    auto drag = [&](const char* key, const char* label, auto& value, auto low, auto high, bool showLabel) {
        ImGui::PushID(key);
        const char* shown = showLabel ? label : "##value";
        if constexpr (std::is_same_v<std::remove_reference_t<decltype(value)>, int>) {
            changed |= ImGui::DragInt(shown, &value, 0.05f, low, high, "%d", ImGuiSliderFlags_AlwaysClamp);
        } else {
            changed |= ImGui::DragFloat(shown, &value, 0.01f, low, high, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        }
        ImGui::PopID();
    };
    SubWeaponConfig::ForEach(config.subWeapons, [&](SubWeapon weapon, auto& numbers) {
        using Numbers = std::remove_reference_t<decltype(numbers)>;
        const SubWeaponInfo& info = GetSubWeaponInfo(weapon);
        if (!ImGui::TreeNode(info.key, "%s", info.name)) {
            return;
        }
        Numbers::Fields(numbers, [&](const char* key, const char* label, auto& value, auto low, auto high) {
            drag(key, label, value, low, high, true);
        });
        if (ImGui::BeginTable("tiers", kMaxSubWeaponTier + 1,
                              ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("値", ImGuiTableColumnFlags_WidthStretch, 2.2f);
            for (int tier = 1; tier <= kMaxSubWeaponTier; ++tier) {
                ImGui::TableSetupColumn(("Lv" + std::to_string(tier)).c_str(), ImGuiTableColumnFlags_WidthStretch, 1.0f);
            }
            ImGui::TableHeadersRow();
            // 値ごとに1行、段ごとに1列。行の名前は Lv1 の一覧から取り、各列では同じ名前の値だけを描く。
            Numbers::Tier::Fields(numbers.tiers[0], [&](const char* rowKey, const char* rowLabel, auto&, auto, auto) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextWrapped("%s", rowLabel);
                ImGui::PushID(rowKey);
                for (size_t i = 0; i < numbers.tiers.size(); ++i) {
                    ImGui::TableNextColumn();
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    Numbers::Tier::Fields(numbers.tiers[i], [&](const char* key, const char* label, auto& value, auto low, auto high) {
                        if (std::string_view(key) == rowKey) {
                            drag(key, label, value, low, high, false);
                        }
                    });
                    ImGui::PopID();
                }
                ImGui::PopID();
            });
            ImGui::EndTable();
        }
        if (ImGui::TreeNode("説明文")) {
            ImGui::TextDisabled("{interval} のように書くと、上の表の値が入る（{prev.interval} は1つ前の段）。");
            SubWeaponText& text = config.subWeapons.texts[static_cast<size_t>(weapon)];
            for (int tier = 0; tier < kMaxSubWeaponTier; ++tier) {
                ImGui::PushID(tier);
                ImGui::Text("Lv%d", tier + 1);
                changed |= EditText("札の1行", text.effect[static_cast<size_t>(tier)]);
                ImGui::TextWrapped("→ %s", SubWeaponEffect(config.subWeapons, weapon, tier).c_str());
                changed |= EditText("詳しい説明", text.detail[static_cast<size_t>(tier)]);
                ImGui::TextWrapped("→ %s",
                                   FillSubWeaponText(config.subWeapons, weapon, tier, text.detail[static_cast<size_t>(tier)]).c_str());
                ImGui::PopID();
            }
            ImGui::TreePop();
        }
        ImGui::TreePop();
    });
    return changed;
}

/// @brief 武器の値（カスタマイズシューティング、計画書 p3 の W11）。
bool DrawWeapons(SpawnConfig& config)
{
    bool changed = false;
    if (!ImGui::CollapsingHeader("武器", ImGuiTreeNodeFlags_DefaultOpen)) {
        return false;
    }
    ImGui::TextDisabled("構えている武器にすぐ効く。");
    for (auto& weapon : config.weapons) {
        ImGui::PushID(weapon.key.c_str());
        if (ImGui::TreeNode(weapon.name.c_str())) {
            changed |= ImGui::DragFloat("威力の倍率", &weapon.damageScale, 0.01f, 0.05f, 20.0f, "%.2f");
            changed |= ImGui::DragFloat("発射間隔の倍率（小さいほど速い）", &weapon.reloadScale, 0.01f, 0.05f, 8.0f, "%.2f");
            changed |= ImGui::DragFloat("弾速の倍率", &weapon.speedScale, 0.01f, 0.1f, 6.0f, "%.2f");
            changed |= ImGui::DragFloat("熱の倍率", &weapon.heatScale, 0.01f, 0.0f, 8.0f, "%.2f");
            changed |= ImGui::DragFloat("ばらつき（度。負は形態のまま）", &weapon.spreadDeg, 0.1f, -1.0f, 45.0f, "%.1f");
            changed |= ImGui::DragFloat("爆発の半径（0はなし）", &weapon.blastRadius, 0.05f, 0.0f, 20.0f, "%.2f");
            if (weapon.blastRadius > 0.0f) {
                changed |= ImGui::DragFloat("爆発：当たった敵の倍率", &weapon.blastCenter, 0.01f, 0.0f, 10.0f, "%.2f");
                changed |= ImGui::DragFloat("爆発：まわりの倍率", &weapon.blastSplash, 0.01f, 0.0f, 10.0f, "%.2f");
            }
            changed |= ImGui::DragFloat("誘導の強さ（0はなし）", &weapon.homingPower, 0.02f, 0.0f, 5.0f, "%.2f");
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    return changed;
}
} // namespace survivor::tuning
#endif
