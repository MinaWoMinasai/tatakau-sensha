#include "game/player/actor/PlayerControls.h"
#include "Calculation.h"
#include "Camera.h"
#include "Input.h"
#include "WinApp.h"
#include "game/player/actor/FloorAim.h"
#include <cmath>

namespace {
constexpr int kLeftButton = 0;
constexpr int kRightButton = 1;
constexpr float kMinAimDistance = 0.001f;
// 自動で撃つとき、これより強く動いていれば、その向きを狙う。
constexpr float kAutoAimMinInput = 0.2f;
constexpr myEngine::Vector2 kFloorAimViewport{1280.0f, 720.0f};
} // namespace

void PlayerControls::Initialize()
{
    input_ = myEngine::Input::GetInstance();
}

void PlayerControls::SetDemoInput(bool enabled, const myEngine::Vector2& move, const myEngine::Vector3& aimWorld, bool shoot, bool dash)
{
    demo_.enabled = enabled;
    demo_.move = move;
    demo_.aim = aimWorld;
    demo_.shoot = shoot;
    demo_.dash = dash;
    if (enabled) {
        waitingRelease_ = false;
    }
}

bool PlayerControls::IsMousePressed(int button) const
{
    return input_->IsPress(input_->GetMouseState().rgbButtons[button]);
}

void PlayerControls::UpdateRelease()
{
    if (waitingRelease_ && !IsMousePressed(kLeftButton) && !IsMousePressed(kRightButton)) {
        waitingRelease_ = false;
    }
}

myEngine::Vector3 PlayerControls::ReadMove() const
{
    if (demo_.enabled) {
        return {demo_.move.x, demo_.move.y, 0.0f};
    }
    if (input_->IsGamepadActive()) {
        // アナログスティック: 方向と傾き（長さは移動の1ステップで制限する）。
        const myEngine::Vector2 move = input_->GetGamepadMove();
        return {move.x, move.y, 0.0f};
    }
    auto axis = [this](int negative, int positive) {
        const auto& key = input_->GetKey();
        return (input_->IsPress(key[positive]) ? 1.0f : 0.0f) - (input_->IsPress(key[negative]) ? 1.0f : 0.0f);
    };
    return {axis(DIK_A, DIK_D), axis(DIK_S, DIK_W), 0.0f};
}

myEngine::Vector3 PlayerControls::ReadAim(myEngine::Camera* camera, const myEngine::Vector3& position, const myEngine::Vector3& current,
                                          const myEngine::Vector3& move) const
{
    if (demo_.enabled) {
        return myEngine::NormalizeOr(demo_.aim - position, current, kMinAimDistance);
    }
    if (input_->IsGamepadActive()) {
        return ReadStickAim(current, move);
    }
    return floorAim_ ? ReadFloorAim(camera, position, current) : ReadMouseAim(*camera, position);
}

myEngine::Vector3 PlayerControls::ReadStickAim(const myEngine::Vector3& current, const myEngine::Vector3& move) const
{
    // ツインスティックの照準: 右スティックで砲身の向きを決め、離すと最後の向きを保つ。
    // 置いたままのマウスで照準が引っ張られないよう、OSのカーソルは無視する。
    myEngine::Vector2 aim{};
    if (input_->TryGetGamepadAim(aim)) {
        return myEngine::Normalize(myEngine::Vector3{aim.x, aim.y, 0.0f});
    }
    if (autoFire_ && myEngine::Length(move) > kAutoAimMinInput) {
        return myEngine::Normalize(move);
    }
    return current;
}

myEngine::Vector3 PlayerControls::ReadFloorAim(myEngine::Camera* camera, const myEngine::Vector3& position,
                                               const myEngine::Vector3& current) const
{
    auto* window = myEngine::WinApp::GetInstance();
    POINT cursor{};
    if (!camera || !window || !GetCursorPos(&cursor) || !ScreenToClient(window->GetHwnd(), &cursor)) {
        return current;
    }
    myEngine::Vector2 mouse{static_cast<float>(cursor.x), static_cast<float>(cursor.y)};
    window->ClientToLogical(mouse.x, mouse.y);
    myEngine::Vector2 pixel{};
    myEngine::Vector3 target{};
    if (!flooraim::TryClientToViewport(mouse, kFloorAimViewport, kFloorAimViewport, pixel) ||
        !flooraim::TryScreenToFloorFromViewProjection(pixel, kFloorAimViewport, camera->GetViewProjectionMatrix(), 0.0f, target)) {
        return current;
    }
    const myEngine::Vector3 offset = target - position;
    const float length = myEngine::Length(offset);
    if (!flooraim::Finite(offset) || !std::isfinite(length) || length <= kMinAimDistance) {
        return current;
    }
    return myEngine::Normalize(offset);
}

myEngine::Vector3 PlayerControls::ReadMouseAim(myEngine::Camera& camera, const myEngine::Vector3& position) const
{
    const myEngine::Matrix4x4 viewport =
        myEngine::MakeViewportMatrix(0, 0, myEngine::WinApp::kClientWidth, myEngine::WinApp::kClientHeight, 0, 1);
    const myEngine::Matrix4x4 toWorld = myEngine::Inverse(camera.GetViewMatrix() * camera.GetProjectionMatrix() * viewport);
    // マウスの位置を通る線と、Z=0 の平面が交わる点を狙う。
    const myEngine::Vector2 mouse = input_->GetMousePosition();
    const myEngine::Vector3 nearPoint = myEngine::TransformMatrix(myEngine::Vector3(mouse.x, mouse.y, 0.0f), toWorld);
    const myEngine::Vector3 farPoint = myEngine::TransformMatrix(myEngine::Vector3(mouse.x, mouse.y, 1.0f), toWorld);
    const myEngine::Vector3 ray = myEngine::Normalize(farPoint - nearPoint);
    const myEngine::Vector3 target = nearPoint + ray * (-nearPoint.z / ray.z);
    return myEngine::Normalize(target - position);
}

bool PlayerControls::ConsumeDash(bool rightClickTaken)
{
    if (waitingRelease_) {
        return false;
    }
    if (demo_.enabled) {
        return std::exchange(demo_.dash, false);
    }
    const bool rightClick =
        rightClickDash_ && !rightClickTaken &&
        input_->IsTrigger(input_->GetMouseState().rgbButtons[kRightButton], input_->GetPreMouseState().rgbButtons[kRightButton]);
    const bool shift = shiftDash_ && input_->IsTrigger(input_->GetKey()[DIK_LSHIFT], input_->GetPreKey()[DIK_LSHIFT]);
    return rightClick || shift;
}

PlayerWeapons::Trigger PlayerControls::ReadTrigger() const
{
    PlayerWeapons::Trigger trigger{};
    if (demo_.enabled) {
        trigger = {demo_.shoot, demo_.special};
    } else {
        trigger = {autoFire_ || IsMousePressed(kLeftButton), IsMousePressed(kRightButton)};
    }
#if defined(USE_IMGUI) && !defined(NDEBUG)
    trigger.fire = trigger.fire || debugAutoFire_;
#endif
    return trigger;
}
