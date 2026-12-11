#pragma once
#include "PostEffectOptions.h"

namespace myEngine {

/// @brief 被弾・衝撃・熱などの一時的な演出と、場面の見た目を、基準の値へ重ねてシェーダーへ渡す値を作る。
class ScreenEffectComposer {
public:
    /// @brief 演出を重ねる前の値を覚える。
    void CaptureBase(const BloomParam& param);
    /// @brief 基準の値へ、今の演出と場面の見た目を重ねる。
    void Compose(const PostEffectOptions& options, BloomParam& param) const;

    /// @brief 白黒にするかを決める。
    void SetGrayscale(bool enabled)
    {
        forceGrayscale_ = enabled;
    }

    /// @brief 画面全体のガウスぼかしの最低の強さを決める。
    void SetGaussianOverride(float intensity);
    /// @brief 1回の光と衝撃波を決める。
    void SetPulse(float bloomBoost, float chromAbAmount, const Vector2& center, float radius, float width, float strength);

    /// @brief 続いている画面の演出を決める。
    void SetState(const ScreenEffectState& state)
    {
        state_ = state;
    }

    /// @brief 場面のブラウン管風の見た目を決める。
    void SetArenaLook(const ArenaLookSettings& look)
    {
        arenaLook_ = look;
    }

    const ScreenEffectState& GetState() const
    {
        return state_;
    }

    /// @brief 今の演出による、ブルームの光の強さの倍率を返す。
    float GetBloomGainScale() const;

private:
    void ApplyArenaLook(BloomParam& param) const;

    BloomParam base_{};
    ScreenEffectState state_{};
    PostEffectPulse pulse_{};
    ArenaLookSettings arenaLook_{};
    float gaussianOverride_ = 0.0f;
    bool forceGrayscale_ = false;
};

} // namespace myEngine
