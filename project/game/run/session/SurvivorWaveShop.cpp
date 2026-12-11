#include "game/run/session/SurvivorWaveShop.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorItemViews.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>

namespace gameplay {

using EventType = SurvivorItemScreen::EventType;
using Zone = SurvivorItemScreen::Zone;

void SurvivorWaveShop::Open()
{
    rerolls_ = 0;
    Roll();
    pages_.Open(*this);
}

void SurvivorWaveShop::Roll()
{
    offers_ = hero_.Build().OfferPool(false);
    std::shuffle(offers_.begin(), offers_.end(), random_);
    if (offers_.size() > static_cast<size_t>(config_.shop.offerCount)) {
        offers_.resize(static_cast<size_t>(config_.shop.offerCount));
    }
}

int SurvivorWaveShop::PriceOf(const SurvivorOffer& offer) const
{
    const SurvivorHeroBuild& build = hero_.Build();
    if (offer.kind == SurvivorOffer::Kind::Upgrade) {
        return config_.shop.upgradePrices[static_cast<size_t>((std::min)(build.UpgradeTier(offer.index), survivor::kMaxUpgradeTier - 1))];
    }
    return build.PerkAt(static_cast<size_t>(offer.index)).price;
}

int SurvivorWaveShop::RerollPrice() const
{
    return config_.shop.rerollCost + config_.shop.rerollStep * rerolls_;
}

void SurvivorWaveShop::Buy(size_t index)
{
    if (index >= offers_.size()) {
        return;
    }
    const SurvivorOffer offer = offers_[index];
    const int price = PriceOf(offer);
    if (state_.points < price) {
        world_.gameplayHud->ShowCallout("レベルポイントが足りない", 0.8f);
        return;
    }
    const std::string bought = hero_.Build().OfferName(offer) + ":" + std::to_string(price);
    stats_.log.push_back(std::to_string(state_.stage + 1) + ":" + bought);
    stats_.spent += price;
    state_.points -= price;
    offers_.erase(offers_.begin() + static_cast<std::ptrdiff_t>(index));
    hero_.Take(offer);
    world_.gameplayHud->ShowCallout("買った：" + bought, 0.9f);
}

void SurvivorWaveShop::Reroll()
{
    const int price = RerollPrice();
    if (state_.points < price) {
        return;
    }
    state_.points -= price;
    stats_.spent += price;
    ++stats_.rerolls;
    ++rerolls_;
    Roll();
}

bool SurvivorWaveShop::CanRepair() const
{
    const auto& player = *world_.resources.player_;
    const bool hurt = player.GetVitality().GetWound() > 0 || player.GetHp() < player.GetMaxHp();
    return hurt && state_.points >= config_.health.repairCost;
}

void SurvivorWaveShop::Repair()
{
    if (!CanRepair()) {
        return;
    }
    state_.points -= config_.health.repairCost;
    world_.resources.player_->GetVitality().ClearWound();
    world_.resources.player_->GetVitality().Heal(config_.health.repairHeal);
    ++stats_.repairs;
    stats_.repairSpent += config_.health.repairCost;
    world_.gameplayHud->ShowCallout("修理した", 0.8f);
}

SurvivorItemScreen::View SurvivorWaveShop::BuildView() const
{
    const auto& player = *world_.resources.player_;
    SurvivorItemScreen::View view = itemviews::BuildHero(config_, hero_, player, state_.points);
    view.title = "波 " + std::to_string(state_.stage + 1) + "/" + std::to_string(config_.waves.count) + " おわり　─　ショップ";
    view.help = "HP " + std::to_string(player.GetHp()) + "/" + std::to_string(player.GetMaxHp()) + "（傷 " +
                std::to_string(player.GetVitality().GetWound()) +
                "）　／　クリックで買う　／　HP は波の間に戻らない。修理で傷を全部と HP を治す";
    view.gridTitle = "並んでいる物";
    for (size_t i = 0; i < offers_.size(); ++i) {
        const int price = PriceOf(offers_[i]);
        const bool enough = state_.points >= price;
        SurvivorItemScreen::Item item = itemviews::OfferItem(hero_, offers_[i], static_cast<int>(i));
        item.count = price;
        item.dim = !enough;
        item.title += "　" + std::to_string(price);
        item.actions = enough ? "クリック：買う" : "レベルポイントが足りない";
        view.grid.push_back(item);
    }
    const auto button = [&view](const std::string& text, Command command, bool enabled) {
        view.buttons.push_back({text, static_cast<int>(command), enabled});
    };
    const bool bossNext = state_.stage + 2 == StageCount(config_);
    button("出撃を終える（結果へ）", Command::Leave, true);
    button("次へ：" + (bossNext ? std::string("ボスの波") : "波 " + std::to_string(state_.stage + 2)), Command::Next, true);
    button("修理 " + std::to_string(config_.health.repairCost) + "：傷を治し HP+" + std::to_string(config_.health.repairHeal),
           Command::Repair, CanRepair());
    button("引き直す " + std::to_string(RerollPrice()), Command::Reroll, state_.points >= RerollPrice());
    return view;
}

void SurvivorWaveShop::HandleEvent(const SurvivorItemScreen::Event& event, const SurvivorItemScreen::Item* source)
{
    if (event.type == EventType::Press && event.source.zone == Zone::Button) {
        switch (static_cast<Command>(event.source.index)) {
        case Command::Leave:
            events_.leave();
            return;
        case Command::Next:
            events_.next();
            return;
        case Command::Repair:
            Repair();
            break;
        case Command::Reroll:
            Reroll();
            break;
        }
    } else if (event.type == EventType::Click && source && source->kind == itemviews::kOfferKind) {
        Buy(static_cast<size_t>(source->id));
    } else {
        return;
    }
    pages_.Refresh();
}

} // namespace gameplay
