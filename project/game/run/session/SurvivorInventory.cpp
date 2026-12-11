#include "game/run/session/SurvivorInventory.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorItemViews.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/session/GameplaySystems.h"

namespace gameplay {

void SurvivorInventory::Open()
{
    if (open_) {
        return;
    }
    if (config_.hud.levelUpScreen) {
        SurvivorLevelUpScreen::View view;
        view.inventory = true;
        view.level = state_.level;
        view.cards = cards_.OwnedCards();
        screen_.Open(view, hero_, cards_.PrimaryIcon());
    } else {
        pages_.Open(*this);
    }
    open_ = true;
    ++opens_;
}

void SurvivorInventory::Close()
{
    open_ = false;
    pages_.Close(*this);
}

void SurvivorInventory::Update(float dt)
{
    if (config_.hud.levelUpScreen) {
        screen_.Update(dt, 2);
    } else {
        pages_.ReadInput();
    }
}

SurvivorItemScreen::View SurvivorInventory::BuildView() const
{
    SurvivorItemScreen::View view = itemviews::BuildHero(config_, hero_, *world_.resources.player_, state_.points);
    view.title = "組み立て：" + hero_.Hero().name;
    view.help = std::string("Tab で閉じる　／　開いている間は止まる") +
                (config_.heroes.levelUps ? "" : "　／　技の強化とパークは波の間のショップで買う");
    view.gridTitle = " ";
    view.buttons.push_back({"閉じる（Tab）", 0, true});
    return view;
}

void SurvivorInventory::HandleEvent(const SurvivorItemScreen::Event& event, const SurvivorItemScreen::Item*)
{
    if (event.type == SurvivorItemScreen::EventType::Press && event.source.zone == SurvivorItemScreen::Zone::Button) {
        Close();
    }
}

} // namespace gameplay
