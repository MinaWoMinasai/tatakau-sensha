#include "game/run/autotest/SurvivorSectorScreens.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorHeroRoster.h"
#include "game/run/session/SurvivorItemPages.h"
#include "game/run/session/SurvivorLevelUp.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/run/session/SurvivorUpgradeCards.h"
#include "game/run/session/SurvivorUpgradeScreen.h"
#include "game/run/session/SurvivorWaveShop.h"
#include <algorithm>

namespace gameplay {

using Zone = SurvivorItemScreen::Zone;

namespace {
// 強化の画面を読む秒（最初の数回は、プレビューが動き出すまで待つ）と、画面を保存する回数。
constexpr float kFirstReadSeconds = 2.0f;
constexpr float kReadSeconds = 0.4f;
constexpr size_t kFirstReads = 3;
constexpr size_t kLevelUpShots = 4;
constexpr float kCloseShotSeconds = 0.12f;
// 拠点とショップのボタンの番号。
constexpr int kSortieButton = 0, kUnlockButton = 1;
constexpr int kLeaveButton = 0, kNextButton = 1, kRepairButton = 2, kRerollButton = 3;
constexpr int kMaxRerolls = 3;
constexpr int kMaxPurchases = 12;
/// @brief 引き直した後に、これだけ残っているときだけ引き直す。
constexpr int kRerollReserve = 150;
} // namespace

SurvivorSectorScreens::SurvivorSectorScreens(SurvivorRunParts& run, SurvivorTestShots& shots) : run_(run), shots_(shots)
{
    // MYENGINE_SURVIVOR_PICK=perk・skill・newsub・newperk：パーク・専用スキル・後から足した副武器・後から足したパークを先に選ぶ。
    char value[16]{};
    const DWORD length = GetEnvironmentVariableA("MYENGINE_SURVIVOR_PICK", value, sizeof(value));
    const std::string pick = length > 0 && length < sizeof(value) ? value : "";
    isPreferred_ = [this, pick](const SurvivorOffer& offer) {
        using Kind = SurvivorOffer::Kind;
        return (pick == "perk" && offer.kind == Kind::Perk) || (pick == "skill" && offer.kind == Kind::Skill) ||
               (pick == "newsub" && offer.kind == Kind::SubWeapon && offer.index >= static_cast<int>(survivor::SubWeapon::Mortar)) ||
               (pick == "newperk" && offer.kind == Kind::Perk && offer.index >= static_cast<int>(run_.hero.Build().FirstNewPerk()));
    };
}

bool SurvivorSectorScreens::CaptureLevelUp()
{
    const size_t chosen = run_.levelUp.GetLog().size();
    if (chosen == 0 && shots_.TakeOnce("hero_levelup")) {
        return true;
    }
    SurvivorLevelUpScreen& screen = run_.upgradeScreen.Screen();
    if (!run_.config.hud.levelUpScreen || screen.IsClosing()) {
        return false;
    }
    // MYENGINE_SURVIVOR_PREVIEWS=1 なら、最初の画面で全部のプレビューを1つずつ保存する。
    const auto& icons = SurvivorLevelUpScreen::IconNames();
    if (previewNext_ < icons.size() && GetEnvironmentVariableA("MYENGINE_SURVIVOR_PREVIEWS", nullptr, 0) > 0) {
        const std::string& key = icons[previewNext_++];
        screen.ShowPreview(key, 5, previewNext_ % 2 == 0, 3.2f);
        shots_.Take("preview_" + key);
        return true;
    }
    // 始めの数回は、選ぶ札を替えて画面を保存する。
    if (levelUpShots_ <= chosen && chosen >= 1 && chosen <= kLevelUpShots) {
        levelUpShots_ = chosen + 1;
        screen.Select(chosen % 3);
        screen.ShowPreview(SurvivorUpgradeCards(run_.config, run_.hero).OfferCard(run_.levelUp.GetOffers()[screen.GetSelected()]).icon, 3,
                           false, 2.0f);
        shots_.Take("hero_levelup_" + std::to_string(chosen + 1));
        return true;
    }
    return false;
}

size_t SurvivorSectorScreens::ChooseOffer() const
{
    const auto score = [this](const SurvivorOffer& offer) {
        return isPreferred_(offer) ? 3 : offer.IsMainWeapon() ? 2 : offer.kind == SurvivorOffer::Kind::SubWeapon ? 1 : 0;
    };
    const auto& offers = run_.levelUp.GetOffers();
    const auto best = std::max_element(offers.begin(), offers.end(), [&](const SurvivorOffer& a, const SurvivorOffer& b) {
        return score(a) < score(b);
    });
    return static_cast<size_t>(best - offers.begin());
}

void SurvivorSectorScreens::AnswerLevelUp()
{
    if (!shots_.CanTake()) {
        return;
    }
    const bool newScreen = run_.config.hud.levelUpScreen;
    SurvivorLevelUpScreen& screen = run_.upgradeScreen.Screen();
    const size_t chosen = run_.levelUp.GetLog().size();
    if (newScreen && !screen.IsClosing() && screen.GetAge() < (chosen < kFirstReads ? kFirstReadSeconds : kReadSeconds)) {
        return;
    }
    if (CaptureLevelUp()) {
        return;
    }
    if (!newScreen) {
        run_.levelUp.Choose(ChooseOffer());
        run_.pages.Refresh();
    } else if (!screen.IsClosing()) {
        // 決めてから閉じる演出を通す。途中の画面を1回保存する。
        screen.Pick(ChooseOffer());
    } else if (run_.levelUp.UsesEffect() && chosen >= 1 && screen.GetClosing() >= kCloseShotSeconds) {
        shots_.TakeOnce("hero_levelup_close");
    }
}

void SurvivorSectorScreens::TryUnlock()
{
    const auto& heroes = run_.config.heroes.heroes;
    const auto clickCard = [this](int hero) {
        const std::vector<int> order = run_.roster.CardOrder();
        if (const auto card = std::find(order.begin(), order.end(), hero); card != order.end()) {
            run_.pages.Click({Zone::Card, static_cast<int>(card - order.begin())});
        }
    };
    const int wanted = survivor::FindHero(heroes, run_.config.heroes.start);
    if (const std::vector<int> candidates = survivor::HeroUnlockCandidates(run_.roster.GetSave(), heroes); !candidates.empty()) {
        const survivor::HeroDefinition& target = heroes[static_cast<size_t>(candidates.front())];
        run_.roster.EnsurePoints(target.unlockCost);
        clickCard(candidates.front());
        run_.pages.Click({Zone::Button, kUnlockButton});
        unlockOk_ = survivor::IsHeroUnlocked(run_.roster.GetSave(), target) && run_.roster.GetSave().points == 0;
    }
    clickCard(wanted);
}

void SurvivorSectorScreens::OperateBase()
{
    if (!shots_.CanTake()) {
        return;
    }
    switch (baseStep_) {
    case BaseStep::Capture:
        shots_.Take("hero_select");
        baseStep_ = BaseStep::Unlock;
        break;
    case BaseStep::Unlock:
        TryUnlock();
        shots_.Take("hero_select_after");
        baseStep_ = BaseStep::Sortie;
        break;
    case BaseStep::Sortie:
        run_.pages.Click({Zone::Button, kSortieButton});
        break;
    }
}

void SurvivorSectorScreens::BuyAll()
{
    const auto cheaper = [this](const SurvivorOffer& a, const SurvivorOffer& b) {
        return run_.shop.PriceOf(a) < run_.shop.PriceOf(b);
    };
    for (int i = 0; i < kMaxPurchases; ++i) {
        const auto& offers = run_.shop.GetOffers();
        const auto cheapest = std::min_element(offers.begin(), offers.end(), cheaper);
        if (cheapest == offers.end() || run_.shop.PriceOf(*cheapest) > run_.state.points) {
            return;
        }
        run_.pages.Click({Zone::Grid, static_cast<int>(cheapest - offers.begin())});
    }
}

void SurvivorSectorScreens::OperateShop()
{
    if (!shots_.CanTake()) {
        return;
    }
    switch (shopStep_) {
    case ShopStep::Capture:
        shots_.Take("wave_break");
        shopStep_ = ShopStep::Buy;
        break;
    case ShopStep::Buy:
        // 修理を押し、買えるだけ買い、残りが多ければ引き直してまた買う。
        run_.pages.Click({Zone::Button, kRepairButton});
        BuyAll();
        for (int i = 0; i < kMaxRerolls && run_.state.points >= run_.shop.RerollPrice() + kRerollReserve; ++i) {
            run_.pages.Click({Zone::Button, kRerollButton});
            BuyAll();
        }
        shots_.Take("wave_break_after");
        shopStep_ = ShopStep::Leave;
        break;
    case ShopStep::Leave:
        // 波を全部通す確認では、ボスの波まで進む。次の波の間からは、始めの写真を撮らずに買う。
        if (run_.options.fullRun && !IsBossStage(run_.config, run_.state)) {
            shopStep_ = ShopStep::Buy;
            run_.pages.Click({Zone::Button, kNextButton});
        } else {
            run_.pages.Click({Zone::Button, kLeaveButton});
        }
        break;
    }
}

} // namespace gameplay
