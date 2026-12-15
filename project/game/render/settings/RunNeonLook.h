#pragma once
#include "Struct.h"
#include <string>

namespace gameplay {
/// @brief ランごとのネオン管の見た目（SurvivorNeonLook が毎フレーム決める値の集まり）。既定値なら、見た目を足さない。
/// 経験値の敵の輪郭：芯の白さが負ならアクターと同じ輪郭。色の明るさ（倍）。
/// 背景の格子・アクターのまわりの格子・壁の線・床の明かりの明るさ（倍）。画面全体のブルーム（倍）。
struct RunNeonLook {
    float enemyCoreWhite = -1.0f;
    float enemyCoreIntensity = 2.8f;
    float enemyHaloIntensity = 0.5f;
    float enemyHaloWidth = 2.1f;
    float enemyColor = 1.0f;
    /// @brief 敵の中を黒い平面にするか、線の太さ・背景の雲・画面の端の色ずれ（倍）。
    bool enemyFlatBody = false;
    float enemyLine = 1.0f;
    float nebula = 1.0f;
    float colorShift = 1.0f;
    /// @brief 画面の残像と走査線（倍）、前のコマと混ぜるか（TAA）、敵の線の近いにじみの強さと広さ。
    float persistence = 1.0f;
    float scanline = 1.0f;
    bool temporal = true;
    float nearGlow = 0.0f;
    float nearGlowRadius = 0.5f;
    float worldGrid = 1.0f;
    float localGrid = 1.0f;
    float enemyGrid = 1.0f;
    float walls = 1.0f;
    float floorLight = 1.0f;
    float bloom = 1.0f;
    /// @brief 小さい敵の HP バーを出すか。
    bool smallEnemyHpBars = true;
    /// @brief 自機のまわりの HP と Q の弧を出すか、開発用の窓（BloomAndVignette）を隠すか。
    bool playerHpArc = true;
    bool playerUltimateArc = true;
    bool playerStaminaArcs = true; // バリアと近接のスタミナの弧（Q だけの遊び方では使わない）
    bool hideDevWindows = false;
    /// @brief 被弾の「ダメージ」の文字を出すかと、被弾の揺れの倍率。
    bool hurtText = true;
    float hurtShake = 1.0f;
    /// @brief 爆発・破片・副武器を管の線で描くか、その線の太さ・明るさ・破片と火花と輪の割合、自機のまわりを薄くする所。
    bool tubeEffects = false;
    float effectLine = 1.0f;
    float effectBrightness = 0.9f;
    float effectDebris = 1.0f;
    float effectSparks = 1.0f;
    float effectRing = 1.0f;
    float effectGlow = 0.0f;
    float effectBirth = 1.0f;
    float effectFlash = 0.0f;
    bool effectEdges = false;
    /// @brief 割れて飛ぶ辺と、脇役の割合。
    float edgeSpeed = 9.0f;
    float edgeVary = 0.6f;
    float edgeHold = 0.42f;
    int edgeBlink = 2;
    float edgeGap = 0.07f;
    float edgeShift = 0.18f;
    float edgeBright = 1.15f;
    float edgeDrag = 3.2f;
    float edgeLong = 1.3f;
    bool calmBlink = false;
    float effectSoft = 1.0f;
    float effectSoftLife = 1.0f;
    /// @brief 倒したときに残る塵と、色のばらつき（設定の意味は survivor::SpawnConfig の effects と同じ）。
    float dust = 0.0f;
    float dustSpeed = 6.0f;
    float dustDrag = 1.6f;
    float dustLife = 2.2f;
    float dustSize = 0.16f;
    float dustBright = 0.8f;
    int dustMax = 360;
    float hue = 0.0f;
    float dustHueDrift = 0.0f;
    float effectOverlap = 0.0f;
    float tankPlate = 1.0f;
    float tankPlateFeather = 0.0f;
    float effectClearRadius = 0.0f;
    float effectClearAlpha = 1.0f;
    myEngine::Vector3 effectClearCenter{};
    /// @brief 自機の戦車を、光を重ねた後にもう一度描くか。
    bool tankTopMost = false;
    /// @brief 自機を履帯戦車で描くか、その線・明るさ・近いにじみ・大きさ（倍）と色。
    bool playerTank = false;
    float tankLine = 1.0f;
    float tankBrightness = 1.0f;
    float tankNearGlow = 0.6f;
    float tankScale = 1.0f;
    myEngine::Vector4 tankColor{0.25f, 1.0f, 0.55f, 1.0f};
    /// @brief 自機の車体の形の名前（空なら標準の形）。
    std::string tankShape;
    /// @brief 車体の向き（ラジアン）、左右の履帯が進んだ長さ、今の速さ。
    float tankHullAngle = -myEngine::kHalfPi;
    float tankTreadLeft = 0.0f;
    float tankTreadRight = 0.0f;
    float tankSpeed = 0.0f;
    /// @brief 宿敵を履帯戦車で描くか、その大きさ（自機の見た目に対する倍）・明るさ・色と、車体の向き・履帯・速さ。
    bool bossTank = false;
    float bossTankScale = 1.8f;
    float bossTankBrightness = 1.0f;
    myEngine::Vector4 bossTankColor{2.0f, 0.25f, 0.2f, 1.0f};
    float bossHullAngle = -myEngine::kHalfPi;
    float bossTreadLeft = 0.0f;
    float bossTreadRight = 0.0f;
    float bossSpeed = 0.0f;
};
} // namespace gameplay
