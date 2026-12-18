#include "game/run/session/SurvivorPauseMenu.h"
#include "GameStartMode.h"
#include "game/run/session/SurvivorAudio.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>

namespace gameplay {

namespace {
// 項目の番号（上から）。
constexpr int kContinue = 0;
constexpr int kRestart = 1;
constexpr int kSettings = 2;
constexpr int kTitle = 3;
// 次の場面の番号。
constexpr int kLeaveToRestart = 0;
constexpr int kLeaveToTitle = 1;
constexpr float kMenuTop = 192.0f;
constexpr float kGearTop = 198.0f;
constexpr float kFadeSeconds = 0.10f;
} // namespace

void SurvivorPauseMenu::Initialize()
{
    focusLostSeen_ = world_.resources.input_->GetFocusLostCount();
}

void SurvivorPauseMenu::Open()
{
    open_ = true;
    age_ = 0.0f;
    audio_.Play("ui_click");
    mouse_ = world_.resources.input_->GetMousePosition();
    menu_.Open(
        {{"つづける", ""}, {"やりなおす", "もう一度きめると、やりなおす"}, {"設定", ""}, {"タイトルへ", "もう一度きめると、タイトルへ"}},
        kMenuTop);
    Update(0.0f);
}

bool SurvivorPauseMenu::TryOpen(bool allowed, bool keyEnabled)
{
    auto& input = *world_.resources.input_;
    const bool left = input.GetFocusLostCount() != focusLostSeen_;
    focusLostSeen_ = input.GetFocusLostCount();
    if (!allowed || !(left || (keyEnabled && input.IsKeyTriggered(DIK_ESCAPE)))) {
        return false;
    }
    Open();
    return true;
}

bool SurvivorPauseMenu::UpdateItems(float dt, const MenuInput& in)
{
    const int picked = dt > 0.0f ? menu_.Update(dt, in) : -1;
    if (menu_.Moved()) {
        audio_.Play("ui_move");
    }
    if (picked == kContinue || (dt > 0.0f && in.back)) {
        // 2回きめる項目の途中なら、戻す操作はそれをやめるだけ。
        if (picked != kContinue && menu_.IsArmed()) {
            menu_.Disarm();
        } else {
            open_ = false;
            audio_.Play("ui_drop");
            return true;
        }
    } else if (picked == kSettings) {
        settings_.Open(in, true);
    } else if (picked == kRestart || picked == kTitle) {
        audio_.Play("ui_click");
        leave_(picked == kRestart ? kLeaveToRestart : kLeaveToTitle);
    }
    return false;
}

bool SurvivorPauseMenu::UpdateSettings(float dt, const MenuInput& in)
{
    if (settings_.Update(dt, in) == SettingsScreen::Result::ReplayTutorial) {
        GameStartSession::RequestTutorial();
        leave_(kLeaveToRestart);
        return true;
    }
    if (settings_.Moved()) {
        audio_.Play("ui_move");
    }
    if (!settings_.IsOpen()) {
        return false;
    }
    kit_.Begin();
    settings_.Queue(kit_);
    kit_.End();
    return true;
}

void SurvivorPauseMenu::Update(float dt)
{
    age_ += dt;
    focusLostSeen_ = world_.resources.input_->GetFocusLostCount();
    const MenuInput in = ReadMenuInput(*world_.resources.input_, mouse_);
    if (settings_.IsOpen() ? UpdateSettings(dt, in) : UpdateItems(dt, in)) {
        return;
    }
    kit_.Begin((std::min)(1.0f, age_ / kFadeSeconds + 0.2f));
    kit_.Darken(NeonMenuKit::Shade::Pause);
    menu_.Queue(kit_);
    cards_.QueueGear(kit_, kGearTop, false);
    kit_.Hints({{{"W", "S"}, "L", "えらぶ"}, {{"Enter"}, "A", "きめる"}, {{"Esc"}, "B", "もどる"}}, in.pad);
    kit_.End();
}

std::string SurvivorPauseMenu::Describe(const std::string& device) const
{
    return settings_.IsOpen() ? settings_.Describe() : std::to_string(menu_.GetSelected()) + (menu_.IsArmed() ? "!" : "") + device;
}

} // namespace gameplay
