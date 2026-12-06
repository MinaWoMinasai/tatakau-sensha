#pragma once
#include "game/run/SurvivorForms.h"
#include <array>
#include <string>
#include <vector>

namespace survivor {
/// @brief 武器の数値。砲塔の並びと固有の能力（ばらつき・加速・ため撃ちなど）は form の形態から借り、威力・連射・弾速・熱はここの値で上書きする。
struct WeaponDefinition {
    std::string key;
    std::string name;
    /// @brief 砲塔と固有の能力を借りる形態。Count は基本砲（playerClasses.json の Basic）。
    FormId form = FormId::Count;
    /// @brief 右クリックのため撃ちを使う（形態が持っていても、false なら右クリックはダッシュ）。
    /// @note 区切りA の感想で、光線砲のため撃ち（範囲攻撃）が強すぎたので、既定では全部の武器で切ってある。右クリックは後でダッシュか盾に割り当てる。
    bool railCharge = false;
    /// @brief 右クリックのため撃ち1発で使う弾の数（railCharge のときだけ）。
    int railAmmoCost = 1;
    float damageScale = 1.0f;
    /// @brief 発射間隔の倍率（大きいほど遅い）。
    float reloadScale = 1.0f;
    float speedScale = 1.0f;
    /// @brief 主砲1発の熱の倍率（熱の上がり方）。
    float heatScale = 1.0f;
    /// @brief 撃つ向きのばらつき（度。0 ならまっすぐ、負なら形態のまま）。
    float spreadDeg = -1.0f;
    /// @brief 当たった場所で爆発する半径（0 なら爆発しない）と、当たった敵・まわりの敵への威力の倍率（弾の威力に対する）。
    float blastRadius = 0.0f;
    float blastCenter = 0.0f;
    float blastSplash = 0.0f;
    /// @brief 太い砲身にする。
    bool heavyBarrel = false;
    /// @brief 弾が近くの敵へ曲がる強さ（0 なら曲がらない。1 で毎秒1.6ラジアン）。
    float homingPower = 0.0f;
    /// @brief 弾と軌跡の色（A が0なら形態の色のまま）。
    myEngine::Vector4 color{0, 0, 0, 0};
};

/// @brief 武器の既定値。survivor_endless.json の weapons で上書き・追加する（計画書 p3 の2章の案。数値は仮）。
inline std::vector<WeaponDefinition> DefaultWeapons()
{
    std::vector<WeaponDefinition> weapons(8);
    auto& cannon = weapons[0];
    cannon.key = "cannon";
    cannon.name = "単発の砲";
    // 単発の軸：1発が重く、速く、よく撃てる（区切りA の感想で強くした）。
    cannon.damageScale = 1.4f;
    cannon.reloadScale = 0.5f;
    cannon.speedScale = 2.0f;
    cannon.heatScale = 0.6f;
    cannon.spreadDeg = 3.0f;
    auto& machineGun = weapons[1];
    machineGun.key = "machineGun";
    machineGun.name = "機関砲";
    machineGun.form = FormId::MachineGun;
    machineGun.damageScale = 0.45f;
    machineGun.reloadScale = 0.55f;
    machineGun.heatScale = 0.35f;
    auto& beam = weapons[2];
    beam.key = "beam";
    beam.name = "光線砲";
    beam.form = FormId::Beam;
    beam.railAmmoCost = 8;
    beam.damageScale = 1.9f;
    beam.reloadScale = 1.35f;
    beam.speedScale = 1.8f;
    beam.heatScale = 2.2f;
    // 範囲の軸：当たると爆発する。範囲が強い分、1発の威力と連射は控えめ。
    auto& grenade = weapons[3];
    grenade.key = "grenade";
    grenade.name = "榴弾砲";
    grenade.damageScale = 0.8f;
    grenade.reloadScale = 2.2f;
    grenade.speedScale = 0.7f;
    grenade.heatScale = 1.0f;
    grenade.blastRadius = 3.2f;
    grenade.blastCenter = 1.0f;
    grenade.blastSplash = 0.8f;
    grenade.heavyBarrel = true;
    grenade.color = {1.9f, 0.7f, 0.2f, 1.0f};
    auto& shotgun = weapons[4];
    shotgun.key = "shotgun";
    shotgun.name = "散弾砲";
    shotgun.form = FormId::Triple;
    shotgun.damageScale = 0.9f;
    shotgun.reloadScale = 1.6f;
    shotgun.speedScale = 1.2f;
    shotgun.heatScale = 0.8f;
    shotgun.spreadDeg = 4.0f;
    auto& sniper = weapons[5];
    sniper.key = "sniper";
    sniper.name = "狙撃砲";
    sniper.form = FormId::Sniper;
    sniper.damageScale = 5.0f;
    sniper.reloadScale = 2.6f;
    sniper.speedScale = 2.6f;
    sniper.heatScale = 1.0f;
    auto& homing = weapons[6];
    homing.key = "homing";
    homing.name = "誘導砲";
    homing.damageScale = 0.9f;
    homing.reloadScale = 0.8f;
    homing.speedScale = 0.9f;
    homing.heatScale = 0.7f;
    homing.homingPower = 2.5f;
    homing.color = {0.6f, 1.7f, 0.9f, 1.0f};
    auto& ricochet = weapons[7];
    ricochet.key = "ricochet";
    ricochet.name = "反射砲";
    ricochet.form = FormId::Ricochet;
    ricochet.damageScale = 1.2f;
    ricochet.reloadScale = 0.8f;
    ricochet.speedScale = 1.6f;
    ricochet.heatScale = 0.6f;
    return weapons;
}

/// @brief 武器を設定での名前から探す。無ければ -1。
inline int FindWeapon(const std::vector<WeaponDefinition>& weapons, const std::string& key)
{
    for (size_t i = 0; i < weapons.size(); ++i) {
        if (weapons[i].key == key) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

/// @brief 武器を、自機に入れる形態の数値にする。名前と key は武器のもの（weapon が生きている間だけ使える）。
inline FormDefinition WeaponForm(const std::array<FormDefinition, kFormCount>& forms, const WeaponDefinition& weapon)
{
    FormDefinition form{};
    if (weapon.form != FormId::Count) {
        form = forms[static_cast<size_t>(weapon.form)];
    } else {
        form.stage = 0;
    }
    form.key = weapon.key.c_str();
    form.name = weapon.name.c_str();
    form.damageScale = weapon.damageScale;
    form.reloadScale = weapon.reloadScale;
    form.speedScale = weapon.speedScale;
    form.heatScale = weapon.heatScale;
    if (weapon.spreadDeg >= 0.0f) {
        form.spreadDeg = weapon.spreadDeg;
    }
    form.heavyBarrel = form.heavyBarrel || weapon.heavyBarrel;
    form.railCharge = form.railCharge && weapon.railCharge;
    if (weapon.color.w > 0.0f) {
        form.color = weapon.color;
    }
    return form;
}
} // namespace survivor
