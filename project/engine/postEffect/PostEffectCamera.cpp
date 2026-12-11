#include "PostEffectCamera.h"
#include "Calculation.h"
#include "Camera.h"
#include "DebugCamera.h"
#include "Object3dCommon.h"
#include "WinApp.h"
#include <cmath>

namespace myEngine {
namespace {
// ずらし方を、この数のフレームで1周させる。
constexpr uint32_t kJitterSampleCount = 8;

/// @brief 指定基数のHalton列を求め、射影ジッターのサンプルに使う。
float Halton(uint32_t index, uint32_t base)
{
    float result = 0.0f;
    float fraction = 1.0f / static_cast<float>(base);

    while (index > 0) {
        result += fraction * static_cast<float>(index % base);
        index /= base;
        fraction /= static_cast<float>(base);
    }

    return result;
}

/// @brief カメラの行列と、深度の範囲を写す。
Matrix4x4 ReadCamera(const Camera& camera, BloomParam& param)
{
    param.ssrViewMatrix = camera.GetViewMatrix();
    param.depthNearClip = camera.GetLens().nearClip;
    param.depthFarClip = camera.GetLens().farClip;
    return camera.GetViewProjectionMatrix();
}
} // namespace

void PostEffectCamera::ApplyJitter(bool enabled, float scale, BloomParam& param)
{
    if (enabled) {
        previousJitter_ = jitter_;
        const uint32_t sampleIndex = (jitterIndex_ % kJitterSampleCount) + 1u;
        const float jitterX = Halton(sampleIndex, 2u) - 0.5f;
        const float jitterY = Halton(sampleIndex, 3u) - 0.5f;
        jitter_ = {(jitterX * 2.0f / static_cast<float>(WinApp::kRenderWidth)) * scale,
                   (-jitterY * 2.0f / static_cast<float>(WinApp::kRenderHeight)) * scale};
        ++jitterIndex_;
    } else {
        jitter_ = {0.0f, 0.0f};
        previousJitter_ = {0.0f, 0.0f};
    }
    param.temporalJitter = jitter_;
    param.temporalPreviousJitter = previousJitter_;

    Object3dCommon* objectCommon = Object3dCommon::GetInstance();
    if (objectCommon->GetDefaultCamera()) {
        objectCommon->GetDefaultCamera()->SetProjectionJitter(jitter_);
    }
    if (objectCommon->GetDebugCamera()) {
        objectCommon->GetDebugCamera()->SetProjectionJitter(jitter_);
    }
}

void PostEffectCamera::ResetJitter(BloomParam& param)
{
    jitterIndex_ = 0;
    jitter_ = {0.0f, 0.0f};
    previousJitter_ = {0.0f, 0.0f};
    param.temporalJitter = jitter_;
    param.temporalPreviousJitter = previousJitter_;
}

bool PostEffectCamera::Update(const Camera* showcaseCamera, BloomParam& param)
{
    Object3dCommon* objectCommon = Object3dCommon::GetInstance();
    param.ssrViewMatrix = MakeIdentity4x4();
    Matrix4x4 current = MakeIdentity4x4();
    bool usingDebugCamera = false;
    if (showcaseCamera) {
        current = ReadCamera(*showcaseCamera, param);
    } else if (objectCommon->GetIsDebugCamera() && objectCommon->GetDebugCamera()) {
        DebugCamera* debugCamera = objectCommon->GetDebugCamera();
        param.ssrViewMatrix = debugCamera->GetViewMatrix();
        param.depthNearClip = debugCamera->GetNearClip();
        param.depthFarClip = debugCamera->GetFarClip();
        current = debugCamera->GetViewProjectionMatrix();
        usingDebugCamera = true;
    } else if (objectCommon->GetDefaultCamera()) {
        current = ReadCamera(*objectCommon->GetDefaultCamera(), param);
    }

    const bool switched = !hasPrevious_ || previousUsedDebugCamera_ != usingDebugCamera;
    if (switched) {
        previousViewProjection_ = current;
        hasPrevious_ = true;
    }

    matrixDelta_ = 0.0f;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            matrixDelta_ += std::abs(current.m[row][column] - previousViewProjection_.m[row][column]);
        }
    }

    param.motionCurrentViewProjection = current;
    param.motionPreviousViewProjection = previousViewProjection_;
    param.motionInverseCurrentViewProjection = Inverse(current);
    previousViewProjection_ = current;
    previousUsedDebugCamera_ = usingDebugCamera;
    return switched;
}

void PostEffectCamera::ApplyProjection(BloomParam& param)
{
    constexpr float kDefaultFovY = 0.45f;
    const Camera* camera = Object3dCommon::GetInstance()->GetDefaultCamera();
    const float aspectRatio = static_cast<float>(WinApp::kRenderWidth) / static_cast<float>(WinApp::kRenderHeight);
    const float tanHalfFovY = std::tan((camera ? camera->GetLens().fovY : kDefaultFovY) * 0.5f);
    param.ssrProjectionScale = {aspectRatio * tanHalfFovY, tanHalfFovY};
}

} // namespace myEngine
