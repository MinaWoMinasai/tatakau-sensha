#include "game/run/session/SurvivorItemPages.h"
#include "game/run/session/SurvivorAudio.h"
#include "game/run/session/SurvivorItemViews.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"

namespace gameplay {

using EventType = SurvivorItemScreen::EventType;

void SurvivorItemPages::Initialize()
{
    screen_.Initialize(itemviews::IconPaths());
}

void SurvivorItemPages::Open(SurvivorItemPage& page)
{
    page_ = &page;
    Refresh();
}

void SurvivorItemPages::Close(const SurvivorItemPage& page)
{
    if (IsOpen(page)) {
        page_ = nullptr;
    }
}

void SurvivorItemPages::Refresh()
{
    if (page_) {
        screen_.Show(page_->BuildView());
    }
}

void SurvivorItemPages::ReadInput()
{
    auto& input = *world_.resources.input_;
    if (options_.IsAutomatic() || !page_ || page_->HandleKeys(input)) {
        return;
    }
    const bool right = input.IsTrigger(input.GetMouseState().rgbButtons[1], input.GetPreMouseState().rgbButtons[1]);
    DrivePointer(input.GetMousePosition(), input.IsPress(input.GetMouseState().rgbButtons[0]), right,
                 static_cast<int>(input.GetMouseState().lZ));
}

void SurvivorItemPages::Click(const SurvivorItemScreen::Hit& hit)
{
    const myEngine::Vector2 at = screen_.CenterOf(hit);
    for (const bool down : {false, true, false}) {
        DrivePointer(at, down, false, 0);
    }
}

void SurvivorItemPages::DrivePointer(const myEngine::Vector2& mouse, bool leftDown, bool rightTrigger, int wheel)
{
    const SurvivorItemScreen::Event event = screen_.UpdatePointer(mouse, leftDown, rightTrigger, wheel);
    if (event.type == EventType::None) {
        return;
    }
    audio_.Play(event.type == EventType::Drop ? "ui_drop" : "ui_click");
    if (page_) {
        page_->HandleEvent(event, screen_.ItemAt(event.source));
    }
}

} // namespace gameplay
