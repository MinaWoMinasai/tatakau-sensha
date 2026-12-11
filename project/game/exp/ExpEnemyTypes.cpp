#include "ExpEnemyTypes.h"
#include "ExpEnemy.h"
#include "game/player/TankSpecialCombat.h"
#include <array>
#include <cstddef>

namespace {
// 並びは ExpEnemyType と同じ。{名前, モデル, 色, 体力, 経験値, 大きさ}
const std::array<ExpEnemyTypeParams, static_cast<size_t>(ExpEnemyType::ReflectArmor) + 1> kParams{{
    {"Square", "expBlock.obj", {1.0f, 0.86f, 0.20f, 1.0f}, 6, 8},
    {"Triangle", "expTriangle.obj", {1.0f, 0.30f, 0.35f, 1.0f}, 10, 14},
    {"Pentagon", "expPentagon.obj", {0.35f, 0.48f, 1.0f, 1.0f}, 24, 35},
    {"Shooter", "expEnemy.obj", {0.95f, 0.25f, 0.18f, 1.0f}, 14, 22},
    {"Charger", "expTriangle.obj", {1.60f, 0.36f, 0.10f, 1.0f}, 30, 28, {1.05f, 1.05f, 1.05f}},
    {"Sniper", "expEnemy.obj", {1.40f, 0.16f, 0.72f, 1.0f}, 24, 30, {0.90f, 1.10f, 0.90f}},
    {"Skirmisher", "expEnemy.obj", {0.20f, 1.45f, 1.75f, 1.0f}, 28, 30},
    {"Flanker", "expTriangle.obj", {1.75f, 0.25f, 0.80f, 1.0f}, 32, 35},
    {"Suppressor", "expPentagon.obj", {1.60f, 0.95f, 0.16f, 1.0f}, 42, 45},
    {"ShieldGuard", "expPentagon.obj", {0.18f, 1.20f, 1.60f, 1.0f}, 80, 45, {1.1f, 1.1f, 1.1f}},
    {"BladeGuard", "expEnemy.obj", {1.60f, 0.38f, 0.12f, 1.0f}, 65, 45},
    {"SummonerCommander", "expPentagon.obj", {0.85f, 0.45f, 1.7f, 1.0f}, 75, 60},
    {"EMPJammer", "expBlock.obj", {0.3f, 0.9f, 1.7f, 1.0f}, 60, 60},
    {"ReflectArmor", "expPentagon.obj", {1.5f, 0.25f, 0.9f, 1.0f}, 90, 70},
}};
} // namespace

const ExpEnemyTypeParams& GetExpEnemyTypeParams(ExpEnemyType type)
{
    return kParams[static_cast<size_t>(type)];
}

std::optional<ExpEnemyType> FindExpEnemyType(std::string_view name)
{
    // 古い配置データの名前。どちらも四角のこと。
    if (name == "Default" || name == "Basic") {
        return ExpEnemyType::Square;
    }
    for (size_t i = 0; i < kParams.size(); ++i) {
        if (name == kParams[i].name) {
            return static_cast<ExpEnemyType>(i);
        }
    }
    return std::nullopt;
}

const ExpEnemyGunRole& GetExpEnemyGunRole(ExpEnemyType type)
{
    // 敵の弾は弱めにする：耐久はふつうの弾の半分。狙撃の弾は、近接で切れない「装甲弾」のまま（ふつうの弾の上限を超える）。
    constexpr float kBulletHp = tankspecial::kOrdinaryEnemyBulletHp * 0.5f;
    constexpr float kArmoredBulletHp = 10.0f;
    // 弾倉 {発数, 狙う, 固定, 間隔, 再装填} | 距離, 速さ, 横の倍率, 狙い中の倍率, 射程, 予告線 | ダッシュ | 弾速, 弾数, 広がり(度), 弾の耐久
    static const ExpEnemyGunRole kStandard{{}, 12.5f, 6.8f, 0.85f, 0.45f, 24.0f, 24.0f, true, 0.95f, 1, 0.0f, kBulletHp};
    static const ExpEnemyGunRole kSniper{
        {2, 0.52f, 0.26f, 0.20f, 1.55f}, 23.0f, 5.5f, 0.6f, 0.0f, 64.0f, 64.0f, true, 1.30f, 1, 0.0f, kArmoredBulletHp};
    static const ExpEnemyGunRole kFlanker{
        {2, 0.24f, 0.17f, 0.22f, 1.55f}, 6.5f, 8.0f, 0.85f, 0.45f, 11.5f, 11.5f, true, 0.85f, 5, 50.0f, kBulletHp};
    static const ExpEnemyGunRole kSuppressor{
        {5, 0.18f, 0.14f, 0.16f, 2.00f}, 17.5f, 4.2f, 0.85f, 0.45f, 29.0f, 24.0f, false, 0.95f, 3, 32.0f, kBulletHp};
    static const ExpEnemyGunRole kShield{
        {2, 0.38f, 0.18f, 0.28f, 1.60f}, 8.5f, 3.6f, 0.3f, 0.45f, 24.0f, 24.0f, false, 0.95f, 1, 0.0f, kBulletHp};
    switch (type) {
    case ExpEnemyType::Sniper:
        return kSniper;
    case ExpEnemyType::Flanker:
        return kFlanker;
    case ExpEnemyType::Suppressor:
        return kSuppressor;
    case ExpEnemyType::ShieldGuard:
    case ExpEnemyType::ReflectArmor:
        return kShield;
    default:
        return kStandard;
    }
}
