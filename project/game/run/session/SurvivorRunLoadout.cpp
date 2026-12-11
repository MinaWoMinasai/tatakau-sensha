#include "game/run/session/SurvivorRunController.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include "game/player/TankRunModifiers.h"
#include <cmath>
#include <iomanip>

// 育つ戦車の試作の経験値とレベル・部品の3択・形態の2択・部品の効果の反映。

namespace gameplay {

using namespace survivorrun;

void SurvivorRunController::AddExperience(int amount)
{
    // タイトルの後ろの見本では、レベルを上げない（選ぶ画面が開くため）。
    if (amount <= 0 || world_.titleDemoController->IsTitleDemo()) {
        return;
    }
    state_.expCollected += amount;
    // 機体の遊び方では、欠片はそのままレベルポイントになる（倒した敵の種類で量が決まる。H2）。
    state_.points += amount;
    state_.wavePoints += amount;
    state_.pointsEarned += amount;
    // 戦闘中のレベルアップ（計画書 p7 の E3）：同じ量でレベルも上がり、止めて技の強化とパークの3択を選ぶ。
    if (config_.heroes.levelUps && state_.level < config_.maxLevel) {
        // 学習装置（計画書 p8 の F4）：レベルの経験値だけ増える（ポイントは増えない）。端数は次へ持ち越す。
        const float gain = static_cast<float>(amount) * PerkScale(survivor::PerkStat::ExpGain) + state_.expRemainder;
        const int whole = static_cast<int>(gain);
        state_.expRemainder = gain - static_cast<float>(whole);
        state_.expBonus += whole - amount;
        state_.exp += whole;
        int gained = 0;
        while (state_.level < config_.maxLevel && state_.exp >= config_.ExpToNextLevel(state_.level)) {
            state_.exp -= config_.ExpToNextLevel(state_.level);
            ++state_.level;
            ++gained;
            state_.levelTimes.push_back(state_.elapsed);
        }
        if (gained > 0) {
            heroPendingLevelUps_ += gained;
            if (!LevelUpEffectOn()) {
                world_.gameplayHud->ShowCallout("レベル " + std::to_string(state_.level), 0.8f);
            }
            if (!heroLevelUpOpen_) {
                RequestHeroLevelUp();
            }
        }
    }
}

void SurvivorRunController::ApplyFormToPlayer(const survivor::FormDefinition& form)
{
    Player::SurvivorFormTuning tuning{};
    tuning.heatScale = form.heatScale;
    tuning.railPower = form.railPower;
    tuning.railHeatBase = form.railHeatBase;
    tuning.railHeatPerCharge = form.railHeatPerCharge;
    tuning.railWidthScale = form.railWidth;
    tuning.railExtraPierce = form.railPierce;
    tuning.bulletColor = form.color;
    world_.resources.player_->EquipMainGun(survivor::BuildMainGun(form), tuning);
}

void SurvivorRunController::EquipPrimary(bool keepHeat)
{
    const survivor::WeaponDefinition* weapon = ActiveWeapon();
    if (!weapon) {
        return;
    }
    auto& player = *world_.resources.player_;
    const PlayerHeat::Snapshot heat = keepHeat ? player.GetHeat().Save() : PlayerHeat::Snapshot{};
    ApplyFormToPlayer(survivor::WeaponForm(config_.forms, *weapon));
    // 固有の能力（機関砲の加速・狙撃の印など）は、ApplyParts が formId_ の形態から渡す。
    formId_ = weapon->form;
    formKey_ = weapon->key;
    weaponEquipped_ = true;
    ApplyParts();
    // 機体の主武器は弾を数えない（熱だけで撃つ、計画書 p4 の H4）。
    player.SetSurvivorAmmo(-1, weapon->railAmmoCost);
    player.RestoreHeat(heat);
}

void SurvivorRunController::ApplyParts()
{
    auto& player = *world_.resources.player_;
    TankRunModifiers modifiers{};
    modifiers.enabled = true;
    // 形態の固有の能力：狙撃の印の爆破、反射砲の跳ね返り。
    if (formId_ != survivor::FormId::Count) {
        const auto& form = config_.forms[static_cast<size_t>(formId_)];
        modifiers.markDetonation = form.markDetonation;
        modifiers.survivorWallBounces = form.wallBounces;
        world_.resources.bulletManager_->SetMarkThreshold(form.markDetonation ? form.markHits : 4, form.markDetonation ? form.markHits + 1 : 6,
                                                          form.markDetonation);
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
    if (formId_ != survivor::FormId::Count) {
        chainExtra += config_.forms[static_cast<size_t>(formId_)].chainExtraTargets;
        chainRadius *= config_.forms[static_cast<size_t>(formId_)].chainRadiusScale;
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

    player.SetHeatConfig(config_.heat);
    // 全周のシールドは使わない。
    Player::ShieldConfig shield{};
    shield.enabled = false;
    player.SetShieldConfig(shield);

    // 機関砲の形態は、撃ち続けるほど連射が速くなる。
    Player::SurvivorPartEffects effects{};
    effects.loaderRamp = formId_ != survivor::FormId::Count && config_.forms[static_cast<size_t>(formId_)].fireRamp;
    player.SetSurvivorPartEffects(effects);
}

} // namespace gameplay
