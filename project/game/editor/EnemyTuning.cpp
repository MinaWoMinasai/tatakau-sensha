#include "game/editor/TuningSections.h"
#if defined(USE_IMGUI)
#include "externals/imgui/imgui.h"
#include <string>

namespace survivor::tuning {
/// @brief 群れと包囲の数の倍率。
bool DrawStages(SpawnConfig& config)
{
    bool changed = false;
    if (!ImGui::CollapsingHeader("群れ")) {
        return changed;
    }
    changed |= ImGui::DragFloat("群れと包囲の数の倍率", &config.stages.swarmScale, 0.01f, 0.05f, 3.0f, "x%.2f");
    return changed;
}

/// @brief ステージ2からの新しい敵。
bool DrawElites(SpawnConfig& config)
{
    bool changed = false;
    if (!ImGui::CollapsingHeader("新しい敵")) {
        return false;
    }
    auto& elites = config.elites;
    changed |= ImGui::DragInt("出始めるステージ", &elites.fromStage, 0.05f, 1, 4);
    ImGui::SeparatorText("ばらばらな三角");
    changed |= ImGui::DragFloat("群れの中の割合", &elites.erraticRatio, 0.01f, 0.0f, 1.0f, "%.2f");
    changed |= ImGui::DragFloat("揺れの強さ", &elites.erraticStrength, 0.02f, 0.0f, 6.0f, "%.2f");
    changed |= ImGui::DragFloat("揺れの速さ", &elites.erraticFrequency, 0.05f, 0.0f, 20.0f, "%.2f");
    ImGui::SeparatorText("回復する敵");
    changed |= ImGui::DragFloat("最初に出る秒##healer", &elites.healerFirst, 0.5f, 0.0f, 300.0f, "%.0f");
    changed |= ImGui::DragFloat("湧く間隔##healer", &elites.healerInterval, 0.5f, 1.0f, 300.0f, "%.0f");
    changed |= ImGui::DragInt("同時の上限##healer", &elites.healerMaxAlive, 0.05f, 0, 20);
    changed |= ImGui::DragFloat("HPの倍率##healer", &elites.healerHpScale, 0.02f, 0.1f, 30.0f, "x%.2f");
    changed |= ImGui::DragFloat("回復の間隔（秒）", &elites.healInterval, 0.02f, 0.1f, 30.0f, "%.2f");
    changed |= ImGui::DragFloat("回復の半径", &elites.healRadius, 0.05f, 0.5f, 40.0f, "%.2f");
    changed |= ImGui::DragFloat("回復の割合", &elites.healRatio, 0.005f, 0.0f, 1.0f, "%.3f");
    ImGui::SeparatorText("ワープする敵");
    changed |= ImGui::DragFloat("最初に出る秒##warper", &elites.warperFirst, 0.5f, 0.0f, 300.0f, "%.0f");
    changed |= ImGui::DragFloat("湧く間隔##warper", &elites.warperInterval, 0.5f, 1.0f, 300.0f, "%.0f");
    changed |= ImGui::DragInt("同時の上限##warper", &elites.warperMaxAlive, 0.05f, 0, 20);
    changed |= ImGui::DragFloat("HPの倍率##warper", &elites.warperHpScale, 0.02f, 0.1f, 30.0f, "x%.2f");
    changed |= ImGui::DragFloat("ワープの間隔（秒）", &elites.warpInterval, 0.02f, 1.0f, 30.0f, "%.2f");
    changed |= ImGui::DragFloat("自機からの距離", &elites.warpDistance, 0.05f, 2.0f, 40.0f, "%.2f");
    ImGui::SeparatorText("地雷をまく敵");
    changed |= ImGui::DragFloat("最初に出る秒##layer", &elites.mineLayerFirst, 0.5f, 0.0f, 300.0f, "%.0f");
    changed |= ImGui::DragFloat("湧く間隔##layer", &elites.mineLayerInterval, 0.5f, 1.0f, 300.0f, "%.0f");
    changed |= ImGui::DragInt("同時の上限##layer", &elites.mineLayerMaxAlive, 0.05f, 0, 20);
    changed |= ImGui::DragFloat("HPの倍率##layer", &elites.mineLayerHpScale, 0.02f, 0.1f, 30.0f, "x%.2f");
    changed |= ImGui::DragFloat("地雷を置く間隔（秒）", &elites.layInterval, 0.02f, 0.2f, 30.0f, "%.2f");
    changed |= ImGui::DragInt("地雷の上限", &elites.mineMaxAlive, 0.1f, 0, 100);
    changed |= ImGui::DragFloat("反応するまで（秒）", &elites.mineArmSeconds, 0.02f, 0.0f, 10.0f, "%.2f");
    changed |= ImGui::DragFloat("残る秒", &elites.mineLifeSeconds, 0.1f, 1.0f, 120.0f, "%.1f");
    changed |= ImGui::DragFloat("反応する半径", &elites.mineTriggerRadius, 0.02f, 0.2f, 20.0f, "%.2f");
    changed |= ImGui::DragFloat("爆発の半径##mine", &elites.mineBlastRadius, 0.02f, 0.2f, 30.0f, "%.2f");
    changed |= ImGui::DragInt("爆発のダメージ", &elites.mineDamage, 0.1f, 0, 500);
    return changed;
}

/// @brief 脅威の段階と宿敵。
bool DrawThreatAndRival(SpawnConfig& config, float elapsed)
{
    bool changed = false;
    if (!ImGui::CollapsingHeader("脅威の段階と宿敵", ImGuiTreeNodeFlags_DefaultOpen)) {
        return false;
    }
    auto& threat = config.threat;
    ImGui::TextDisabled("今の段階：Lv%d（変えた値は、これから湧く敵から効く）", config.ThreatStage(elapsed));
    changed |= ImGui::DragFloat("1段の長さ（秒）", &threat.stageSeconds, 1.0f, 5.0f, 600.0f, "%.0f");
    changed |= ImGui::DragInt("段の上限", &threat.maxStage, 0.1f, 1, 30);
    changed |= ImGui::DragFloat("敵のHP（1段ごと、割合）", &threat.enemyHpPerStage, 0.01f, 0.0f, 3.0f, "+%.2f");
    changed |= ImGui::DragInt("群れの数（1段ごと）", &threat.swarmCountPerStage, 0.1f, 0, 20);
    changed |= ImGui::DragFloat("群れの間隔（1段ごとの倍率）", &threat.swarmIntervalScalePerStage, 0.005f, 0.2f, 2.0f, "×%.3f");
    changed |= ImGui::DragFloat("群れの最高速度（1段ごと）", &threat.swarmSpeedPerStage, 0.05f, 0.0f, 5.0f, "+%.2f");
    changed |= ImGui::DragInt("敵戦車の上限（1段ごと）", &threat.tankMaxAlivePerStage, 0.1f, 0, 10);
    ImGui::SeparatorText("包囲の輪");
    changed |= ImGui::DragInt("始まる段", &threat.ringFromStage, 0.1f, 1, 30);
    changed |= ImGui::DragFloat("間隔（秒）", &threat.ringInterval, 0.5f, 1.0f, 300.0f, "%.1f");
    changed |= ImGui::DragInt("三角の数", &threat.ringCount, 0.2f, 0, 60);
    changed |= ImGui::DragFloat("半径", &threat.ringRadius, 0.1f, 5.0f, 40.0f, "%.1f");
    ImGui::SeparatorText("予告と、寄ってくる敵");
    changed |= ImGui::DragFloat("予告してから湧くまで（秒）", &config.telegraph.lead, 0.05f, 0.0f, 5.0f, "%.2f");
    changed |= ImGui::DragInt("寄ってくる敵の上限", &config.telegraph.maxChasers, 1.0f, 0, 400);
    auto& heavy = config.heavySquare;
    changed |= ImGui::DragInt("重い四角：始まる段", &heavy.fromStage, 0.1f, 1, 30);
    changed |= ImGui::DragFloat("重い四角：間隔（秒）", &heavy.interval, 0.25f, 0.5f, 120.0f, "%.2f");
    changed |= ImGui::DragInt("重い四角：数", &heavy.count, 0.1f, 0, 20);
    changed |= ImGui::DragFloat("重い四角：HP の倍率", &heavy.hpScale, 0.1f, 0.1f, 50.0f, "x%.1f");
    changed |= ImGui::DragFloat("重い四角：最高速度", &heavy.maxSpeed, 0.05f, 0.0f, 20.0f, "%.2f");
    auto& lunge = config.lungePentagon;
    changed |= ImGui::DragInt("突進する五角：始まる段", &lunge.fromStage, 0.1f, 1, 30);
    changed |= ImGui::SliderFloat("突進する五角：割合", &lunge.chance, 0.0f, 1.0f, "%.2f");
    changed |= ImGui::DragFloat("突進する五角：突進の速さ", &lunge.lungeSpeed, 0.1f, 0.0f, 40.0f, "%.1f");
    changed |= ImGui::DragFloat("突進する五角：周期（秒）", &lunge.interval, 0.05f, 0.5f, 20.0f, "%.2f");
    changed |= ImGui::DragFloat("突進する五角：溜め（秒）", &lunge.windup, 0.02f, 0.0f, 3.0f, "%.2f");
    ImGui::SeparatorText("宿敵（出口の時刻に現れる）");
    changed |= ImGui::Checkbox("宿敵を出す", &config.rival.enabled);
    changed |= ImGui::DragInt("宿敵のHP", &config.rival.hp, 10.0f, 1, 100000);
    changed |= ImGui::DragInt("宿敵の経験値", &config.rival.exp, 5.0f, 0, 10000);
    changed |= ImGui::SliderFloat("宿敵がいる間の湧く数（倍）", &config.rival.spawnCountScale, 0.0f, 1.5f, "×%.2f");
    changed |= ImGui::SliderFloat("宿敵がいる間の上限（倍）", &config.rival.spawnMaxScale, 0.0f, 1.5f, "×%.2f");
    changed |= ImGui::SliderInt("誘導弾：1回の数（0 で無し）", &config.rival.homingCount, 0, 6);
    changed |= ImGui::SliderFloat("誘導弾：速さ（ふつうの弾に対して）", &config.rival.homingSpeed, 0.1f, 2.0f, "×%.2f");
    changed |= ImGui::SliderFloat("誘導弾：曲がる速さ（度/秒）", &config.rival.homingTurn, 0.0f, 360.0f, "%.0f");
    changed |= ImGui::SliderFloat("誘導弾：消えるまで（秒）", &config.rival.homingSeconds, 0.5f, 10.0f, "%.1f");
    changed |= ImGui::SliderFloat("突進：予告の秒（0 で今まで）", &config.rival.dashWarning, 0.0f, 3.0f, "%.2f");
    changed |= ImGui::SliderFloat("突進：予告の線の太さ", &config.rival.dashLine, 0.02f, 1.0f, "%.2f");
    changed |= ImGui::SliderFloat("突進：ゆれの強さ（0 で無し）", &config.rival.dashShake, 0.0f, 1.0f, "%.2f");
    return changed;
}

/// @brief 湧き方。図形の生存数の目標は、点を直接いじり、曲線を下に描く。
bool DrawSpawns(SpawnConfig& config)
{
    bool changed = false;
    if (!ImGui::CollapsingHeader("湧き方")) {
        return false;
    }
    changed |= ImGui::DragFloat("出口が開く（秒）", &config.exitOpenSeconds, 1.0f, 10.0f, 900.0f, "%.0f");
    changed |= ImGui::DragFloat("1秒に湧く上限", &config.maxSpawnsPerSecond, 0.5f, 0.5f, 200.0f, "%.1f");
    if (config.growth.enabled) {
        ImGui::TextColored({1.0f, 0.8f, 0.3f, 1.0f}, "足し続ける湧き（上の「無限の場：かんたん調整」）の間は、下の生存数の目標は使わない");
    }
    ImGui::SeparatorText("図形の生存数の目標（秒, 数）");
    for (size_t i = 0; i < config.shapeTargetAlive.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        float point[2]{config.shapeTargetAlive[i].first, config.shapeTargetAlive[i].second};
        if (ImGui::DragFloat2("##point", point, 1.0f, 0.0f, 1200.0f, "%.0f")) {
            config.shapeTargetAlive[i] = {point[0], point[1]};
            changed = true;
        }
        ImGui::SameLine();
        if (config.shapeTargetAlive.size() > 1 && ImGui::SmallButton("消す")) {
            config.shapeTargetAlive.erase(config.shapeTargetAlive.begin() + static_cast<std::ptrdiff_t>(i));
            changed = true;
            ImGui::PopID();
            break;
        }
        ImGui::PopID();
    }
    if (ImGui::SmallButton("点を足す")) {
        const auto last = config.shapeTargetAlive.empty() ? std::pair<float, float>{0.0f, 24.0f} : config.shapeTargetAlive.back();
        config.shapeTargetAlive.emplace_back(last.first + 60.0f, last.second);
        changed = true;
    }
    changed |= ImGui::DragFloat("最後の点より後（毎分）", &config.shapeOvertimePerMinute, 0.5f, 0.0f, 300.0f, "%.1f");
    float curve[61]{};
    for (int i = 0; i <= 60; ++i) {
        curve[i] = config.ShapeTarget(static_cast<float>(i) * 5.0f);
    }
    ImGui::PlotLines("##target", curve, 61, 0, "生存数の目標 0:00〜5:00", 0.0f, 260.0f, {0.0f, 70.0f});
    ImGui::SeparatorText("群れ・敵戦車・大五角");
    changed |= ImGui::DragFloat("三角の群れ：間隔（秒）", &config.swarm.interval, 0.5f, 0.5f, 120.0f, "%.1f");
    changed |= ImGui::DragInt("三角の群れ：数", &config.swarmCount, 0.2f, 0, 40);
    changed |= ImGui::DragFloat("敵戦車：開始（秒）", &config.tanks.from, 1.0f, 0.0f, 600.0f, "%.0f");
    changed |= ImGui::DragFloat("敵戦車：間隔（秒）", &config.tanks.interval, 0.25f, 0.5f, 120.0f, "%.2f");
    changed |= ImGui::DragInt("敵戦車：同時の上限", &config.tanks.maxAlive, 0.1f, 0, 30);
    changed |= ImGui::DragFloat("大五角：開始（秒）", &config.bigPentagon.from, 1.0f, 0.0f, 600.0f, "%.0f");
    changed |= ImGui::DragFloat("大五角：間隔（秒）", &config.bigPentagon.interval, 0.5f, 0.5f, 300.0f, "%.1f");
    changed |= ImGui::DragInt("大五角：同時の上限", &config.bigPentagon.maxAlive, 0.1f, 0, 10);
    return changed;
}
} // namespace survivor::tuning
#endif
