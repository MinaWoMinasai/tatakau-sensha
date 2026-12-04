#include "game/run/session/SurvivorRunController.h"
#include "game/settings/UserSettings.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/session/GameplaySystems.h"
#include "game/enemy/actor/Enemy.h"
#include <algorithm>
#include <cmath>

// 育つ戦車の試作の機体（計画書 p4 の K0）：機体を選んで構える・入力（とボット）を読む・体力の決まり。
// 技を使う・進める・当てる・見た目は土台の HeroAbilityCore（game/run/hero/HeroAbilityCore.cpp）。

namespace gameplay {

using survivor::AbilityKind;

void SurvivorRunController::StartHero()
{
    hero_ = -1;
    if (!config_.weaponsEnabled || !config_.heroes.enabled || config_.heroes.heroes.empty()) {
        return;
    }
    int found = survivor::FindHero(config_.heroes.heroes, config_.heroes.start);
    // まだ解放していない機体は選べない（K6）。使える最初の機体にする。
    // 試す場（計画書 p13 の A3）では、まだ解放していない機体も選べる。
    if (found < 0 || (!practiceOn_ && !survivor::IsHeroUnlocked(heroSave_, config_.heroes.heroes[static_cast<size_t>(found)]))) {
        found = -1;
        for (size_t i = 0; i < config_.heroes.heroes.size() && found < 0; ++i) {
            if (survivor::IsHeroUnlocked(heroSave_, config_.heroes.heroes[i])) {
                found = static_cast<int>(i);
            }
        }
    }
    const size_t index = found >= 0 ? static_cast<size_t>(found) : 0;
    const int weapon = survivor::FindWeapon(config_.weapons, config_.heroes.heroes[index].primary);
    if (weapon < 0) {
        OutputDebugStringA(("[Survivor] hero primary weapon not found: " + config_.heroes.heroes[index].primary + "\n").c_str());
        return;
    }
    hero_ = static_cast<int>(index);
    heroDef_ = config_.heroes.heroes[index];
    heroAutoFire_ = config_.heroes.autoFire;
    upgradeTiers_.fill(0);
    perks_.fill(0);
    heroSkillTiers_.fill(0);
    fillerMaxHp_ = 0;
    fillerPower_ = 0.0f;
    fillersTaken_ = 0;
    expRemainder_ = 0.0f;
    expBonus_ = 0;
    healsDropped_ = 0;
    healsBigDropped_ = 0;
    healsCollected_ = 0;
    healedByPickups_ = 0;
    subWeaponTiers_.fill(0);
    mainOfferMissed_ = -1;
    mainMaxedAt_ = -1.0f;
    shakeCount_ = {};
    mainOffers_ = 0;
    levelUpsOpened_ = 0;
    // 自動確認：MYENGINE_SURVIVOR_PERKS=1,1,1,1,1 のように、F4 で足したパーク（会心・大きさ・経験値・反応装甲・予備の動力）の段を始めから決める。
    wchar_t newPerks[32]{};
    if (autoTest_ != AutoTest::None && GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_PERKS", newPerks, 32) > 0) {
        size_t index = static_cast<size_t>(survivor::PerkId::Crit);
        for (const wchar_t* c = newPerks; *c && index < perks_.size(); ++c) {
            if (*c >= L'0' && *c <= L'9') {
                perks_[index] = (std::min)(PerkMaxTierOf(index), static_cast<int>(*c - L'0'));
                ++index;
            }
        }
    }
    // 自動確認：MYENGINE_SURVIVOR_SUBS=0,0,0,1,1,5,5 のように、副武器の段を始めから決める（計画書 p8 の F3 の確認用）。
    wchar_t subs[64]{};
    if (autoTest_ != AutoTest::None && GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_SUBS", subs, 64) > 0) {
        size_t index = 0;
        for (const wchar_t* c = subs; *c && index < subWeaponTiers_.size(); ++c) {
            if (*c >= L'0' && *c <= L'9') {
                subWeaponTiers_[index++] = (std::min)(survivor::kMaxSubWeaponTier, static_cast<int>(*c - L'0'));
            }
        }
    }
    // 枠は1つ目だけを使う（コモン・チップなし）。弾は数えない（LoadAmmoToPlayer）。
    for (size_t i = 0; i < weaponSlots_.size(); ++i) {
        runSlots_[i] = {};
        magazines_[i] = 0;
        weaponHeat_[i] = {};
    }
    runSlots_[0].weapon.key = config_.weapons[static_cast<size_t>(weapon)].key;
    SyncSlotWeapons();
    reserves_ = config_.startReserve;
    weaponEquipped_ = false;
    activeSlot_ = 0;
    EquipWeapon(0);
    world_.resources.player_->RestoreHeat({});
    RefreshWeaponSlots();
    ResetHeroState();
    // 機体の最大HP（満タンにする）と、体力の決まり（H6・H7）。
    RebuildHero(true);
    ApplyHeroHealthRules();
}

void SurvivorRunController::ApplyHeroHealthRules()
{
    Player::SurvivorDamageRules rules;
    rules.enabled = HeroMode();
    rules.maxHitRatio = config_.health.maxHitRatio;
    rules.maxPerSecondRatio = config_.health.maxPerSecondRatio;
    rules.sameSourceSeconds = config_.health.sameSourceSeconds;
    rules.woundRatio = config_.health.woundRatio;
    rules.contactKnockback = config_.health.contactKnockback;
    rules.hurtInvincible = config_.health.hurtInvincible;
    world_.resources.player_->ConfigureSurvivorDamageRules(rules);
}

void SurvivorRunController::UpdateHeroInput()
{
    auto& input = *world_.resources.input_;
    const bool bot = autoTest_ != AutoTest::None;
    // 自動で撃つ（計画書 p7）：押さなくても向いている方へ撃ち続ける（向きはマウスか右スティック）。切り替えは設定の画面（計画書 p11 の R2）。
    if (!bot && !speedTest_) {
        heroAutoFire_ = config_.heroes.autoFire && usersettings::Get().autoFire;
    }
    // 説明の1段目（動く）では撃たない。
    const bool firing = heroAutoFire_ && tutorialStep_ != 0;
    world_.resources.player_->SetAutoFire(firing && !bot);
    // 左クリックを押しているか（押している間の技：拡散連射）。
    // 速さの確認（speedTest_）では、ボットは撃たない（走らせている図形を押さないように）。
    primaryHeld_ = bot ? !speedTest_ : firing || input.IsPress(input.GetMouseState().rgbButtons[0]);
    // Q（コントローラーは B）：必殺技。
    if (bot ? autoUltimatePress_ : input.IsKeyTriggered(DIK_Q) || input.IsGamepadButtonTrigger(XINPUT_GAMEPAD_B)) {
        UseUltimate();
    }
    autoUltimatePress_ = false;
}

std::string SurvivorRunController::HeroControlsText() const
{
    std::string text =
        "WASD 移動 ／ 左クリック " + (Hero().primaryAbility.kind != AbilityKind::None ? Hero().primaryAbility.name : std::string("撃つ"));
    if (Ultimate().kind != AbilityKind::None) {
        text += " ／ Q " + Ultimate().name + "（コントローラーは B）";
    }
    return text + " ／ Tab 組み立て";
}

} // namespace gameplay
