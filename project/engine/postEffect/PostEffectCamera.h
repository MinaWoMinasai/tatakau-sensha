#pragma once
#include "PostEffectSettings.h"
#include <cstdint>

namespace myEngine {

/// @brief 画面効果が使うカメラの行列。前のフレームの行列を覚え、毎フレーム投影を1画素より小さくずらす。
class PostEffectCamera {
public:
    /// @brief 投影を少しずらし、場面のカメラへ渡す。
    /// @param enabled false なら、ずらさない。
    void ApplyJitter(bool enabled, float scale, BloomParam& param);
    /// @brief 今のカメラの行列を、シェーダーへ渡す値へ写す。
    /// @param showcaseCamera 見本の表示で使うカメラ。なければ場面のカメラを使う。
    /// @return カメラが切り替わり、前のフレームと比べられないなら true。
    bool Update(const Camera* showcaseCamera, BloomParam& param);
    /// @brief 画角を、深度から位置を戻すための値へ写す。
    static void ApplyProjection(BloomParam& param);

    /// @brief ずらす順番を初めに戻す。
    void ResetJitter(BloomParam& param);

    /// @brief 前のフレームの行列を忘れる。
    void ForgetPrevious()
    {
        hasPrevious_ = false;
    }

    const Vector2& GetJitter() const
    {
        return jitter_;
    }

    /// @brief 前のフレームとの行列の差の合計を返す。
    float GetMatrixDelta() const
    {
        return matrixDelta_;
    }

private:
    Vector2 jitter_{0.0f, 0.0f};
    Vector2 previousJitter_{0.0f, 0.0f};
    uint32_t jitterIndex_ = 0;
    Matrix4x4 previousViewProjection_{};
    bool hasPrevious_ = false;
    bool previousUsedDebugCamera_ = false;
    float matrixDelta_ = 0.0f;
};

} // namespace myEngine
