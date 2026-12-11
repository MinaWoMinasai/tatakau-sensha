#include "game/run/session/SurvivorRunController.h"
#include "game/run/SurvivorUpgradeEffects.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/run/session/SurvivorRunShared.h"
#include "Calculation.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

// 無限の場の強化の画面と Tab の持ち物の画面（計画書 p9 の L1、モックどおり）。中身を組み立て、入力を渡す。
// 画面そのものは SurvivorLevelUpScreen、左の動くプレビューは SurvivorUpgradePreview、1行の効果は SurvivorUpgradeEffects.h。

namespace gameplay {

using survivor::HeroSkill;
using survivor::SubWeapon;
using LevelUpCard = SurvivorLevelUpScreen::Card;

namespace {
// 種類ごとの色（モック）：副武器は緑、パークは水色、専用スキルは紫、主武器・技は橙、埋め草は白に近い色。
constexpr myEngine::Vector4 kSubColor{0.24f, 1.0f, 0.66f, 1.0f};
constexpr myEngine::Vector4 kPerkColor{0.37f, 0.78f, 1.0f, 1.0f};
constexpr myEngine::Vector4 kSkillColor{0.75f, 0.48f, 1.0f, 1.0f};
constexpr myEngine::Vector4 kMainColor{1.0f, 0.70f, 0.28f, 1.0f};
constexpr myEngine::Vector4 kFillerColor{0.82f, 0.80f, 0.92f, 1.0f};

std::string UpgradeIcon(const survivor::HeroDefinition& hero, int target)
{
    return survivor::GetAbilityInfo(survivor::UpgradeTargetAbility(hero, target).kind).icon;
}
std::string LevelChange(int before)
{
    return before <= 0 ? std::string("Lv 1") : "Lv " + std::to_string(before) + " → " + std::to_string(before + 1);
}
} // namespace

LevelUpCard SurvivorRunController::OfferCard(const ShopOffer& offer) const
{
    LevelUpCard card;
    card.awaken = OfferAwakens(offer);
    const size_t index = static_cast<size_t>((std::max)(0, offer.index));
    if (offer.filler != Filler::None) {
        card.icon = offer.filler == Filler::Heal ? "filler_heal" : offer.filler == Filler::MaxHp ? "filler_maxHp" : "filler_power";
        card.color = kFillerColor;
        card.name = FillerName(offer.filler);
        card.effect = offer.filler == Filler::Heal    ? "HP を " + std::to_string(static_cast<int>(std::round(config_.heroes.fillerHeal * 100.0f))) + "% 回復"
                      : offer.filler == Filler::MaxHp ? "最大HP +" + std::to_string(config_.heroes.fillerMaxHp)
                                                      : "すべての威力 +" + std::to_string(static_cast<int>(std::round(config_.heroes.fillerPower * 100.0f))) + "%";
        return card;
    }
    int before = 0;
    if (offer.skill) {
        const auto& info = survivor::GetHeroSkillInfo(static_cast<HeroSkill>(offer.index));
        before = heroSkillTiers_[index];
        card.icon = std::string("skill_") + info.key;
        card.color = kSkillColor;
        card.name = info.name;
        card.effect = survivor::HeroSkillEffect(static_cast<HeroSkill>(offer.index), before);
    } else if (offer.sub) {
        const auto& info = survivor::GetSubWeaponInfo(static_cast<SubWeapon>(offer.index));
        before = GetSubWeaponTiers()[index];
        card.icon = std::string("sub_") + info.key;
        card.color = kSubColor;
        card.name = info.name;
        card.effect = survivor::SubWeaponEffect(config_.subWeapons, static_cast<SubWeapon>(offer.index), before);
    } else if (offer.upgrade) {
        const auto& ability = survivor::UpgradeTargetAbility(Hero(), offer.index);
        before = UpgradeTier(offer.index) + 1; // 技は始めから持っているので、Lv1 が段0
        card.icon = UpgradeIcon(Hero(), offer.index);
        card.color = kMainColor;
        card.name = ability.kind != survivor::AbilityKind::None ? ability.name : std::string("主武器");
        card.effect = survivor::UpgradeEffect(Hero(), offer.index, UpgradeTier(offer.index));
    } else {
        const survivor::PerkDefinition& perk = PerkAt(index);
        before = PerkTier(index);
        card.icon = perk.Icon();
        card.color = kPerkColor;
        card.name = perk.name;
        card.effect = survivor::PerkChangeText(perk, before);
    }
    const bool single = !offer.upgrade && !offer.sub && !offer.skill && PerkMaxTierOf(index) <= 1;
    card.level = single ? std::string() : LevelChange(before);
    card.badge = card.awaken ? "覚醒" : before == 0 ? "NEW" : "";
    card.tier = before + 1;
    return card;
}

std::vector<SurvivorLevelUpScreen::Group> SurvivorRunController::OwnedGroups() const
{
    using Group = SurvivorLevelUpScreen::Group;
    using Slot = SurvivorLevelUpScreen::Slot;
    Group main{"主武器・Q", {}}, subs{"副武器", {}}, perks{"パーク", {}}, skills{"専用", {}};
    for (const int target : {0, survivor::kUltimateTarget}) {
        const bool has = target == 0 || survivor::UpgradeTargetAbility(Hero(), target).kind != survivor::AbilityKind::None;
        if (has) {
            main.slots.push_back({UpgradeIcon(Hero(), target), kMainColor, UpgradeTier(target) + 1, survivor::MaxUpgradeTier(Hero(), target) + 1});
        }
    }
    for (size_t i = 0; i < survivor::kSubWeaponCount; ++i) {
        if (GetSubWeaponTiers()[i] > 0) {
            subs.slots.push_back({std::string("sub_") + survivor::GetSubWeaponInfo(static_cast<SubWeapon>(i)).key, kSubColor, GetSubWeaponTiers()[i],
                                  survivor::kMaxSubWeaponTier});
        }
    }
    for (size_t i = 0; i < Perks().size(); ++i) {
        if (PerkTier(i) > 0) {
            perks.slots.push_back({Perks()[i].Icon(), kPerkColor, PerkTier(i), PerkMaxTierOf(i)});
        }
    }
    for (size_t i = 0; i < survivor::kHeroSkillCount; ++i) {
        if (heroSkillTiers_[i] > 0) {
            skills.slots.push_back({std::string("skill_") + survivor::GetHeroSkillInfo(static_cast<HeroSkill>(i)).key, kSkillColor, heroSkillTiers_[i],
                                    survivor::kHeroSkillMaxTier});
        }
    }
    // 空いている枠も出す（設定の枠の数まで）。
    auto fill = [](Group& group, int slots) {
        while (static_cast<int>(group.slots.size()) < slots) {
            group.slots.push_back(Slot{});
        }
    };
    if (config_.heroes.subWeapons) {
        fill(subs, config_.heroes.subWeaponSlots);
    }
    fill(perks, config_.heroes.perkSlots);
    return {main, subs, perks, skills};
}

void SurvivorRunController::OpenLevelUpView()
{
    SurvivorLevelUpScreen::View view;
    // 一度に2つ以上上がったときは、選んでいる方のレベルを出す。
    view.level = state_.level - (std::max)(0, heroPendingLevelUps_ - 1);
    view.pending = heroPendingLevelUps_;
    view.closeSeconds = LevelUpEffectOn() ? 0.24f : 0.0f;
    view.anchor = world_.gameplayHud->WorldToScreen(world_.resources.player_->GetWorldPosition());
    for (const ShopOffer& offer : heroLevelUpOffers_) {
        view.cards.push_back(OfferCard(offer));
    }
    view.groups = OwnedGroups();
    levelUpScreen_.SetHero(UpgradeIcon(Hero(), 0), Hero().look.shape, HeroColor());
    levelUpScreen_.Open(view);
    levelUpMouse_ = world_.resources.input_->GetMousePosition();
}

void SurvivorRunController::OpenInventoryView()
{
    SurvivorLevelUpScreen::View view;
    view.inventory = true;
    view.level = state_.level;
    // 今の効き目を出す：持っている段に上げたときの1行（始めからある主武器の Lv1 だけは名前のみ）。
    auto add = [&](const std::string& icon, const myEngine::Vector4& color, const std::string& name, int tier, int maxTier, const std::string& effect) {
        LevelUpCard card;
        card.icon = icon;
        card.color = color;
        card.name = name;
        card.level = maxTier > 1 ? "Lv " + std::to_string(tier) + (tier >= maxTier ? "　MAX" : "") : std::string();
        card.effect = effect;
        card.tier = tier;
        card.awaken = maxTier > 1 && tier >= maxTier;
        view.cards.push_back(card);
    };
    for (const int target : {0, survivor::kUltimateTarget}) {
        const auto& ability = survivor::UpgradeTargetAbility(Hero(), target);
        if (target != 0 && ability.kind == survivor::AbilityKind::None) {
            continue;
        }
        const int tier = UpgradeTier(target);
        add(UpgradeIcon(Hero(), target), kMainColor, ability.kind != survivor::AbilityKind::None ? ability.name : std::string("主武器"), tier + 1,
            survivor::MaxUpgradeTier(Hero(), target) + 1, tier > 0 ? survivor::UpgradeEffect(Hero(), target, tier - 1) : std::string(" "));
    }
    for (size_t i = 0; i < survivor::kSubWeaponCount; ++i) {
        if (GetSubWeaponTiers()[i] > 0) {
            const auto& info = survivor::GetSubWeaponInfo(static_cast<SubWeapon>(i));
            add(std::string("sub_") + info.key, kSubColor, info.name, GetSubWeaponTiers()[i], survivor::kMaxSubWeaponTier,
                survivor::SubWeaponEffect(config_.subWeapons, static_cast<SubWeapon>(i), GetSubWeaponTiers()[i] - 1));
        }
    }
    for (size_t i = 0; i < survivor::kHeroSkillCount; ++i) {
        if (heroSkillTiers_[i] > 0) {
            const auto& info = survivor::GetHeroSkillInfo(static_cast<HeroSkill>(i));
            add(std::string("skill_") + info.key, kSkillColor, info.name, heroSkillTiers_[i], survivor::kHeroSkillMaxTier,
                survivor::HeroSkillEffect(static_cast<HeroSkill>(i), heroSkillTiers_[i] - 1));
        }
    }
    for (size_t i = 0; i < Perks().size(); ++i) {
        if (PerkTier(i) > 0) {
            const survivor::PerkDefinition& perk = Perks()[i];
            // パークは合計の値（段の無い物は説明）。
            add(perk.Icon(), kPerkColor, perk.name, PerkTier(i), PerkMaxTierOf(i), PerkMaxTierOf(i) > 1 ? survivor::PerkTotalText(perk, PerkTier(i)) : perk.text);
        }
    }
    levelUpScreen_.SetHero(UpgradeIcon(Hero(), 0), Hero().look.shape, HeroColor());
    levelUpScreen_.Open(view);
    levelUpMouse_ = world_.resources.input_->GetMousePosition();
}

void SurvivorRunController::UpdateLevelUpScreen(float dt)
{
    SurvivorLevelUpScreen::Input in;
    // 自動確認は、決めるのを UpdateAutoTest が直接行う（本物の入力は読まない）。
    if (test_.mode == AutoTest::None) {
        auto& input = *world_.resources.input_;
        in.mouse = input.GetMousePosition();
        in.mouseMoved = std::abs(in.mouse.x - levelUpMouse_.x) + std::abs(in.mouse.y - levelUpMouse_.y) > 1.0f;
        levelUpMouse_ = in.mouse;
        in.click = input.IsTrigger(input.GetMouseState().rgbButtons[0], input.GetPreMouseState().rgbButtons[0]);
        const int columns = inventoryOpen_ && !heroLevelUpOpen_ ? 2 : 1;
        if (input.IsKeyTriggered(DIK_DOWN) || input.IsKeyTriggered(DIK_S) || input.IsGamepadButtonTrigger(XINPUT_GAMEPAD_DPAD_DOWN)) {
            in.move += columns;
        }
        if (input.IsKeyTriggered(DIK_UP) || input.IsKeyTriggered(DIK_W) || input.IsGamepadButtonTrigger(XINPUT_GAMEPAD_DPAD_UP)) {
            in.move -= columns;
        }
        if (columns > 1) {
            in.move += input.IsKeyTriggered(DIK_RIGHT) || input.IsKeyTriggered(DIK_D) || input.IsGamepadButtonTrigger(XINPUT_GAMEPAD_DPAD_RIGHT) ? 1 : 0;
            in.move -= input.IsKeyTriggered(DIK_LEFT) || input.IsKeyTriggered(DIK_A) || input.IsGamepadButtonTrigger(XINPUT_GAMEPAD_DPAD_LEFT) ? 1 : 0;
        }
        in.confirm = input.IsKeyTriggered(DIK_RETURN) || input.IsKeyTriggered(DIK_SPACE) || input.IsGamepadButtonTrigger(XINPUT_GAMEPAD_A);
        for (int i = 0; i < 3; ++i) {
            if (input.IsKeyTriggered(static_cast<uint8_t>(DIK_1 + i))) {
                in.number = i;
            }
        }
    }
    const size_t before = levelUpScreen_.GetSelected();
    const bool wasClosing = levelUpScreen_.IsClosing();
    const int picked = levelUpScreen_.Update(dt, in);
    if (!wasClosing && levelUpScreen_.IsClosing()) {
        audio_.Play("ui_drop");
    } else if (levelUpScreen_.GetSelected() != before) {
        audio_.Play("ui_click");
    }
    if (picked >= 0 && heroLevelUpOpen_) {
        ChooseHeroLevelUp(static_cast<size_t>(picked));
    }
}

void SurvivorRunController::GiveMidBossReward(int rewards)
{
    if (config_.heroes.levelUps && rewards > 0) {
        heroPendingLevelUps_ += rewards;
        if (!heroLevelUpOpen_) {
            RequestHeroLevelUp();
        }
    }
}

void SurvivorRunController::RequestHeroLevelUp()
{
    if (heroLevelUpOpen_ || levelUpDelay_ > 0.0f) {
        return;
    }
    if (!LevelUpEffectOn()) {
        OpenHeroLevelUp();
        return;
    }
    // 光の輪が広がり、まわりの敵を押し返す（傷は付けない）。少しゆっくりにしてから、画面を開く。
    levelUpDelay_ = (std::max)(0.01f, config_.hud.levelUpSlow);
    levelUpBurstAge_ = 0.0f;
    levelUpBurstAt_ = world_.resources.player_->GetWorldPosition();
    ++levelUpBursts_;
    audio_.Play("evolve");
    constexpr float kPushRadius = 5.5f;
    for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (!enemy || enemy->IsDead() || enemy->IsRunResource()) {
            continue;
        }
        const myEngine::Vector3 position = enemy->GetWorldPosition();
        const myEngine::Vector3 away{position.x - levelUpBurstAt_.x, position.y - levelUpBurstAt_.y, 0.0f};
        const float distance = myEngine::Length(away);
        if (distance <= kPushRadius + enemy->GetRadius()) {
            enemy->ApplyKnockback(distance > 0.001f ? away : myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.8f);
            ++levelUpPushed_;
        }
    }
}

void SurvivorRunController::UpdateLevelUpMoment(float dt)
{
    if (levelUpBurstAge_ >= 0.0f) {
        levelUpBurstAge_ += dt;
        if (levelUpBurstAge_ > 0.8f) {
            levelUpBurstAge_ = -1.0f;
        }
    }
    if (levelUpDelay_ <= 0.0f || IsPaused()) {
        return;
    }
    levelUpDelay_ -= dt;
    if (levelUpDelay_ <= 0.0f) {
        levelUpDelay_ = 0.0f;
        // 倒れた後や、選ぶ物が無くなった後は開かない。
        if (!world_.resources.player_->IsDead() && heroPendingLevelUps_ > 0) {
            OpenHeroLevelUp();
        }
    }
}

void SurvivorRunController::QueueLevelUpBurst(myEngine::NeonGridRenderer& renderer) const
{
    if (levelUpBurstAge_ < 0.0f) {
        return;
    }
    const float t = (std::min)(1.0f, levelUpBurstAge_ / 0.8f);
    const float wide = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    // 水色の大きな輪と、少し遅れて広がる白い輪。
    for (int ring = 0; ring < 2; ++ring) {
        const float radius = (ring == 0 ? 7.0f : 4.6f) * wide;
        const float light = (1.0f - t) * (1.0f - t);
        const myEngine::Vector4 color = ring == 0 ? myEngine::Vector4{0.55f * light, 1.5f * light, 2.4f * light, 1.0f}
                                                  : myEngine::Vector4{1.6f * light, 1.7f * light, 1.8f * light, 1.0f};
        constexpr int kSides = 48;
        for (int n = 0; n < kSides; ++n) {
            const float a = myEngine::kTwoPi * static_cast<float>(n) / kSides, b = myEngine::kTwoPi * static_cast<float>(n + 1) / kSides;
            renderer.QueueLine(levelUpBurstAt_ + myEngine::Vector3{std::cos(a) * radius, std::sin(a) * radius, -0.3f},
                               levelUpBurstAt_ + myEngine::Vector3{std::cos(b) * radius, std::sin(b) * radius, -0.3f}, ring == 0 ? 0.16f : 0.08f, color);
        }
    }
}

} // namespace gameplay
