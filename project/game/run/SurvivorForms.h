#pragma once
#include "game/player/combat/MainGunConfig.h"
#include <array>
#include <cstdio>
#include <string>
#include <vector>

namespace survivor {
/// @brief 砲塔の形態。武器（SurvivorWeapons.h）が、砲塔と固有の能力をここから借りる。
/// @note 並びは保存や設定の名前（key）と結び付けないので、途中に足してよい。
enum class FormId {
    Twin,       // 連装
    LongBarrel, // 長砲身
    Triple,     // 三連
    MachineGun, // 機関砲
    Thunder,    // 雷砲（連鎖放電が伸びる）
    Sniper,     // 狙撃
    Ricochet,   // 反射砲
    Beam,       // 光線砲
    Count
};
inline constexpr size_t kFormCount = static_cast<size_t>(FormId::Count);

/// @brief 砲身の並び。
enum class BarrelLayout {
    Single, // 1本
    Twin,   // 横に2本。交互に撃つ
    Triple, // 3本。同時に撃つ
};

/// @brief 形態の数値。倍率は基本砲に対する値。
struct FormDefinition {
    const char* key = "";
    const char* name = "";
    BarrelLayout layout = BarrelLayout::Single;
    /// @brief 長砲身の系統（1本の長い砲身・五角の車体・右クリックのため撃ち）か。
    bool longLine = false;
    /// @brief 砲門を扇形に開く角度（度）。0 ならまっすぐ。3門なら -角度・0・+角度。
    float fanAngle = 0.0f;
    /// @brief 弾のばらつき（度）。負なら砲身の並びごとの既定。
    float spreadDeg = -1.0f;
    /// @brief 撃ち続けるほど連射が速くなる。
    bool fireRamp = false;
    /// @brief 主砲で倒した敵と、markHits 回（宿敵は markHits+1 回）当てた敵を、周りごと爆破する（BulletManager の印）。
    bool markDetonation = false;
    int markHits = 2;
    /// @brief 主砲の弾が壁で跳ね返る回数。
    int wallBounces = 0;
    /// @brief 連鎖放電の届く数に足す数と、届く距離の倍率（雷砲）。
    int chainExtraTargets = 0;
    float chainRadiusScale = 1.0f;
    /// @brief ため撃ちの弾の太さの倍率と、貫く数に足す数（光線砲）。
    float railWidth = 1.0f;
    int railPierce = 0;
    /// @brief 弾と軌跡の色（A が0なら変えない）。
    myEngine::Vector4 color{0, 0, 0, 0};
    float reloadScale = 1.0f;
    float damageScale = 1.0f;
    float speedScale = 1.0f;
    /// @brief 主砲1発の熱の倍率。
    float heatScale = 1.0f;
    /// @brief 砲身の長さの倍率。
    float barrelLength = 1.0f;
    /// @brief 太い砲身にする（榴弾砲）。
    bool heavyBarrel = false;
    /// @brief 右クリックのため撃ちを持つか。持つなら威力の強さと熱を使う。
    bool railCharge = false;
    float railPower = 1.0f;
    float railHeatBase = 10.0f;
    float railHeatPerCharge = 25.0f;
};

/// @brief 形態の既定値。survivor_endless.json の forms で上書きする。
inline std::array<FormDefinition, kFormCount> DefaultForms()
{
    std::array<FormDefinition, kFormCount> forms{};
    auto form = [&](FormId id) -> FormDefinition& {
        return forms[static_cast<size_t>(id)];
    };
    auto& twin = form(FormId::Twin);
    twin.key = "twin";
    twin.name = "連装";
    twin.layout = BarrelLayout::Twin;
    twin.reloadScale = 0.9f;
    twin.damageScale = 0.7f;
    twin.heatScale = 1.1f;
    auto& longBarrel = form(FormId::LongBarrel);
    longBarrel.key = "longBarrel";
    longBarrel.name = "長砲身";
    longBarrel.longLine = true;
    longBarrel.reloadScale = 1.35f;
    longBarrel.damageScale = 1.8f;
    longBarrel.speedScale = 1.6f;
    longBarrel.heatScale = 1.2f;
    longBarrel.barrelLength = 1.7f;
    longBarrel.railCharge = true;

    // 連装の系統。
    auto& triple = form(FormId::Triple);
    triple = twin;
    triple.key = "triple";
    triple.name = "三連";
    triple.layout = BarrelLayout::Triple;
    triple.reloadScale = 1.0f;
    triple.damageScale = 0.62f;
    triple.heatScale = 1.15f;
    triple.fanAngle = 16.0f;
    triple.color = {0.35f, 1.35f, 1.7f, 1.0f};
    auto& machineGun = form(FormId::MachineGun);
    machineGun = twin;
    machineGun.key = "machineGun";
    machineGun.name = "機関砲";
    machineGun.layout = BarrelLayout::Single;
    machineGun.reloadScale = 0.55f;
    machineGun.damageScale = 0.45f;
    machineGun.heatScale = 0.7f;
    machineGun.spreadDeg = 12.0f;
    machineGun.fireRamp = true;
    machineGun.color = {1.6f, 1.3f, 0.25f, 1.0f};
    auto& thunder = form(FormId::Thunder);
    thunder = twin;
    thunder.key = "thunder";
    thunder.name = "雷砲";
    thunder.damageScale = 0.75f;
    thunder.chainExtraTargets = 4;
    thunder.chainRadiusScale = 1.5f;
    thunder.color = {0.75f, 0.95f, 1.9f, 1.0f};

    // 長砲身の系統。
    auto& sniper = form(FormId::Sniper);
    sniper = longBarrel;
    sniper.key = "sniper";
    sniper.name = "狙撃";
    sniper.reloadScale = 1.6f;
    sniper.damageScale = 2.6f;
    sniper.speedScale = 2.0f;
    sniper.heatScale = 1.3f;
    sniper.barrelLength = 2.0f;
    sniper.markDetonation = true;
    sniper.color = {1.8f, 0.30f, 0.35f, 1.0f};
    auto& ricochet = form(FormId::Ricochet);
    ricochet = longBarrel;
    ricochet.key = "ricochet";
    ricochet.name = "反射砲";
    ricochet.reloadScale = 1.2f;
    ricochet.damageScale = 1.6f;
    ricochet.speedScale = 1.4f;
    ricochet.barrelLength = 1.6f;
    ricochet.wallBounces = 2;
    ricochet.color = {0.40f, 1.65f, 0.60f, 1.0f};
    auto& beam = form(FormId::Beam);
    beam = longBarrel;
    beam.key = "beam";
    beam.name = "光線砲";
    beam.damageScale = 1.9f;
    beam.speedScale = 1.8f;
    beam.barrelLength = 1.9f;
    beam.railPower = 1.6f;
    beam.railWidth = 2.2f;
    beam.railPierce = 5;
    beam.color = {1.6f, 1.6f, 1.8f, 1.0f};
    return forms;
}

/// @brief 砲身の並びごとの、砲身の置き方と撃ち方の既定。
inline MainGunConfig BaseMainGun(BarrelLayout layout)
{
    const auto barrelAt = [](float x, float y) {
        GunBarrelConfig barrel{};
        barrel.offset = {x, y, 0.0f};
        return barrel;
    };
    MainGunConfig gun{};
    switch (layout) {
    case BarrelLayout::Single:
        break;
    case BarrelLayout::Twin:
        gun.barrels = {barrelAt(0.72f, -0.34f), barrelAt(0.72f, 0.34f)};
        gun.alternateBarrels = true;
        gun.spreadAngleDeg = 2.0f;
        break;
    case BarrelLayout::Triple:
        gun.barrels = {barrelAt(0.50787425f, -0.3556174f), barrelAt(0.62f, 0.0f), barrelAt(0.50787425f, 0.3556174f)};
        gun.randomSpread = false;
        gun.spreadAngleDeg = 0.0f;
        break;
    }
    return gun;
}

/// @brief 形態の数値から、主砲の砲塔と撃ち方を作る。
inline MainGunConfig BuildMainGun(const FormDefinition& form)
{
    MainGunConfig gun = BaseMainGun(form.layout);
    gun.name = form.name;
    gun.reloadScale = form.reloadScale;
    gun.bulletDamageScale = form.damageScale;
    gun.bulletSpeedScale = form.speedScale;
    gun.railCharge = form.railCharge;
    gun.bodyShape = form.longLine ? TankBodyShape::Pentagon : TankBodyShape::Box;
    if (form.longLine) {
        // 1本の長い砲身から、まっすぐ飛ばす。
        gun.randomSpread = false;
        gun.spreadAngleDeg = 0.0f;
    }
    if (form.spreadDeg >= 0.0f) {
        gun.randomSpread = form.spreadDeg > 0.0f;
        gun.spreadAngleDeg = form.spreadDeg;
    }
    // 扇形：砲門を中央からの順で -角度・0・+角度 に向ける（横に並んだ砲門の位置はそのまま）。
    if (form.fanAngle > 0.0f && gun.barrels.size() >= 2) {
        const float step = 2.0f * form.fanAngle / static_cast<float>(gun.barrels.size() - 1);
        for (size_t i = 0; i < gun.barrels.size(); ++i) {
            gun.barrels[i].angleDeg = -form.fanAngle + step * static_cast<float>(i);
        }
    }
    for (auto& barrel : gun.barrels) {
        if (form.heavyBarrel) {
            barrel.shape = BarrelShape::Heavy;
            barrel.scale.y *= 1.35f;
        }
        barrel.scale.x *= form.barrelLength;
        barrel.muzzleForward *= form.barrelLength;
    }
    return gun;
}

/// @brief 形態を、設定での名前から探す。無ければ Count。
inline FormId FindForm(const std::array<FormDefinition, kFormCount>& forms, const std::string& key)
{
    for (size_t i = 0; i < kFormCount; ++i) {
        if (key == forms[i].key) {
            return static_cast<FormId>(i);
        }
    }
    return FormId::Count;
}

} // namespace survivor
