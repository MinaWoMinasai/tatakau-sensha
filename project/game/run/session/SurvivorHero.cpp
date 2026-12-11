#include "game/run/session/SurvivorHero.h"
#include "game/player/TankRunModifiers.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

// 無限の場の自機の機体：選ぶ・主武器を構える・組み立てを値に効かせる・体力の決まり。

namespace gameplay {

bool SurvivorHero::Select(size_t index)
{
    index_ = -1;
    const survivor::HeroDefinition& hero = config_.heroes.heroes[index];
    const int weapon = survivor::FindWeapon(config_.weapons, hero.primary);
    if (weapon < 0) {
        OutputDebugStringA(("[Survivor] hero primary weapon not found: " + hero.primary + "\n").c_str());
        return false;
    }
    index_ = static_cast<int>(index);
    weapon_ = weapon;
    SetHero(hero);
    build_.Reset();
    SetAllSubWeaponTiers(0);
    mainMaxedAt_ = -1.0f;
    return true;
}

void SurvivorHero::Deploy()
{
    SyncPrimaryWeapon();
    EquipPrimary(false);
    ResetHeroState();
    Rebuild(true);
    ApplyHealthRules();
}

void SurvivorHero::Take(const SurvivorOffer& offer)
{
    auto& player = *world_.resources.player_;
    if (offer.Is(SurvivorOffer::Filler::Heal)) {
        const int amount = static_cast<int>(std::round(static_cast<float>(player.GetMaxHp()) * config_.heroes.fillerHeal));
        player.GetVitality().ReduceWound(static_cast<float>(amount));
        player.GetVitality().Heal(amount);
    }
    if (!build_.Take(offer)) {
        return;
    }
    if (mainMaxedAt_ < 0.0f && offer.IsMainWeapon() && build_.UpgradeTier(0) >= survivor::MaxUpgradeTier(Hero(), 0)) {
        mainMaxedAt_ = state_.elapsed;
    }
    Rebuild(false);
}

void SurvivorHero::ReloadNumbers()
{
    ApplyWeaponEffects();
    if (weaponEquipped_) {
        SyncPrimaryWeapon();
        EquipPrimary(true);
    }
}

void SurvivorHero::Rebuild(bool heal)
{
    if (!IsReady()) {
        return;
    }
    survivor::HeroDefinition hero = config_.heroes.heroes[static_cast<size_t>(index_)];
    // 技の強化（SurvivorShop.h の ApplyUpgradeTiers）。3段目の挙動は使うところで見る。
    survivor::ApplyUpgradeTiers(hero, build_.GetUpgradeTiers());
    SetHero(hero);
    if (hero.maxHp > 0) {
        hero.maxHp += static_cast<int>(PerkSum(survivor::PerkStat::Armor)) + build_.GetFillerMaxHp();
        SetHero(hero);
    }
    auto& player = *world_.resources.player_;
    const int missing = player.GetMaxHp() - player.GetHp();
    player.GetVitality().SetMaxHpOverride(hero.maxHp, heal);
    // 最大HPが変わっても、減っていた分はそのまま（増えた分だけ HP も増える。傷があればそこまで）。
    if (!heal) {
        const int target = (std::max)(1, player.GetMaxHp() - (std::max)(0, missing));
        if (player.GetHp() < target) {
            player.GetVitality().Heal(target - player.GetHp());
        } else if (player.GetHp() > target) {
            player.GetVitality().Spend(player.GetHp() - target);
        }
    }
    // 主武器の値（熱・威力・爆発）を入れ直す。今の熱は控えて戻す。
    if (weaponEquipped_) {
        SyncPrimaryWeapon();
        EquipPrimary(true);
    }
}

void SurvivorHero::SyncPrimaryWeapon()
{
    if (weapon_ < 0 || static_cast<size_t>(weapon_) >= config_.weapons.size()) {
        weaponDef_ = {};
        return;
    }
    weaponDef_ = config_.weapons[static_cast<size_t>(weapon_)];
    // 機体の主武器は、機体の熱の倍率で上書きする（弾を数えないので、撃ち続けられる長さをここで決める）。
    if (Hero().primaryHeatScale > 0.0f) {
        weaponDef_.heatScale = Hero().primaryHeatScale;
    }
    // 主武器の強化：威力と、3段目の小さな爆発。
    weaponDef_.damageScale *= survivor::PrimaryWeaponDamageScale(build_.UpgradeTier(0));
    const float blast = survivor::PrimaryWeaponBlastRadius(build_.UpgradeTier(0));
    if (blast > 0.0f && weaponDef_.blastRadius <= 0.0f) {
        weaponDef_.blastRadius = blast;
        weaponDef_.blastCenter = 1.0f;
        weaponDef_.blastSplash = 0.5f;
    }
}

void SurvivorHero::EquipPrimary(bool keepHeat)
{
    const survivor::WeaponDefinition* weapon = ActiveWeapon();
    if (!weapon) {
        return;
    }
    auto& player = *world_.resources.player_;
    const PlayerHeat::Snapshot heat = keepHeat ? player.GetWeapons().GetHeat().Save() : PlayerHeat::Snapshot{};
    ApplyForm(survivor::WeaponForm(config_.forms, *weapon));
    // 固有の能力（機関砲の加速・狙撃の印など）は、ApplyWeaponEffects が form_ の形態から渡す。
    form_ = weapon->form;
    weaponKey_ = weapon->key;
    weaponEquipped_ = true;
    ApplyWeaponEffects();
    // 機体の主武器は弾を数えない（熱だけで撃つ）。
    player.GetWeapons().SetAmmo(-1, weapon->railAmmoCost);
    player.GetWeapons().RestoreHeat(heat);
}

void SurvivorHero::ApplyForm(const survivor::FormDefinition& form)
{
    PlayerWeapons::SurvivorFormTuning tuning{};
    tuning.heatScale = form.heatScale;
    tuning.railPower = form.railPower;
    tuning.railHeatBase = form.railHeatBase;
    tuning.railHeatPerCharge = form.railHeatPerCharge;
    tuning.railWidthScale = form.railWidth;
    tuning.railExtraPierce = form.railPierce;
    tuning.bulletColor = form.color;
    world_.resources.player_->EquipMainGun(survivor::BuildMainGun(form), tuning);
}

void SurvivorHero::ApplyWeaponEffects()
{
    auto& player = *world_.resources.player_;
    TankRunModifiers modifiers{};
    modifiers.enabled = true;
    // 形態の固有の能力：狙撃の印の爆破、反射砲の跳ね返り。
    if (form_ != survivor::FormId::Count) {
        const auto& form = config_.forms[static_cast<size_t>(form_)];
        modifiers.markDetonation = form.markDetonation;
        modifiers.survivorWallBounces = form.wallBounces;
        world_.resources.bulletManager_->SetMarkThreshold(form.markDetonation ? form.markHits : 4,
                                                          form.markDetonation ? form.markHits + 1 : 6, form.markDetonation);
    }
    // 武器の誘導：弾が近くの敵へ曲がる。
    if (const survivor::WeaponDefinition* weapon = ActiveWeapon(); weapon && weapon->homingPower > 0.0f) {
        modifiers.homing = true;
        modifiers.homingPower = weapon->homingPower;
    }
    player.SetRunModifiers(modifiers);
    world_.resources.bulletManager_->SetKillBurstRepeats(0);
    // 雷砲（形態）：放電の届く数と距離を伸ばす（届く数は SetChainBoost が5まで）。
    int chainExtra = 0;
    float chainRadius = 1.0f;
    if (form_ != survivor::FormId::Count) {
        chainExtra += config_.forms[static_cast<size_t>(form_)].chainExtraTargets;
        chainRadius *= config_.forms[static_cast<size_t>(form_)].chainRadiusScale;
    }
    world_.resources.bulletManager_->SetChainBoost(chainExtra, chainRadius);
    // 榴弾砲や、ショップの強化の小さな爆発：当たった場所で爆発する。
    const survivor::WeaponDefinition* weapon = ActiveWeapon();
    if (weapon && weapon->blastRadius > 0.0f) {
        world_.resources.bulletManager_->SetImpactBlast(weapon->blastRadius, weapon->blastCenter, weapon->blastSplash,
                                                        weapon->color.w > 0.0f ? weapon->color : myEngine::Vector4{1.9f, 0.7f, 0.2f, 1.0f});
    } else {
        world_.resources.bulletManager_->SetImpactBlast(0.0f, 0.0f, 0.0f, {});
    }

    player.GetWeapons().SetHeatConfig(config_.heat);
    // 全周のシールドは使わない。
    PlayerVitality::ShieldConfig shield{};
    shield.enabled = false;
    player.GetVitality().SetShieldConfig(shield);

    // 機関砲の形態は、撃ち続けるほど連射が速くなる。
    PlayerWeapons::SurvivorPartEffects effects{};
    effects.loaderRamp = form_ != survivor::FormId::Count && config_.forms[static_cast<size_t>(form_)].fireRamp;
    player.GetWeapons().SetPartEffects(effects);
}

void SurvivorHero::ApplyHealthRules()
{
    PlayerVitality::DamageRules rules;
    rules.enabled = true;
    rules.maxHitRatio = config_.health.maxHitRatio;
    rules.maxPerSecondRatio = config_.health.maxPerSecondRatio;
    rules.sameSourceSeconds = config_.health.sameSourceSeconds;
    rules.woundRatio = config_.health.woundRatio;
    rules.contactKnockback = config_.health.contactKnockback;
    rules.hurtInvincible = config_.health.hurtInvincible;
    world_.resources.player_->GetVitality().ConfigureDamageRules(rules);
}

bool SurvivorHero::HeroBossTargetActive() const
{
    return rival_.IsActive();
}

float SurvivorHero::HeroClock() const
{
    return state_.elapsed;
}

float SurvivorHero::HeroBaseMoveScale() const
{
    // 歩きの最高速度（毎秒）が決まっていれば、自機の土台の速さで割って倍率にする。機体の歩きが 0 なら、全機体共通の値。
    const float base = world_.resources.player_->GetStats().moveSpeed * myEngine::kFixedStepsPerSecond;
    const float walk = Hero().walkSpeed > 0.0f ? Hero().walkSpeed : config_.heroes.walkSpeed;
    if (walk > 0.0f && base > 0.001f) {
        return walk / base;
    }
    return config_.heroes.moveScale;
}

void SurvivorHero::ShowHeroRevived()
{
    if (!revivedNotice_ || !revivedNotice_()) {
        HeroAbilityCore::ShowHeroRevived();
    }
}

std::string SurvivorHero::ControlsText() const
{
    std::string text = "WASD 移動 ／ 左クリック " +
                       (Hero().primaryAbility.kind != survivor::AbilityKind::None ? Hero().primaryAbility.name : std::string("撃つ"));
    if (Ultimate().kind != survivor::AbilityKind::None) {
        text += " ／ Q " + Ultimate().name + "（コントローラーは B）";
    }
    return text + " ／ Tab 組み立て";
}

} // namespace gameplay
