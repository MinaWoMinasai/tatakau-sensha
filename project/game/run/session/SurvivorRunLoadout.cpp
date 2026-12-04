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
    if (amount <= 0 || world_.demo.titleDemo_) {
        return;
    }
    expCollected_ += amount;
    // 機体の遊び方では、欠片はそのままレベルポイントになる（倒した敵の種類で量が決まる。H2）。
    bag_.money += amount;
    wavePoints_ += amount;
    pointsEarned_ += amount;
    // 戦闘中のレベルアップ（計画書 p7 の E3）：同じ量でレベルも上がり、止めて技の強化とパークの3択を選ぶ。
    if (config_.heroes.levelUps && level_ < config_.maxLevel) {
        // 学習装置（計画書 p8 の F4）：レベルの経験値だけ増える（ポイントは増えない）。端数は次へ持ち越す。
        const float gain = static_cast<float>(amount) *
                               (HasPerk(survivor::PerkId::ExpGain) ? 1.0f + PerkValue(survivor::PerkId::ExpGain) : 1.0f) +
                           expRemainder_;
        const int whole = static_cast<int>(gain);
        expRemainder_ = gain - static_cast<float>(whole);
        expBonus_ += whole - amount;
        exp_ += whole;
        int gained = 0;
        while (level_ < config_.maxLevel && exp_ >= config_.ExpToNextLevel(level_)) {
            exp_ -= config_.ExpToNextLevel(level_);
            ++level_;
            ++gained;
            levelTimes_.push_back(elapsed_);
        }
        if (gained > 0) {
            heroPendingLevelUps_ += gained;
            if (!LevelUpEffectOn()) {
                world_.combatFlow->SetEventCallout("レベル " + std::to_string(level_), 0.8f);
            }
            if (!heroLevelUpOpen_) {
                RequestHeroLevelUp();
            }
        }
    }
}

int SurvivorRunController::Capacity() const
{
    return config_.CapacityAt(level_);
}

void SurvivorRunController::ApplyFormToPlayer(const survivor::FormDefinition& form, survivor::FormId id)
{
    auto& player = *world_.resources.player_;
    const PlayerClassConfig* source = player.FindCatalogClassConfig(form.sourceClass);
    if (!source) {
        source = player.GetActiveClassConfig();
    }
    if (!source) {
        return;
    }
    Player::SurvivorFormTuning tuning{};
    tuning.heatScale = form.heatScale;
    tuning.railPower = form.railPower;
    tuning.railHeatBase = form.railHeatBase;
    tuning.railHeatPerCharge = form.railHeatPerCharge;
    tuning.railWidthScale = form.railWidth;
    tuning.railExtraPierce = form.railPierce;
    tuning.bulletColor = form.color;
    player.ApplySurvivorForm(survivor::BuildFormConfig(*source, form, id), tuning);
}

void SurvivorRunController::EquipWeapon(size_t slot)
{
    if (slot >= weaponSlots_.size() || weaponSlots_[slot] < 0) {
        return;
    }
    // 今の武器で撃って減った弾と、今の熱を控えてから替える。
    auto& player = *world_.resources.player_;
    if (weaponEquipped_) {
        SyncAmmoFromPlayer();
        weaponHeat_[activeSlot_] = player.GetHeat().Save();
    }
    const auto& weapon = SlotWeapon(slot);
    ApplyFormToPlayer(survivor::WeaponForm(config_.forms, weapon), weapon.form);
    // 固有の能力（機関砲の加速・狙撃の印など）は、ApplyParts が formId_ の形態から渡す。
    formId_ = weapon.form;
    formKey_ = weapon.key;
    if (weaponEquipped_ && slot != activeSlot_) {
        ++weaponSwaps_;
    }
    activeSlot_ = slot;
    weaponEquipped_ = true;
    // チップは付けている武器を構えている間だけ効く（G7）。チップ1つが部品の段（コモン 1 〜 レジェンド 5）になり、同じ部品は足す。
    partLevels_.fill(0);
    for (const survivor::LootBag::Chip& chip : runSlots_[slot].weapon.chips) {
        const size_t part = static_cast<size_t>(chip.part);
        partLevels_[part] = (std::min)(config_.parts[part].maxLevel, partLevels_[part] + survivor::ChipLevel(chip.rarity));
    }
    ApplyParts();
    LoadAmmoToPlayer();
    player.RestoreHeat(weaponHeat_[slot]);
}

void SurvivorRunController::HandleWeaponWheel(int notches)
{
    if (notches == 0) {
        return;
    }
    const int count = static_cast<int>(weaponSlots_.size());
    const int step = notches > 0 ? 1 : -1;
    int slot = static_cast<int>(activeSlot_);
    for (int i = 0; i < count; ++i) {
        slot = (slot + step + count) % count;
        if (weaponSlots_[static_cast<size_t>(slot)] >= 0) {
            break;
        }
    }
    StartSwap(static_cast<size_t>(slot));
}

void SurvivorRunController::StartSwap(size_t slot)
{
    if (swapTarget_ >= 0 || slot == activeSlot_ || slot >= weaponSlots_.size() || weaponSlots_[slot] < 0) {
        return;
    }
    reloadTimer_ = -1.0f;
    swapTarget_ = static_cast<int>(slot);
    swapTimer_ = 0.0f;
    swapDuration_ = (std::max)(0.05f, SlotWeapon(slot).swapSeconds);
    swapEquipped_ = false;
    // ディゾルブの境目の光：コモンは紫がかった桃色（ネオンボスと同じ）、それより上はレア度の色。
    const survivor::Rarity rarity = runSlots_[slot].weapon.rarity;
    if (rarity == survivor::Rarity::Common) {
        world_.presentation.playerSwapDissolveColor_ = {1.9f, 0.35f, 1.3f, 1.0f};
    } else {
        const myEngine::Vector4 color = survivor::RarityColor(rarity);
        world_.presentation.playerSwapDissolveColor_ = {color.x * 1.9f, color.y * 1.9f, color.z * 1.9f, 1.0f};
    }
    world_.resources.player_->SetSurvivorFireLocked(true);
}

bool SurvivorRunController::StartReload()
{
    const survivor::WeaponDefinition* weapon = ActiveWeapon();
    if (!weapon || swapTarget_ >= 0 || reloadTimer_ >= 0.0f || weapon->magazine <= 0) {
        return false;
    }
    SyncAmmoFromPlayer();
    if (magazines_[activeSlot_] >= weapon->magazine) {
        return false;
    }
    if (reserves_[static_cast<size_t>(weapon->ammo)] <= 0) {
        world_.combatFlow->SetEventCallout("予備の弾がない", 0.6f);
        return false;
    }
    reloadDuration_ = (std::max)(0.05f, weapon->reloadSeconds);
    reloadTimer_ = reloadDuration_;
    world_.resources.player_->SetSurvivorFireLocked(true);
    return true;
}

void SurvivorRunController::UpdateWeaponTimers(float dt)
{
    auto& player = *world_.resources.player_;
    // しまってある武器の熱は、撃っていないときの速さで冷える。
    for (size_t i = 0; i < weaponHeat_.size(); ++i) {
        if (i != activeSlot_) {
            weaponHeat_[i] = PlayerHeat::Cool(weaponHeat_[i], player.GetHeat().GetConfig(), dt);
        }
    }
    if (swapTarget_ >= 0) {
        swapTimer_ += dt;
        const float ratio = swapTimer_ / swapDuration_;
        // 半分で武器を入れ替える。前半は今の武器が消えていき、後半は新しい武器が現れる。
        if (ratio >= 0.5f && !swapEquipped_) {
            EquipWeapon(static_cast<size_t>(swapTarget_));
            swapEquipped_ = true;
        }
        if (ratio >= 1.0f) {
            swapTarget_ = -1;
            world_.presentation.playerSwapDissolve_ = 0.0f;
        } else {
            const float fade = ratio < 0.5f ? ratio * 2.0f : (1.0f - ratio) * 2.0f;
            world_.presentation.playerSwapDissolve_ = fade * 1.12f;
        }
    }
    if (reloadTimer_ >= 0.0f) {
        reloadTimer_ -= dt;
        if (reloadTimer_ < 0.0f) {
            // 弾倉の足りない分を、予備から込める。
            SyncAmmoFromPlayer();
            if (const survivor::WeaponDefinition* weapon = ActiveWeapon()) {
                int& reserve = reserves_[static_cast<size_t>(weapon->ammo)];
                const int take = (std::min)(weapon->magazine - magazines_[activeSlot_], reserve);
                magazines_[activeSlot_] += (std::max)(0, take);
                reserve -= (std::max)(0, take);
                ++reloads_;
            }
            LoadAmmoToPlayer();
        }
    }
    // 弾倉が空になったら、予備がある限り自動でリロードする（初めてのときは案内も出す）。
    const survivor::WeaponDefinition* weapon = ActiveWeapon();
    if (weapon && weapon->magazine > 0 && player.GetSurvivorRounds() == 0) {
        QueueHint(Hint::Reload);
        if (swapTarget_ < 0 && reloadTimer_ < 0.0f && reserves_[static_cast<size_t>(weapon->ammo)] > 0) {
            StartReload();
        }
    }
    // 主武器が技の部品（拡散連射）の機体は、主武器の武器の弾を撃たない（UpdateBurstGun が出す）。
    player.SetSurvivorFireLocked(swapTarget_ >= 0 || reloadTimer_ >= 0.0f || HeroPrimaryLocked());
}

void SurvivorRunController::SyncAmmoFromPlayer()
{
    const survivor::WeaponDefinition* weapon = ActiveWeapon();
    const int rounds = world_.resources.player_->GetSurvivorRounds();
    if (!weapon || rounds < 0) {
        return;
    }
    if (weapon->magazine > 0) {
        magazines_[activeSlot_] = rounds;
    } else {
        reserves_[static_cast<size_t>(weapon->ammo)] = rounds;
    }
}

void SurvivorRunController::LoadAmmoToPlayer()
{
    const survivor::WeaponDefinition* weapon = ActiveWeapon();
    if (!weapon) {
        return;
    }
    // 機体の主武器は弾を数えない（熱だけで撃つ、計画書 p4 の H4）。
    const int rounds = -1;
    world_.resources.player_->SetSurvivorAmmo(rounds, weapon->railAmmoCost);
}

void SurvivorRunController::RefreshWeaponSlots()
{
    std::array<SurvivorWeaponHud::Slot, SurvivorWeaponHud::kSlots> slots{};
    for (size_t i = 0; i < slots.size() && i < weaponSlots_.size(); ++i) {
        if (weaponSlots_[i] < 0) {
            continue;
        }
        const auto& weapon = SlotWeapon(i);
        slots[i].empty = false;
        slots[i].name = weapon.name;
        slots[i].ammo = survivor::AmmoName(weapon.ammo);
        slots[i].color = survivor::RarityColor(runSlots_[i].weapon.rarity);
    }
    weaponHud_.SetSlots(slots);
}

void SurvivorRunController::ApplyParts()
{
    using survivor::PartId;
    auto& player = *world_.resources.player_;
    TankRunModifiers modifiers{};
    modifiers.enabled = true;
    modifiers.survivor = true;
    // 効果は、合体の部品の元の2つを最大 Lv として作る（積載と表示は partLevels_ のまま）。
    const survivor::PartLevels effective = survivor::EffectiveLevels(config_.parts, partLevels_);
    modifiers.partScales = survivor::MakePartScales(config_.parts, effective);
    survivor::ApplyPartCards(config_.parts, effective, modifiers);
    // 形態の固有の能力：狙撃の印の爆破、反射砲の跳ね返り。
    if (formId_ != survivor::FormId::Count) {
        const auto& form = config_.forms[static_cast<size_t>(formId_)];
        modifiers.markDetonation = form.markDetonation;
        modifiers.survivorWallBounces = form.wallBounces;
        world_.resources.bulletManager_->SetMarkThreshold(form.markDetonation ? form.markHits : 4, form.markDetonation ? form.markHits + 1 : 6,
                                                          form.markDetonation);
    }
    // 武器の誘導：弾が近くの敵へ曲がる（誘導のカードの効果を使う）。
    if (const survivor::WeaponDefinition* weapon = ActiveWeapon(); weapon && weapon->homingPower > 0.0f) {
        modifiers.homing = true;
        modifiers.effectPower[tankrun::CardIndex(tankrun::CardId::Homing)] = weapon->homingPower;
    }
    player.SetRunModifiers(modifiers);
    // 連鎖崩壊：撃破バーストの小さな弾が敵を倒すと、1回だけもう一度破裂する。
    world_.resources.bulletManager_->SetKillBurstRepeats(survivor::LevelOf(partLevels_, PartId::ChainCollapse) > 0 ? 1 : 0);
    // 雷鳴（合体）と雷砲（形態）：放電の届く数と距離を伸ばす。両方あれば足し合わせる（届く数は SetChainBoost が5まで）。
    const bool thunder = survivor::LevelOf(partLevels_, PartId::Thunderclap) > 0;
    int chainExtra = thunder ? config_.fusions.thunderExtraTargets : 0;
    float chainRadius = thunder ? config_.fusions.thunderRadiusScale : 1.0f;
    if (formId_ != survivor::FormId::Count) {
        chainExtra += config_.forms[static_cast<size_t>(formId_)].chainExtraTargets;
        chainRadius *= config_.forms[static_cast<size_t>(formId_)].chainRadiusScale;
    }
    world_.resources.bulletManager_->SetChainBoost(chainExtra, chainRadius);
    // 武器の枠を使う遊び方：榴弾砲は、当たった場所で爆発する。
    const survivor::WeaponDefinition* weapon = ActiveWeapon();
    if (weapon && weapon->blastRadius > 0.0f) {
        world_.resources.bulletManager_->SetImpactBlast(weapon->blastRadius, weapon->blastCenter, weapon->blastSplash,
                                                        weapon->color.w > 0.0f ? weapon->color : myEngine::Vector4{1.9f, 0.7f, 0.2f, 1.0f});
    } else {
        world_.resources.bulletManager_->SetImpactBlast(0.0f, 0.0f, 0.0f, {});
    }

    // 熱とシールドの部品。冷却器は冷える速さ（撃っている間も）、3段で上限+30。シールド容量は上限、3段で回復までの時間が半分。
    PlayerHeat::Config heat = config_.heat;
    const float cool = survivor::LightBonus(config_.parts, partLevels_, PartId::Cooler);
    heat.coolPerSecond *= cool;
    heat.coolPerSecondWhileFiring *= cool;
    if (survivor::HasChange(partLevels_, PartId::Cooler)) {
        heat.maxHeat += 30.0f;
    }
    player.SetHeatConfig(heat);
    Player::ShieldConfig shield{};
    // 全周のシールドは使わない。
    shield.enabled = false;
    shield.maxHpRatio = config_.shieldMaxHpRatio * survivor::LightBonus(config_.parts, partLevels_, PartId::ShieldCapacity);
    shield.regenDelay = config_.shieldRegenDelay * (survivor::HasChange(partLevels_, PartId::ShieldCapacity) ? 0.5f : 1.0f);
    shield.regenPerSecond = config_.shieldRegenPerSecond;
    player.SetShieldConfig(shield);

    player.SetSurvivorPartEffects(MakePartEffects());
    moraleApplied_ = moraleKills_;
    if (survivor::OwnedQSkill(config_.parts, partLevels_) != survivor::PartId::Count) {
        QueueHint(Hint::QSkill);
    }
    loadoutHud_.SetLoadout(config_.parts, partLevels_, Capacity());
    maxLoad_ = (std::max)(maxLoad_, survivor::LoadOf(config_.parts, partLevels_));
}

Player::SurvivorPartEffects SurvivorRunController::MakePartEffects() const
{
    using survivor::PartId;
    // 軽い部品の3段の変化・重弾頭の熱・余熱・戦意・衝角シールド。
    const survivor::PartLevels levels = survivor::EffectiveLevels(config_.parts, partLevels_);
    const auto power = [&](PartId id) {
        return survivor::EffectPower(config_.parts, levels, id);
    };
    Player::SurvivorPartEffects effects{};
    effects.extraHeatPerShot = 2.0f * power(PartId::HeavyWarhead);
    effects.critChance = survivor::HasChange(partLevels_, PartId::Warhead) ? 0.15f : 0.0f;
    // 機関砲は、装填機の3段と同じ加速を最初から持つ。
    effects.loaderRamp = survivor::HasChange(partLevels_, PartId::Loader) ||
                         (formId_ != survivor::FormId::Count && config_.forms[static_cast<size_t>(formId_)].fireRamp);
    effects.spikes = survivor::HasChange(partLevels_, PartId::Ram);
    effects.invincibleScale = survivor::HasChange(partLevels_, PartId::Armor) ? 1.8f : 1.0f;
    effects.residualHeat = config_.partTuning.residualHeatBonus * power(PartId::ResidualHeat);
    effects.ramShield = config_.partTuning.ramShieldBonus * power(PartId::RamShield);
    effects.shotDamageScale = 1.0f + config_.partTuning.moralePerKill * power(PartId::Morale) * static_cast<float>(moraleKills_);
    // 合体の爆走：ダッシュの衝撃波を大きく強くし、シールドを回復する。
    if (survivor::LevelOf(partLevels_, PartId::Rampage) > 0) {
        effects.dashBlastRadiusScale = config_.fusions.rampageRadiusScale;
        effects.dashBlastDamageScale = config_.fusions.rampageDamageScale;
        effects.dashShieldRefill = config_.fusions.rampageShieldRefill;
    }
    return effects;
}

void SurvivorRunController::RefreshMorale(float dt)
{
    // 戦意の倍率は、倒すたびではなく0.5秒ごとにまとめて渡す（部品の倍率を作り直さず、効果だけを差し替える）。
    moraleRefresh_ -= dt;
    if (moraleRefresh_ > 0.0f || moraleKills_ == moraleApplied_) {
        return;
    }
    moraleRefresh_ = 0.5f;
    moraleApplied_ = moraleKills_;
    world_.resources.player_->SetSurvivorPartEffects(MakePartEffects());
}

void SurvivorRunController::UpdateSpikes()
{
    // 衝角の3段：トゲの生えた車体に触れた小さなシェイプ（四角・三角・ふつうの五角）は、その場で壊れる。
    auto& player = *world_.resources.player_;
    const myEngine::Vector3 position = player.GetWorldPosition();
    const float reach = player.GetRadius() + 0.35f;
    for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (!enemy || enemy->IsDead() || enemy->IsRunResource() || enemy->GetSizeScale() > 1.01f) {
            continue;
        }
        const ExpEnemyType type = enemy->GetType();
        if (type != ExpEnemyType::Square && type != ExpEnemyType::Triangle && type != ExpEnemyType::Pentagon) {
            continue;
        }
        const myEngine::Vector3 offset = enemy->GetWorldPosition() - position;
        const float limit = reach + enemy->GetRadius();
        if (offset.x * offset.x + offset.y * offset.y <= limit * limit && enemy->TakeDamageFromPlayer(1000000u)) {
            ++spikeKills_;
        }
    }
}

} // namespace gameplay
