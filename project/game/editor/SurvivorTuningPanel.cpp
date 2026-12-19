#include "game/editor/SurvivorTuningPanel.h"
#include "game/editor/TuningSections.h"
#if defined(USE_IMGUI)
#include "externals/imgui/imgui.h"
#endif
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace survivor {

#if defined(USE_IMGUI)
namespace tuning {
std::string Clock(float seconds)
{
    const int total = (std::max)(0, static_cast<int>(seconds));
    std::ostringstream text;
    text << total / 60 << ":" << std::setw(2) << std::setfill('0') << total % 60;
    return text.str();
}
} // namespace tuning

namespace {
/// @brief 熱。
bool DrawHeat(SpawnConfig& config)
{
    bool changed = false;
    if (!ImGui::CollapsingHeader("熱", ImGuiTreeNodeFlags_DefaultOpen)) {
        return false;
    }
    auto& heat = config.heat;
    changed |= ImGui::Checkbox("熱を使う", &heat.enabled);
    changed |= ImGui::DragFloat("熱の上限", &heat.maxHeat, 1.0f, 10.0f, 400.0f, "%.0f");
    changed |= ImGui::DragFloat("1発の熱", &heat.heatPerShot, 0.1f, 0.0f, 30.0f, "%.1f");
    changed |= ImGui::DragFloat("冷え始めるまで（秒）", &heat.coolDelay, 0.05f, 0.0f, 5.0f, "%.2f");
    changed |= ImGui::DragFloat("止めたときの冷え（毎秒）", &heat.coolPerSecond, 0.5f, 0.0f, 200.0f, "%.1f");
    changed |= ImGui::DragFloat("撃ちながらの冷え（毎秒）", &heat.coolPerSecondWhileFiring, 0.25f, 0.0f, 100.0f, "%.2f");
    changed |= ImGui::DragFloat("オーバーヒート（秒）", &heat.overheatSeconds, 0.05f, 0.0f, 10.0f, "%.2f");
    heat.maxHeat = (std::max)(1.0f, heat.maxHeat);
    return changed;
}

/// @brief 経験値の曲線。主なレベルまでに要る合計と、欠片の数の目安を表にする。
bool DrawExperience(SpawnConfig& config)
{
    bool changed = false;
    if (!ImGui::CollapsingHeader("経験値の曲線", ImGuiTreeNodeFlags_DefaultOpen)) {
        return false;
    }
    ImGui::TextDisabled("次のレベルまで = base + growth × (Lv-1)^power");
    changed |= ImGui::DragFloat("base", &config.levelBase, 0.5f, 1.0f, 1000.0f, "%.1f");
    changed |= ImGui::DragFloat("growth", &config.levelGrowth, 0.5f, 0.0f, 1000.0f, "%.1f");
    changed |= ImGui::DragFloat("power", &config.levelPower, 0.01f, 0.5f, 3.0f, "%.2f");
    changed |= ImGui::DragInt("欠片1つの経験値", &config.valuePerShard, 0.2f, 1, 500);
    if (ImGui::TreeNode("欠片の育ち方と見た目")) {
        auto& shards = config.shards;
        changed |= ImGui::SliderFloat("拾えるまでの秒", &shards.pickupDelay, 0.0f, 1.0f, "%.2f秒");
        changed |= ImGui::SliderFloat("くっつく距離（0 でくっつかない）", &shards.mergeRadius, 0.0f, 3.0f, "%.2f");
        changed |= ImGui::SliderFloat("近くの欠片へ寄る範囲", &shards.gatherRadius, 0.0f, 8.0f, "%.1f");
        changed |= ImGui::SliderFloat("近くの欠片へ寄る速さ", &shards.gatherSpeed, 0.0f, 6.0f, "%.1f");
        changed |= ImGui::SliderInt4("緑・青・紫・金になる欠片の数", shards.tierShards.data(), 1, 300);
        changed |= ImGui::SliderInt("虹になる欠片の数", &shards.tierShards[4], 1, 600);
        changed |= ImGui::SliderFloat("1段ごとの経験値の上乗せ", &shards.tierBonus, 0.0f, 0.2f, "%.3f");
        changed |= ImGui::SliderFloat("吸い寄せの曲がりやすさ", &shards.steer, 1.0f, 40.0f, "%.1f");
        changed |= ImGui::Checkbox("六角形の枠に EXP（切ると E / E+）", &shards.hexagon);
        changed |= ImGui::SliderFloat("大きさ", &shards.size, 0.5f, 2.5f, "×%.2f");
        changed |= ImGui::SliderFloat("上下の揺れ", &shards.bob, 0.0f, 0.3f, "%.2f");
        changed |= ImGui::SliderFloat("揺れの速さ", &shards.bobSpeed, 0.0f, 10.0f, "%.1f");
        changed |= ImGui::SliderFloat("大きさの脈打ち", &shards.pulse, 0.0f, 0.3f, "%.2f");
        changed |= ImGui::SliderFloat("虹の流れる速さ", &shards.rainbowSpeed, -3.0f, 3.0f, "%.2f");
        ImGui::TreePop();
    }
    changed |= ImGui::DragFloat("引き寄せの半径", &config.magnetRadius, 0.05f, 0.5f, 30.0f, "%.2f");
    changed |= ImGui::DragInt("Lv の上限", &config.maxLevel, 0.2f, 2, 99);
    if (ImGui::BeginTable("levelCurve", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("Lv");
        ImGui::TableSetupColumn("次まで");
        ImGui::TableSetupColumn("合計");
        ImGui::TableSetupColumn("欠片（合計）");
        ImGui::TableHeadersRow();
        int total = 0;
        for (int level = 1; level <= 30; ++level) {
            const int next = config.ExpToNextLevel(level);
            if (level == 1 || level == 4 || level % 5 == 0) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%d→%d", level, level + 1);
                ImGui::TableNextColumn();
                ImGui::Text("%d", next);
                ImGui::TableNextColumn();
                ImGui::Text("%d", total + next);
                ImGui::TableNextColumn();
                ImGui::Text("%d", (total + next + config.valuePerShard - 1) / (std::max)(1, config.valuePerShard));
            }
            total += next;
        }
        ImGui::EndTable();
    }
    return changed;
}

/// @brief ダメージの数字と、主武器の形態の値。
bool DrawNumbersAndForms(SpawnConfig& config)
{
    bool changed = false;
    if (!ImGui::CollapsingHeader("ダメージの数字と形態")) {
        return false;
    }
    ImGui::SeparatorText("ダメージの数字");
    changed |= ImGui::Checkbox("数字を出す", &config.damageNumbers.enabled);
    changed |= ImGui::DragInt("同時に出す数", &config.damageNumbers.maxActive, 0.2f, 1, 80);
    changed |= ImGui::DragFloat("出ている秒数", &config.damageNumbers.lifeSeconds, 0.01f, 0.1f, 3.0f, "%.2f");
    changed |= ImGui::DragFloat("文字の大きさ", &config.damageNumbers.scale, 0.01f, 0.3f, 3.0f, "x%.2f");
    changed |= ImGui::DragFloat("大きな数字（主砲の何倍から）", &config.damageNumbers.bigRatio, 0.05f, 1.0f, 20.0f, "x%.2f");
    changed |= ImGui::DragFloat("まとめる秒数", &config.damageNumbers.mergeSeconds, 0.01f, 0.0f, 1.0f, "%.2f");
    ImGui::SeparatorText("形態（倍率・扇・ばらつき・太さは次に選んだときから、印・跳ね返り・放電はすぐ効く）");
    for (auto& form : config.forms) {
        ImGui::PushID(form.key);
        ImGui::TextUnformatted(form.name);
        changed |= ImGui::DragFloat("連射の倍率", &form.reloadScale, 0.01f, 0.05f, 5.0f, "%.2f");
        changed |= ImGui::DragFloat("威力の倍率", &form.damageScale, 0.01f, 0.05f, 10.0f, "%.2f");
        changed |= ImGui::DragFloat("熱の倍率", &form.heatScale, 0.01f, 0.0f, 5.0f, "%.2f");
        // 固有の能力。持っている形態だけ出す。
        if (form.fanAngle > 0.0f) {
            changed |= ImGui::DragFloat("扇の角度", &form.fanAngle, 0.2f, 1.0f, 60.0f, "%.1f°");
        }
        if (form.spreadDeg >= 0.0f) {
            changed |= ImGui::DragFloat("弾のばらつき", &form.spreadDeg, 0.2f, 0.0f, 45.0f, "%.1f°");
        }
        if (form.markDetonation) {
            changed |= ImGui::DragInt("爆破までの命中", &form.markHits, 0.05f, 1, 8);
        }
        if (form.wallBounces > 0) {
            changed |= ImGui::DragInt("壁で跳ね返る回数", &form.wallBounces, 0.05f, 1, 8);
        }
        if (form.chainExtraTargets > 0) {
            changed |= ImGui::DragInt("放電の届く数（足す）", &form.chainExtraTargets, 0.05f, 1, 5);
            changed |= ImGui::DragFloat("放電の距離の倍率", &form.chainRadiusScale, 0.02f, 0.5f, 3.0f, "x%.2f");
        }
        if (form.railPierce > 0) {
            changed |= ImGui::DragFloat("ため撃ちの太さ", &form.railWidth, 0.02f, 0.5f, 5.0f, "x%.2f");
            changed |= ImGui::DragInt("ため撃ちの貫通（足す）", &form.railPierce, 0.05f, 0, 8);
        }
        ImGui::PopID();
    }
    return changed;
}

/// @brief 弾の軌跡のにじみと、拾い物の光り方。
bool DrawGlow(SpawnConfig& config)
{
    bool changed = false;
    if (!ImGui::CollapsingHeader("光り方")) {
        return false;
    }
    auto& glow = config.glow;
    ImGui::SeparatorText("弾の軌跡のにじみ");
    changed |= ImGui::DragFloat("強さ", &glow.trailBloomIntensity, 0.02f, 0.0f, 8.0f, "%.2f");
    changed |= ImGui::DragFloat("明るさ", &glow.trailBloomGain, 0.02f, 0.0f, 4.0f, "%.2f");
    changed |= ImGui::DragFloat("広がり", &glow.trailBloomScatter, 0.01f, 0.0f, 0.9f, "%.2f");
    changed |= ImGui::DragFloat("半径", &glow.trailBloomRadius, 0.01f, 0.25f, 2.0f, "%.2f");
    ImGui::SeparatorText("弾の軌跡の尾");
    changed |= ImGui::DragFloat("尾の明るさ（先端に対して）", &glow.trailTailBrightness, 0.01f, 0.0f, 2.0f, "x%.2f");
    changed |= ImGui::DragFloat("薄れ方（大きいほど尾まで色を保つ）", &glow.trailFadeCurve, 0.02f, 0.2f, 6.0f, "%.2f");
    changed |= ImGui::DragFloat("尾の太さ（先端に対して）", &glow.trailTailWidth, 0.01f, 0.0f, 2.0f, "x%.2f");
    changed |= ImGui::DragFloat("軌跡が残る秒", &glow.trailSeconds, 0.005f, 0.02f, 1.5f, "%.3f");
    ImGui::SeparatorText("拾い物");
    changed |= ImGui::DragFloat("輪の半径（0 で無し）", &glow.lootRingRadius, 0.01f, 0.0f, 2.0f, "%.2f");
    changed |= ImGui::DragFloat("輪の太さ", &glow.lootRingWidth, 0.005f, 0.0f, 0.5f, "%.3f");
    changed |= ImGui::DragFloat("光の尾の秒（0 で無し）", &glow.lootTrailSeconds, 0.005f, 0.0f, 1.0f, "%.3f");
    changed |= ImGui::DragFloat("光の尾の太さ", &glow.lootTrailWidth, 0.005f, 0.0f, 1.0f, "%.3f");
    changed |= ImGui::DragFloat("拾った光の秒（0 で無し）", &glow.collectFlashSeconds, 0.005f, 0.0f, 2.0f, "%.3f");
    changed |= ImGui::DragFloat("拾った光の半径", &glow.collectFlashRadius, 0.02f, 0.0f, 6.0f, "%.2f");
    return changed;
}
} // namespace
#endif

bool DrawAbilityEditor(const char* label, AbilityDefinition& ability)
{
#if defined(USE_IMGUI)
    return tuning::DrawAbility(label, ability);
#else
    (void)label;
    (void)ability;
    return false;
#endif
}

TuningPanelResult DrawTuningPanel(SpawnConfig& config, bool& open, bool& pauseWhileOpen, const std::string& status,
                                  const TuningSnapshot& snapshot)
{
    TuningPanelResult result;
#if defined(USE_IMGUI)
    if (!open || !ImGui::GetCurrentContext()) {
        return result;
    }
    ImGui::SetNextWindowPos({20, 90}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({460, 640}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("育つ戦車の調整 / F2", &open)) {
        ImGui::End();
        return result;
    }
    ImGui::Text("区画 %s   Lv %d   敵 %d   %.0f fps", tuning::Clock(snapshot.elapsed).c_str(), snapshot.level, snapshot.alive,
                snapshot.fps);
    ImGui::Text("熱 %.0f / %.0f   オーバーヒート %d 回   生存数の目標 %.0f", snapshot.heat, snapshot.heatMax, snapshot.overheats,
                config.ShapeTarget(snapshot.elapsed));
    ImGui::Checkbox("開いている間は止める", &pauseWhileOpen);
    ImGui::TextDisabled("変えた値はすぐ効く。保存で %s に書く。", snapshot.configPath.empty() ? "設定ファイル" : snapshot.configPath.c_str());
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
    result.changed |= tuning::DrawEndless(config, snapshot, result.timelineChanged);
    result.changed |= tuning::DrawHeroes(config);
    result.changed |= tuning::DrawWavesAndShop(config);
    result.changed |= tuning::DrawPerks(config);
    result.changed |= tuning::DrawSubWeapons(config);
    result.changed |= tuning::DrawWeapons(config);
    result.changed |= tuning::DrawStages(config);
    result.changed |= tuning::DrawElites(config);
    result.changed |= DrawGlow(config);
    ImGui::SeparatorText("ここから下は、前からある値");
    result.changed |= DrawHeat(config);
    result.changed |= DrawExperience(config);
    result.changed |= tuning::DrawThreatAndRival(config, snapshot.elapsed);
    result.changed |= tuning::DrawSpawns(config);
    result.changed |= DrawNumbersAndForms(config);
    ImGui::End();
#else
    (void)config;
    (void)open;
    (void)pauseWhileOpen;
    (void)status;
    (void)snapshot;
#endif
    return result;
}
} // namespace survivor
