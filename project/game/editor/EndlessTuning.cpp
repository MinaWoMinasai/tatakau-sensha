#include "game/editor/TuningSections.h"
#if defined(USE_IMGUI)
#include "externals/imgui/imgui.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <sstream>
#include <string>

namespace survivor::tuning {
namespace {
/// @brief 今の敵の数と湧き方、レベル。
void DrawEndlessStatus(const TuningSnapshot& snapshot)
{
    ImGui::SeparatorText("今の様子");
    const float perSecond = snapshot.growthCount / (std::max)(0.05f, snapshot.growthInterval);
    ImGui::Text("敵 %d / 上限 %.0f    %.2f秒ごとに %.1f体（毎秒 %.1f体）", snapshot.alive, snapshot.growthMaxAlive, snapshot.growthInterval,
                snapshot.growthCount, perSecond);
    ImGui::Text("敵の HP ×%.2f    敵の速さ ×%.2f（これから湧く敵）", snapshot.enemyHpScale, snapshot.enemySpeedScale);
    ImGui::Text("Lv %d    このランのレベルアップ %d 回（選ぶのを待っている %d）", snapshot.level, snapshot.levelUps,
                snapshot.pendingLevelUps);
}

/// @brief ネオン管の見た目。
bool DrawEndlessNeonLook(SpawnConfig& config)
{
    bool changed = false;
    if (ImGui::TreeNodeEx("光り方（ネオン管）", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& look = config.glow.neon;
        changed |= ImGui::Checkbox("ネオン管の見た目を使う（切ると前の光り方）", &look.enabled);
        ImGui::TextDisabled("敵の輪郭");
        changed |= ImGui::SliderFloat("芯の白さ（0 で色の付いた芯）", &look.enemyCoreWhite, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("芯の明るさ", &look.enemyCoreIntensity, 0.0f, 6.0f, "%.2f");
        changed |= ImGui::SliderFloat("にじみの明るさ", &look.enemyHaloIntensity, 0.0f, 3.0f, "%.2f");
        changed |= ImGui::SliderFloat("にじみの幅", &look.enemyHaloWidth, 1.0f, 6.0f, "%.2f");
        changed |= ImGui::SliderFloat("敵の色の明るさ", &look.enemyColor, 0.2f, 2.0f, "×%.2f");
        changed |= ImGui::Checkbox("敵の中を黒い平面にする（陰影と反射なし）", &look.flatBody);
        changed |= ImGui::SliderFloat("敵の線の太さ", &look.enemyLine, 0.2f, 2.0f, "×%.2f");
        changed |= ImGui::SliderFloat("近いにじみの強さ（0 で無し）", &look.nearGlow, 0.0f, 2.0f, "%.2f");
        changed |= ImGui::SliderFloat("近いにじみの広さ", &look.nearGlowRadius, 0.1f, 1.5f, "%.2f");
        ImGui::TextDisabled("背景（暗いほど光が際立つ）");
        changed |= ImGui::SliderFloat("雲", &look.nebula, 0.0f, 1.5f, "×%.2f");
        ImGui::TextDisabled("画面のブラウン管の効果（無限の場だけ）");
        changed |= ImGui::SliderFloat("残像（0 で無し）", &look.persistence, 0.0f, 1.3f, "×%.2f");
        changed |= ImGui::SliderFloat("走査線", &look.scanline, 0.0f, 1.5f, "×%.2f");
        changed |= ImGui::Checkbox("前のコマと混ぜてなじませる（TAA。動く線が少し重なる）", &look.temporal);
        changed |= ImGui::SliderFloat("画面の端の色ずれ", &look.colorShift, 0.0f, 1.5f, "×%.2f");
        changed |= ImGui::SliderFloat("床の格子", &look.worldGrid, 0.0f, 1.5f, "×%.2f");
        changed |= ImGui::SliderFloat("自機のまわりの格子", &look.localGrid, 0.0f, 1.5f, "×%.2f");
        changed |= ImGui::SliderFloat("敵のまわりの格子（上の値にさらに掛ける。0 で無し）", &look.enemyGrid, 0.0f, 1.5f, "×%.2f");
        changed |= ImGui::SliderFloat("壁の線", &look.walls, 0.0f, 1.5f, "×%.2f");
        changed |= ImGui::SliderFloat("床の明かり", &look.floorLight, 0.0f, 1.5f, "×%.2f");
        ImGui::TextDisabled("ブルーム");
        changed |= ImGui::SliderFloat("強さ（1 が上限）", &look.bloom, 0.0f, 1.0f, "×%.2f");
        changed |= ImGui::SliderFloat("敵が多いときの強さ", &look.crowdBloom, 0.2f, 1.0f, "×%.2f");
        changed |= ImGui::DragFloat("「多い」とする敵の数", &look.crowdCount, 1.0f, 1.0f, 400.0f, "%.0f体");
        ImGui::TreePop();
    }
    return changed;
}

/// @brief 自機の履帯戦車。
bool DrawEndlessPlayerLook(SpawnConfig& config)
{
    bool changed = false;
    if (ImGui::TreeNodeEx("自機（履帯戦車）", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& tank = config.glow.tank;
        changed |= ImGui::Checkbox("履帯戦車で描く（切ると前の自機）", &tank.enabled);
        changed |= ImGui::SliderFloat("線の太さ（敵の線に対して）", &tank.line, 0.3f, 2.5f, "×%.2f");
        changed |= ImGui::SliderFloat("自機の色の明るさ", &tank.brightness, 0.2f, 2.0f, "×%.2f");
        changed |= ImGui::SliderFloat("自機の近いにじみ（敵に対して）", &tank.nearGlow, 0.0f, 2.0f, "×%.2f");
        changed |= ImGui::SliderFloat("自機の大きさ（見た目だけ）", &tank.scale, 0.5f, 1.6f, "×%.2f");
        changed |= ImGui::SliderFloat("車体が回る速さ", &tank.turn, 2.0f, 30.0f, "%.0f");
        changed |= ImGui::SliderFloat("履帯の光の流れ", &tank.flow, 0.0f, 2.0f, "×%.2f");
        changed |= ImGui::ColorEdit3("自機の色", tank.color);
        ImGui::TreePop();
    }
    return changed;
}

/// @brief ボス。
bool DrawEndlessBossLook(SpawnConfig& config)
{
    bool changed = false;
    if (ImGui::TreeNodeEx("ボス（赤い履帯戦車）", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& boss = config.glow.bossTank;
        changed |= ImGui::Checkbox("履帯戦車で描く（切ると 3D のボス。次の出撃から）", &boss.enabled);
        changed |= ImGui::SliderFloat("ボスの大きさ（自機に対して、見た目だけ）", &boss.scale, 1.0f, 3.0f, "×%.2f");
        changed |= ImGui::SliderFloat("ボスの色の明るさ", &boss.brightness, 0.2f, 2.0f, "×%.2f");
        changed |= ImGui::ColorEdit3("ボスの色", boss.color, ImGuiColorEditFlags_HDR | ImGuiColorEditFlags_Float);
        changed |= ImGui::SliderFloat("ボスの弾の大きさ（自機の弾に対して）", &boss.bulletScale, 0.5f, 3.0f, "×%.2f");
        changed |= ImGui::SliderFloat("ボスの弾の速さ（次に撃つ弾から）", &boss.bulletSpeed, 0.3f, 1.5f, "×%.2f");
        changed |= ImGui::ColorEdit3("ボスの弾の色", boss.bulletColor, ImGuiColorEditFlags_HDR | ImGuiColorEditFlags_Float);
        ImGui::TreePop();
    }
    return changed;
}

/// @brief 自機の弾。
bool DrawEndlessNeedleLook(SpawnConfig& config)
{
    bool changed = false;
    if (ImGui::TreeNodeEx("自機の弾（細い針）", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& needle = config.glow.needle;
        changed |= ImGui::Checkbox("細い針で描く（切ると前の弾。次に撃つ弾から）", &needle.enabled);
        changed |= ImGui::SliderFloat("針の太さ（敵の線に対して）", &needle.line, 0.3f, 2.5f, "×%.2f");
        changed |= ImGui::SliderFloat("先の長さ（後ろ）", &needle.back, 0.1f, 2.0f, "%.2f");
        changed |= ImGui::SliderFloat("先の長さ（前）", &needle.front, 0.05f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("尾の長さ", &needle.tail, 0.0f, 4.0f, "%.2f");
        changed |= ImGui::SliderFloat("尾の明るさ", &needle.tailAlpha, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("弾の色の明るさ", &needle.brightness, 0.2f, 2.0f, "×%.2f");
        changed |= ImGui::SliderFloat("弾の近いにじみ（敵に対して）", &needle.nearGlow, 0.0f, 2.0f, "×%.2f");
        changed |= ImGui::Checkbox("虹色の弾", &needle.rainbow);
        changed |= ImGui::SliderFloat("虹色の流れる速さ（1秒に何周）", &needle.rainbowSpeed, -3.0f, 3.0f, "%.2f");
        changed |= ImGui::SliderFloat("場所による色のずれ（1単位で何周）", &needle.rainbowWave, -0.3f, 0.3f, "%.3f");
        changed |= ImGui::SliderFloat("尾の色のずれ（尾の端までで何周）", &needle.rainbowTail, -1.0f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("虹色の濃さ", &needle.rainbowSaturation, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("弾のブルーム", &needle.bloom, 0.0f, 1.0f, "×%.2f");
        ImGui::TreePop();
    }
    return changed;
}

/// @brief 爆発・破片・副武器。
bool DrawEndlessEffectLook(SpawnConfig& config)
{
    bool changed = false;
    if (ImGui::TreeNodeEx("爆発・破片・副武器（管の線）", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& effects = config.glow.effects;
        changed |= ImGui::Checkbox("管の線で描く（切ると前の演出）", &effects.enabled);
        changed |= ImGui::SliderFloat("演出の線の太さ", &effects.line, 0.3f, 3.0f, "×%.2f");
        changed |= ImGui::SliderFloat("演出の明るさ", &effects.brightness, 0.2f, 2.0f, "×%.2f");
        changed |= ImGui::SliderFloat("破片の数", &effects.debris, 0.0f, 1.0f, "×%.2f");
        changed |= ImGui::SliderFloat("火花の数", &effects.sparks, 0.0f, 1.0f, "×%.2f");
        changed |= ImGui::SliderFloat("倒したときの輪の大きさ", &effects.ring, 0.0f, 1.5f, "×%.2f");
        changed |= ImGui::SliderFloat("自機のまわりを薄くする半径", &effects.clearRadius, 0.0f, 8.0f, "%.1f");
        changed |= ImGui::SliderFloat("そこで残す濃さ", &effects.clearAlpha, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("演出の近いにじみ（敵に対して）", &effects.glow, 0.0f, 6.0f, "×%.2f");
        changed |= ImGui::SliderFloat("生まれた瞬間の明るさ", &effects.birth, 1.0f, 6.0f, "×%.2f");
        changed |= ImGui::SliderFloat("撃破の閃光", &effects.flash, 0.0f, 3.0f, "%.2f");
        changed |= ImGui::Checkbox("倒すと管の辺が割れて飛ぶ", &effects.edges);
        changed |= ImGui::SliderFloat("辺の飛ぶ速さ", &effects.edgeSpeed, 3.0f, 16.0f, "%.1f");
        changed |= ImGui::SliderFloat("辺の速さ・向きのばらつき", &effects.edgeVary, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("辺の減速", &effects.edgeDrag, 0.0f, 8.0f, "%.1f");
        changed |= ImGui::SliderFloat("辺が光っている秒", &effects.edgeHold, 0.15f, 1.0f, "%.2f");
        changed |= ImGui::SliderInt("ちかちかの回数", &effects.edgeBlink, 0, 4);
        changed |= ImGui::SliderFloat("ちかちかの間（秒）", &effects.edgeGap, 0.03f, 0.14f, "%.3f");
        changed |= ImGui::SliderFloat("消える時刻のずれ（秒）", &effects.edgeShift, 0.0f, 0.5f, "%.2f");
        changed |= ImGui::SliderFloat("辺の明るさ", &effects.edgeBright, 0.5f, 2.0f, "×%.2f");
        changed |= ImGui::Checkbox("点滅を弱める（ちかちかさせず、薄くして消す）", &effects.calmBlink);
        changed |= ImGui::SliderFloat("輪・欠け・火花の明るさ", &effects.soft, 0.0f, 1.0f, "×%.2f");
        changed |= ImGui::SliderFloat("欠け・火花の寿命", &effects.softLife, 0.2f, 1.5f, "×%.2f");
        changed |= ImGui::SliderFloat("重なった撃破の割り引き", &effects.overlap, 0.0f, 2.0f, "%.2f");
        changed |= ImGui::SliderFloat("色のばらつき（色相の度数）", &effects.hue, 0.0f, 90.0f, "±%.0f°");
        changed |= ImGui::SliderFloat("塵の数（1体あたり、0 で無し）", &effects.dust, 0.0f, 30.0f, "%.1f");
        changed |= ImGui::SliderFloat("塵の散る速さ", &effects.dustSpeed, 0.0f, 30.0f, "%.1f");
        changed |= ImGui::SliderFloat("塵の減速", &effects.dustDrag, 0.0f, 8.0f, "%.1f");
        changed |= ImGui::SliderFloat("塵の残る秒", &effects.dustLife, 0.2f, 6.0f, "%.1f秒");
        changed |= ImGui::SliderFloat("塵の大きさ", &effects.dustSize, 0.04f, 0.6f, "%.2f");
        changed |= ImGui::SliderFloat("塵の明るさ", &effects.dustBright, 0.0f, 3.0f, "×%.2f");
        changed |= ImGui::SliderFloat("塵の色の移り（消えるまでの度数）", &effects.dustHueDrift, -180.0f, 180.0f, "%.0f°");
        changed |= ImGui::SliderInt("塵の上限（場に出ている数）", &effects.dustMax, 0, 1500);
        changed |= ImGui::SliderFloat("敵が多いときの破片と火花", &effects.crowd, 0.0f, 1.0f, "×%.2f");
        changed |= ImGui::Checkbox("自機を光の上にもう一度重ねる", &effects.topMost);
        changed |= ImGui::SliderFloat("自機の黒い面の濃さ", &effects.plate, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("自機の黒い面の縁のぼかし", &effects.plateFeather, 0.0f, 0.6f, "%.2f");
        ImGui::TreePop();
    }
    return changed;
}

/// @brief 文字を減らした HUD。
bool DrawEndlessHud(SpawnConfig& config)
{
    bool changed = false;
    if (ImGui::TreeNodeEx("HUD（自機の下のゲージ）", ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= ImGui::Checkbox("文字を減らした HUD を使う（切ると前の HUD）", &config.hud.compact);
        changed |= ImGui::Checkbox("経験値のバーを画面の上に出す", &config.hud.topExpBar);
        changed |= ImGui::Checkbox("レベルアップでバーと輪を虹色にする", &config.hud.levelUpRainbow);
        changed |= ImGui::SliderFloat("ゲージの大きさ", &config.hud.scale, 0.5f, 2.5f, "×%.2f");
        changed |= ImGui::SliderFloat("自機からの縦の間", &config.hud.offset, -120.0f, 120.0f, "%.0f");
        changed |= ImGui::Checkbox("新しい強化の画面を使う（切ると前の画面。次に開いたときから）", &config.hud.levelUpScreen);
        changed |= ImGui::Checkbox("レベルアップの瞬間の演出（輪・ゆっくり・札が吸い込まれる）", &config.hud.levelUpEffect);
        changed |= ImGui::SliderFloat("画面が開くまでのゆっくりの秒", &config.hud.levelUpSlow, 0.0f, 1.0f, "%.2f");
        ImGui::TextDisabled("被弾と回復");
        changed |= ImGui::Checkbox("自機の上に数字で出す（切ると「ダメージ」などの文字）", &config.hud.hurtNumbers);
        changed |= ImGui::SliderFloat("被弾・回復の数字の大きさ", &config.hud.hurtScale, 0.5f, 2.5f, "×%.2f");
        changed |= ImGui::SliderFloat("画面の縁の赤（0 で無し）", &config.hud.hurtEdge, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("被弾の揺れ", &config.hud.hurtShake, 0.0f, 2.0f, "×%.2f");
        changed |= ImGui::SliderFloat("主武器の爆発の揺れ（光と画面の脈打ちはそのまま）", &config.hud.blastShake, 0.0f, 2.0f, "×%.2f");
        changed |= ImGui::SliderFloat("倒したときの揺れ（0 で無し）", &config.hud.killShake, 0.0f, 0.6f, "%.2f");
        changed |= ImGui::SliderFloat("倒したときの揺れの長さ", &config.hud.killShakeSeconds, 0.0f, 0.3f, "%.2f秒");
        changed |= ImGui::SliderFloat("倒したときの振動（0 で無し）", &config.hud.killVibrate, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("倒したときの振動の長さ", &config.hud.killVibrateSeconds, 0.0f, 0.3f, "%.2f秒");
        changed |= ImGui::SliderFloat("倒したときの揺れ・振動の最短の間", &config.hud.killInterval, 0.0f, 0.5f, "%.2f秒");
        changed |= ImGui::SliderFloat("演出のカメラの傾き（0 で真上から、1 で前の傾き）", &config.hud.cinematicTilt, 0.0f, 1.5f, "×%.2f");
        ImGui::TreePop();
    }
    return changed;
}

/// @brief 数字と HP バー。
bool DrawEndlessNumbers(SpawnConfig& config)
{
    bool changed = false;
    if (ImGui::TreeNodeEx("数字と HP バー", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& numbers = config.damageNumbers;
        changed |= ImGui::SliderFloat("ふつうの数字の濃さ", &numbers.alpha, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::SliderFloat("大きな数字の大きさ", &numbers.bigScale, 0.5f, 2.0f, "×%.2f");
        changed |= ImGui::SliderFloat("自機のまわりで薄くする半径", &numbers.nearRadius, 0.0f, 10.0f, "%.1f");
        changed |= ImGui::SliderFloat("自機のまわりで残す濃さ", &numbers.nearAlpha, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::Checkbox("小さい敵の HP バーを出す（中ボス・大きい敵はいつも出す）", &numbers.enemyHpBars);
        changed |= ImGui::Checkbox("ダメージの数字を出す", &numbers.enabled);
        changed |= ImGui::SliderFloat("数字の大きさ", &numbers.scale, 0.3f, 2.5f, "×%.2f");
        changed |= ImGui::SliderFloat("会心の数字の大きさ（金色・「!」付き）", &numbers.critScale, 0.5f, 4.0f, "×%.2f");
        changed |= ImGui::SliderFloat("同じ敵への命中をまとめる秒（0 でまとめない）", &numbers.mergeSeconds, 0.0f, 0.5f, "%.2f");
        changed |= ImGui::SliderFloat("数字が出ている秒", &numbers.lifeSeconds, 0.2f, 2.0f, "%.2f");
        ImGui::TreePop();
    }
    return changed;
}

/// @brief 敵の押し合い：塊を、隙間のある面にする。
bool DrawEndlessSeparation(SpawnConfig& config)
{
    bool changed = false;
    ImGui::SeparatorText("敵の押し合い（塊を面にする）");
    changed |= ImGui::SliderFloat("押し合う半径（当たりの半径の倍）", &config.separation.radiusScale, 0.5f, 3.0f, "×%.2f");
    ImGui::TextDisabled("1.0 が前の値。見た目の大きさは当たりの約2倍。大きいほど離れて並ぶ");
    changed |= ImGui::SliderFloat("押し戻す強さ（1回で重なりの何割）", &config.separation.strength, 0.0f, 1.0f, "%.2f");
    ImGui::TextDisabled("弱いほどくっつきながら層になる。1.0 は弾けて散らばる");
    changed |= ImGui::SliderFloat("1回で動かす上限（半径の倍。0 は上限なし）", &config.separation.maxPush, 0.0f, 1.0f, "%.2f");
    return changed;
}

/// @brief 湧く向き。
bool DrawEndlessSpawnDirection(SpawnConfig& config, const TuningSnapshot& snapshot)
{
    bool changed = false;
    ImGui::SeparatorText("湧く向き（自機の進む向きが基準）");
    changed |= ImGui::SliderFloat("前（±45度）", &config.spawnForward, 0.0f, 10.0f, "%.1f");
    changed |= ImGui::SliderFloat("横（左右）", &config.spawnSide, 0.0f, 10.0f, "%.1f");
    changed |= ImGui::SliderFloat("後ろ", &config.spawnBack, 0.0f, 10.0f, "%.1f");
    {
        const float sum = config.spawnForward + config.spawnSide + config.spawnBack;
        if (sum > 0.0f) {
            ImGui::TextDisabled("前 %.0f%%  横 %.0f%%  後ろ %.0f%%（止まっているときは、縁から均等）", config.spawnForward / sum * 100.0f,
                                config.spawnSide / sum * 100.0f, config.spawnBack / sum * 100.0f);
        } else {
            ImGui::TextDisabled("全部0：縁から均等（前の湧き方）");
        }
        const auto& sectors = snapshot.spawnSectors;
        ImGui::TextDisabled("このランで湧いた向き：前 %d  横 %d  後ろ %d  向きなし %d（今の自機の速さ %.1f）", sectors[0], sectors[1],
                            sectors[2], sectors[3], snapshot.moveSpeed);
    }
    return changed;
}

/// @brief 速さ：自機の歩きと、図形ごとの寄る速さ。自機より速いかを横に出す。
bool DrawEndlessSpeed(SpawnConfig& config, const TuningSnapshot& snapshot)
{
    bool changed = false;
    auto& growth = config.growth;
    const ImVec4 kRed{1.0f, 0.45f, 0.4f, 1.0f};
    const ImVec4 kGreen{0.5f, 1.0f, 0.6f, 1.0f};
    ImGui::SeparatorText("速さ（毎秒。ワールド単位）");
    changed |= ImGui::SliderFloat("自機の歩き", &config.heroes.walkSpeed, 1.0f, 10.0f, "%.2f");
    ImGui::TextDisabled("パーク（軽い足回り）の倍率はこれに掛かる");
    static constexpr std::array<const char*, 3> kShapes{"四角", "三角", "五角"};
    for (size_t i = 0; i < kShapes.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        auto& chase = config.shapeChase[i];
        char label[64];
        std::snprintf(label, sizeof(label), "%s の最高速度", kShapes[i]);
        changed |= ImGui::SliderFloat(label, &chase.second, 0.0f, 10.0f, "%.2f");
        ImGui::SameLine();
        const float now = chase.second * snapshot.enemySpeedScale;
        if (now >= config.heroes.walkSpeed) {
            ImGui::TextColored(kRed, "自機より速い（今 %.2f）", now);
        } else {
            ImGui::TextColored(kGreen, "自機より遅い（今 %.2f）", now);
        }
        std::snprintf(label, sizeof(label), "%s の加速（大きいほど急に向きを変える）", kShapes[i]);
        changed |= ImGui::DragFloat(label, &chase.first, 0.1f, 0.0f, 40.0f, "%.1f");
        ImGui::PopID();
    }
    float speedPercent = growth.speedPerMinute * 100.0f;
    if (ImGui::DragFloat("時間で速くなる（1分ごと）", &speedPercent, 0.1f, 0.0f, 30.0f, "+%.1f%%")) {
        growth.speedPerMinute = (std::max)(0.0f, speedPercent / 100.0f);
        changed = true;
    }
    changed |= ImGui::DragFloat("速くなる上限", &growth.speedMax, 0.01f, 1.0f, 3.0f, "×%.2f");
    ImGui::TextDisabled("速さの倍率：3分 ×%.2f  5分 ×%.2f  10分 ×%.2f（湧いたときに決まり、今いる敵は変わらない）",
                        growth.SpeedScale(180.0f), growth.SpeedScale(300.0f), growth.SpeedScale(600.0f));
    for (size_t i = 0; i < kShapes.size(); ++i) {
        const float speed = config.shapeChase[i].second;
        if (speed <= 0.0f) {
            continue;
        }
        if (speed >= config.heroes.walkSpeed) {
            ImGui::TextColored(kRed, "  %s：始めから自機より速い", kShapes[i]);
            continue;
        }
        // 1 + speedPerMinute × 分 = walk / speed になる時刻。上限で届かなければ追いつかない。
        const float need = config.heroes.walkSpeed / speed;
        if (growth.speedPerMinute <= 0.0f || need > (std::max)(1.0f, growth.speedMax)) {
            ImGui::TextColored(kGreen, "  %s：ずっと自機より遅い", kShapes[i]);
        } else {
            ImGui::TextColored(kRed, "  %s：%s から自機より速い", kShapes[i], Clock((need - 1.0f) / growth.speedPerMinute * 60.0f).c_str());
        }
    }
    return changed;
}

/// @brief 敵の固さ。
bool DrawEndlessToughness(SpawnConfig& config)
{
    bool changed = false;
    auto& growth = config.growth;
    ImGui::SeparatorText("敵の固さ");
    changed |= ImGui::DragFloat("HP の伸び（1分ごとの倍率）", &growth.hpPerMinute, 0.005f, 1.0f, 2.0f, "×%.3f");
    ImGui::TextDisabled("HP：3分 ×%.2f  5分 ×%.2f  10分 ×%.2f", growth.HpScale(180.0f), growth.HpScale(300.0f), growth.HpScale(600.0f));
    return changed;
}

/// @brief 湧き方：点の表と、まとめて変えるボタン。
bool DrawEndlessGrowth(SpawnConfig& config)
{
    bool changed = false;
    auto& growth = config.growth;
    ImGui::SeparatorText("湧き方（時刻ごとの点を直線でつなぐ）");
    ImGui::TextDisabled("間隔ごとに「一度に」の数を足す。生きている敵が上限に届くと待つ（倒しきれないと上限まで溜まる）。");
    auto scalePoints = [&](int column, float scale) {
        for (auto& point : growth.points) {
            if (column == 0) {
                point.interval = (std::clamp)(point.interval * scale, 0.05f, 30.0f);
            } else if (column == 1) {
                point.count = (std::clamp)(point.count * scale, 0.0f, 100.0f);
            } else {
                point.maxAlive = (std::clamp)(std::round(point.maxAlive * scale), 0.0f, 600.0f);
            }
        }
        changed = true;
    };
    ImGui::TextUnformatted("まとめて：");
    ImGui::SameLine();
    if (ImGui::SmallButton("数 ×0.8")) {
        scalePoints(1, 0.8f);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("数 ×1.25")) {
        scalePoints(1, 1.25f);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("上限 ×0.8")) {
        scalePoints(2, 0.8f);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("上限 ×1.25")) {
        scalePoints(2, 1.25f);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("間隔 ×1.25")) {
        scalePoints(0, 1.25f);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("間隔 ×0.8")) {
        scalePoints(0, 0.8f);
    }
    if (ImGui::BeginTable("growthPoints", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("時刻（秒）");
        ImGui::TableSetupColumn("間隔（秒）");
        ImGui::TableSetupColumn("一度に");
        ImGui::TableSetupColumn("上限");
        ImGui::TableSetupColumn("毎秒");
        ImGui::TableSetupColumn("");
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < growth.points.size(); ++i) {
            auto& point = growth.points[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            changed |= ImGui::DragFloat("##at", &point.at, 1.0f, 0.0f, 1800.0f, "%.0f");
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                std::stable_sort(growth.points.begin(), growth.points.end(), [](const auto& a, const auto& b) {
                    return a.at < b.at;
                });
            }
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            changed |= ImGui::DragFloat("##interval", &point.interval, 0.01f, 0.05f, 30.0f, "%.2f");
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            changed |= ImGui::DragFloat("##count", &point.count, 0.05f, 0.0f, 100.0f, "%.1f");
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            changed |= ImGui::DragFloat("##maxAlive", &point.maxAlive, 1.0f, 0.0f, 600.0f, "%.0f");
            ImGui::TableNextColumn();
            ImGui::Text("%.1f", point.count / (std::max)(0.05f, point.interval));
            ImGui::TableNextColumn();
            bool erased = false;
            if (growth.points.size() > 1 && ImGui::SmallButton("消す")) {
                growth.points.erase(growth.points.begin() + static_cast<std::ptrdiff_t>(i));
                changed = true;
                erased = true;
            }
            ImGui::PopID();
            if (erased) {
                break;
            }
        }
        ImGui::EndTable();
    }
    if (ImGui::SmallButton("点を足す")) {
        auto point = growth.points.empty() ? SpawnConfig::SpawnGrowth::Point{} : growth.points.back();
        point.at += 60.0f;
        growth.points.push_back(point);
        changed = true;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("上限は160くらいまで（220ではコマ数が35まで落ちた）");
    float caps[61]{};
    float rates[61]{};
    for (int i = 0; i <= 60; ++i) {
        const auto point = growth.At(static_cast<float>(i) * 10.0f);
        caps[i] = point.maxAlive;
        rates[i] = point.count / (std::max)(0.05f, point.interval);
    }
    ImGui::PlotLines("##caps", caps, 61, 0, "上限 0:00〜10:00", 0.0f, 260.0f, {0.0f, 60.0f});
    ImGui::PlotLines("##rates", rates, 61, 0, "毎秒の湧き 0:00〜10:00", 0.0f, 25.0f, {0.0f, 60.0f});
    return changed;
}

/// @brief 大群：時間割の surge。
bool DrawEndlessSurges(SpawnConfig& config, bool& timelineChanged)
{
    bool changed = false;
    ImGui::SeparatorText("大群（その間だけ、間隔・数・上限を変える）");
    ImGui::TextDisabled("時刻を過ぎた大群は、変えても今の出撃では起きない");
    for (size_t i = 0; i < config.timeline.size(); ++i) {
        auto& event = config.timeline[i];
        if (event.kind != "surge") {
            continue;
        }
        ImGui::PushID(static_cast<int>(i));
        ImGui::Text("%s から %.0f 秒", Clock(event.at).c_str(), event.duration);
        ImGui::SameLine();
        if (ImGui::SmallButton("消す")) {
            config.timeline.erase(config.timeline.begin() + static_cast<std::ptrdiff_t>(i));
            changed = true;
            timelineChanged = true;
            ImGui::PopID();
            break;
        }
        changed |= ImGui::DragFloat("時刻（秒）", &event.at, 1.0f, 0.0f, 1800.0f, "%.0f");
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            timelineChanged = true;
        }
        changed |= ImGui::DragFloat("長さ（秒）", &event.duration, 0.5f, 0.0f, 300.0f, "%.0f");
        changed |= ImGui::DragFloat("間隔の倍率（小さいほど多い）", &event.intervalScale, 0.01f, 0.05f, 2.0f, "×%.2f");
        changed |= ImGui::DragFloat("一度に足す数の倍率", &event.countScale, 0.01f, 0.0f, 5.0f, "×%.2f");
        changed |= ImGui::DragInt("上限に足す", &event.maxAliveAdd, 0.5f, -200, 300);
        ImGui::PopID();
    }
    if (ImGui::SmallButton("大群を足す")) {
        SpawnConfig::TimelineEvent event;
        event.kind = "surge";
        event.at = 120.0f;
        for (const auto& other : config.timeline) {
            if (other.kind == "surge") {
                event.at = (std::max)(event.at, other.at + 120.0f);
            }
        }
        event.duration = 25.0f;
        event.intervalScale = 0.5f;
        event.countScale = 1.3f;
        event.maxAliveAdd = 20;
        event.text = "大群が来る";
        config.timeline.push_back(event);
        changed = true;
        timelineChanged = true;
    }
    return changed;
}

/// @brief 強化のしやすさ：敵ごとの経験値とレベルの曲線。
bool DrawEndlessLevelCurve(SpawnConfig& config)
{
    bool changed = false;
    ImGui::SeparatorText("強化のしやすさ（経験値）");
    changed |= ImGui::DragInt("三角の経験値", &config.waves.triangle, 0.2f, 0, 1000);
    changed |= ImGui::DragInt("四角の経験値", &config.waves.square, 0.2f, 0, 1000);
    changed |= ImGui::DragInt("五角の経験値", &config.waves.pentagon, 0.2f, 0, 1000);
    ImGui::TextDisabled("次のレベルまで = base + growth × (Lv-1)^power");
    changed |= ImGui::DragFloat("base（Lv1→2 に要る量）", &config.levelBase, 0.5f, 1.0f, 1000.0f, "%.1f");
    changed |= ImGui::DragFloat("growth（Lv が上がるほど増える量）", &config.levelGrowth, 0.5f, 0.0f, 1000.0f, "%.1f");
    changed |= ImGui::DragFloat("power（後半の重さ）", &config.levelPower, 0.01f, 0.5f, 3.0f, "%.2f");
    changed |= ImGui::DragFloat("欠片を引き寄せる半径", &config.magnetRadius, 0.05f, 0.5f, 30.0f, "%.2f");
    {
        const int square = (std::max)(1, config.waves.square);
        int total = 0;
        std::ostringstream text;
        text << "要る四角の数：";
        for (int level = 1; level < 20; ++level) {
            total += config.ExpToNextLevel(level);
            if (level + 1 == 5 || level + 1 == 10 || level + 1 == 15 || level + 1 == 20) {
                text << "Lv" << level + 1 << " まで " << (total + square - 1) / square << "体  ";
            }
        }
        ImGui::TextUnformatted(text.str().c_str());
    }
    return changed;
}

/// @brief 強化の出方と副武器。
bool DrawEndlessOffers(SpawnConfig& config)
{
    bool changed = false;
    ImGui::SeparatorText("強化の札と副武器");
    changed |= ImGui::SliderInt("主武器の札を必ず出す間（回に1回、0 で無し）", &config.heroes.mainOfferPity, 0, 8);
    changed |= ImGui::SliderFloat("副武器の威力", &config.heroes.subWeaponPower, 0.5f, 5.0f, "×%.2f");
    return changed;
}

/// @brief スパナ（途中の回復）の落ちる確率と回復量。
bool DrawEndlessHealDrop(SpawnConfig& config)
{
    bool changed = false;
    if (config.heroes.healDropHeal > 0.0f || config.heroes.healDropChance > 0.0f) {
        ImGui::SeparatorText("スパナ（途中の回復）");
        float chance = config.heroes.healDropChance * 100.0f;
        if (ImGui::SliderFloat("落ちる確率", &chance, 0.0f, 5.0f, "%.2f%%")) {
            config.heroes.healDropChance = (std::clamp)(chance / 100.0f, 0.0f, 1.0f);
            changed = true;
        }
        float heal = config.heroes.healDropHeal * 100.0f;
        if (ImGui::SliderFloat("回復（最大HPに対して）", &heal, 0.0f, 100.0f, "%.0f%%")) {
            config.heroes.healDropHeal = (std::clamp)(heal / 100.0f, 0.0f, 1.0f);
            changed = true;
        }
    }
    return changed;
}
} // namespace

/// @brief 無限の場のかんたん調整。速さ・湧き方・敵の固さ・大群・経験値・スパナを1か所にまとめる。
bool DrawEndless(SpawnConfig& config, const TuningSnapshot& snapshot, bool& timelineChanged)
{
    bool changed = false;
    if (!config.growth.enabled || !ImGui::CollapsingHeader("無限の場：かんたん調整", ImGuiTreeNodeFlags_DefaultOpen)) {
        return false;
    }
    ImGui::TextDisabled("ドラッグで変える（Ctrl+クリックで数字を打てる）。変えた値はすぐ効く。");

    DrawEndlessStatus(snapshot);
    changed |= DrawEndlessNeonLook(config);
    changed |= DrawEndlessPlayerLook(config);
    changed |= DrawEndlessBossLook(config);
    changed |= DrawEndlessNeedleLook(config);
    changed |= DrawEndlessEffectLook(config);
    changed |= DrawEndlessHud(config);
    changed |= DrawEndlessNumbers(config);
    changed |= DrawEndlessSeparation(config);
    changed |= DrawEndlessSpawnDirection(config, snapshot);
    changed |= DrawEndlessSpeed(config, snapshot);
    changed |= DrawEndlessToughness(config);
    changed |= DrawEndlessGrowth(config);
    changed |= DrawEndlessSurges(config, timelineChanged);
    changed |= DrawEndlessLevelCurve(config);
    changed |= DrawEndlessOffers(config);
    changed |= DrawEndlessHealDrop(config);
    return changed;
}
} // namespace survivor::tuning
#endif
