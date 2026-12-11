#pragma once
#include "PostEffectSettings.h"

namespace myEngine {

/// @brief 画面全体のぼかし方。
enum class ScreenSmoothing {
    Off,
    Gaussian,
    Box5x5
};

/// @brief 画面効果のうち、使うかどうかと、演出で上乗せする前の基準の値。シェーダーへ渡す値（BloomParam）の元になる。
struct PostEffectOptions {
    bool depthOutline = true;
    bool depthFog = false;
    bool ssao = true;
    bool ssaoDenoise = true;
    bool ssr = true;
    bool ssrDenoise = true;
    bool motionVector = true;
    bool temporalAccumulation = true;
    bool temporalJitter = true;
    float temporalJitterScale = 1.0f;
    bool grayscale = false;
    bool inverted = false;
    // ScreenSmoothing の番号（編集画面の一覧と同じ並び）。
    int smoothing = static_cast<int>(ScreenSmoothing::Off);
    float gaussianBlend = 0.0f;
    float boxBlurBlend = 0.0f;
    float bloomIntensity = 0.35f;
    float distortionAmount = 0.0f;
    float chromAbAmount = 0.0f;
    int debugView = 0;

    /// @brief 動きベクトルが使える状態か（前のフレームと重ねる処理の前提）。
    bool HasUsableMotion(const BloomParam& param) const;
};

/// @brief 画面効果の初めの値を返す。
BloomParam MakeDefaultPostEffectParam();
/// @brief ネオンの芯を残し、見えるハローを付けるブルームの値にする。
void ApplyVisibleNeonBloomPreset(BloomParam& param);
/// @brief 編集した値を範囲に収め、使うかどうかをシェーダーへ渡す値へ写す。
void ApplyPostEffectOptions(PostEffectOptions& options, BloomParam& param);
/// @brief 水面の設定をシェーダーへ渡す値へ写す。
void ApplyWaterSettings(const WaterPostProcessSettings& water, BloomParam& param);

} // namespace myEngine
