#include "DebugCamera.h"
#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")

namespace myEngine {

DebugCamera::DebugCamera()
{
    fovY_ = 0.45f;
    aspectRatio_ = (float(WinApp::kClientWidth) / float(WinApp::kClientHeight));
    nearClip_ = 0.1f;
    farClip_ = 5000.0f;
}

void DebugCamera::Initialize() {}

void DebugCamera::Update(const DIMOUSESTATE& mousestate, const std::span<const BYTE>& key, Vector2 leftStick)
{
    static Vector3 rotation = {};

    // マウスで回転
    if (input_.IsPress(mousestate.rgbButtons[2]) && input_.IsRelease(key[DIK_LSHIFT])) {
        rotation.y += mousestate.lX * velocity_.x; // ヨー
        rotation.x += mousestate.lY * velocity_.y; // ピッチ
    }

    // pitchに制限をかけない代わりに姿勢が崩れないように回転を行列で制御
    Matrix4x4 rotY = MakeRotateYMatrix(rotation.y);
    Matrix4x4 rotX = MakeRotateXMatrix(rotation.x);
    Matrix4x4 rot = Multiply(rotX, rotY); // Pitch後Yaw回転

    Vector3 forward = TransformMatrix(Vector3{0, 0, 1}, rot); // Z方向に向かって回転
    Vector3 right = TransformMatrix(Vector3{1, 0, 0}, rot);
    Vector3 up = Cross(forward, right);

    // パン（平行移動）
    if (input_.IsPress(mousestate.rgbButtons[2]) && input_.IsPress(key[DIK_LSHIFT])) {
        target_ = Add(target_, Multiply(-mousestate.lX * velocity_.x, right));
        target_ = Add(target_, Multiply(mousestate.lY * velocity_.y, up));
    }

    if (fabs(leftStick.x) > 0.1f || fabs(leftStick.y) > 0.1f) {
        // スティックの入力値を使ってパン（平行移動）
        target_ = Add(target_, Multiply(-leftStick.x * velocity_.x * 5.0f, right)); // X: 左右
        target_ = Add(target_, Multiply(-leftStick.y * velocity_.y * 5.0f, up));    // Y: 上下
    }
    // ズーム
    if (mousestate.lZ != 0) {
        distance_ -= mousestate.lZ * velocity_.z * 0.1f;
        distance_ = std::max(distance_, 0.1f);
    }

    // カメラ位置の算出
    Vector3 cameraPos = Add(target_, Multiply(-distance_, forward));
    eye_ = cameraPos;

    // View行列の作成
    viewMatrix_ = MakeLookAtMatrix(cameraPos, target_, up);

    UpdateProjectionMatrices();
}

void DebugCamera::SetProjectionJitter(const Vector2& jitter)
{
    projectionJitter_ = jitter;
    UpdateProjectionMatrices();
}

void DebugCamera::UpdateProjectionMatrices()
{
    unjitteredProjectionMatrix_ = MakePerspectiveForMatrix(fovY_, aspectRatio_, nearClip_, farClip_);
    unjitteredViewProjectionMatrix_ = Multiply(viewMatrix_, unjitteredProjectionMatrix_);
    projectionMatrix_ = unjitteredProjectionMatrix_;
    projectionMatrix_.m[2][0] += projectionJitter_.x;
    projectionMatrix_.m[2][1] += projectionJitter_.y;
    viewProjectionMatrix_ = Multiply(viewMatrix_, projectionMatrix_);
}

} // namespace myEngine
