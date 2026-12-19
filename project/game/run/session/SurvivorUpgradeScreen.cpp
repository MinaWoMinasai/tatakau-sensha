#include "game/run/session/SurvivorUpgradeScreen.h"
#include "game/run/session/SurvivorAudio.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"
#include <cmath>

namespace gameplay {

namespace {
/// @brief 数字キーで選べる札の数。
constexpr int kNumberKeys = 3;
} // namespace

void SurvivorUpgradeScreen::Open(const SurvivorLevelUpScreen::View& view, const SurvivorHero& hero, const std::string& primaryIcon)
{
    screen_.SetHero(primaryIcon, hero.Hero().look.shape, hero.HeroColor());
    screen_.Open(view);
    mouse_ = world_.resources.input_->GetMousePosition();
}

SurvivorLevelUpScreen::Input SurvivorUpgradeScreen::ReadInput(int columns)
{
    auto& input = *world_.resources.input_;
    const auto pressed = [&input](uint8_t arrow, uint8_t letter, WORD pad) {
        return input.IsKeyTriggered(arrow) || input.IsKeyTriggered(letter) || input.IsGamepadButtonTrigger(pad);
    };
    SurvivorLevelUpScreen::Input in;
    in.mouse = input.GetMousePosition();
    in.mouseMoved = std::abs(in.mouse.x - mouse_.x) + std::abs(in.mouse.y - mouse_.y) > 1.0f;
    mouse_ = in.mouse;
    in.click = input.IsTrigger(input.GetMouseState().rgbButtons[0], input.GetPreMouseState().rgbButtons[0]);
    in.move += pressed(DIK_DOWN, DIK_S, XINPUT_GAMEPAD_DPAD_DOWN) ? columns : 0;
    in.move -= pressed(DIK_UP, DIK_W, XINPUT_GAMEPAD_DPAD_UP) ? columns : 0;
    if (columns > 1) {
        in.move += pressed(DIK_RIGHT, DIK_D, XINPUT_GAMEPAD_DPAD_RIGHT) ? 1 : 0;
        in.move -= pressed(DIK_LEFT, DIK_A, XINPUT_GAMEPAD_DPAD_LEFT) ? 1 : 0;
    }
    in.confirm = pressed(DIK_RETURN, DIK_SPACE, XINPUT_GAMEPAD_A);
    for (int i = 0; i < kNumberKeys; ++i) {
        if (input.IsKeyTriggered(static_cast<uint8_t>(DIK_1 + i))) {
            in.number = i;
        }
    }
    return in;
}

int SurvivorUpgradeScreen::Update(float dt, int columns)
{
    const size_t before = screen_.GetSelected();
    const bool wasClosing = screen_.IsClosing();
    // 自動確認は、札を直接決める（本物の入力は読まない）。
    const int picked = screen_.Update(dt, options_.IsAutomatic() ? SurvivorLevelUpScreen::Input{} : ReadInput(columns));
    if (!wasClosing && screen_.IsClosing()) {
        audio_.Play("card_pick");
    } else if (screen_.GetSelected() != before) {
        audio_.Play("ui_move");
    }
    return picked;
}

} // namespace gameplay
