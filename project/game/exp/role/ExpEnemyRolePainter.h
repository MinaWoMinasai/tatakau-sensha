#pragma once
#include "MathTypes.h"
#include <cstdint>

namespace myEngine {
class NeonGridRenderer;
}

namespace expenemy {
/// @brief 役割を持つ敵の絵を、ネオンの線と塗りで積むための筆。敵の中心と向きを基準にする。
class RolePainter {
public:
    /// @brief カメラの向き。線はカメラに向けて太さを付ける。
    struct Camera {
        myEngine::Vector3 right;
        myEngine::Vector3 up;
        myEngine::Vector3 forward;
    };

    /// @brief 描く敵の位置・向き・色。
    struct Pose {
        myEngine::Vector3 center;
        myEngine::Vector3 facing;
        myEngine::Vector4 color;
    };

    /// @param fillOnly true なら体の塗りだけ、false なら体の輪郭と予告の線を描く。
    RolePainter(myEngine::NeonGridRenderer& renderer, const Camera& camera, const Pose& pose, float lineWidth, bool fillOnly);

    /// @brief 体。塗りだけのときは塗り、そうでなければ輪郭。点は6つまで。
    void Body(const myEngine::Vector3* points, uint32_t count, const myEngine::Vector4& color) const;
    void Line(const myEngine::Vector3& from, const myEngine::Vector3& to, float thickness, const myEngine::Vector4& color) const;
    void Contour(const myEngine::Vector3& from, const myEngine::Vector3& to, float thickness, const myEngine::Vector4& color) const;
    /// @brief 正面から angle だけ回した、中心から radius の位置。
    myEngine::Vector3 ArcPoint(float angle, float radius) const;

    const myEngine::Vector3& Center() const
    {
        return pose_.center;
    }

    const myEngine::Vector3& Forward() const
    {
        return pose_.facing;
    }

    const myEngine::Vector3& Side() const
    {
        return side_;
    }

    const myEngine::Vector4& Color() const
    {
        return pose_.color;
    }

    const Camera& GetCamera() const
    {
        return camera_;
    }

    float Width() const
    {
        return width_;
    }

    bool IsFillOnly() const
    {
        return fillOnly_;
    }

private:
    myEngine::NeonGridRenderer& renderer_;
    Camera camera_;
    Pose pose_;
    myEngine::Vector3 side_;
    float width_;
    bool fillOnly_;
};

/// @brief 攻撃後の隙の間、体の左右に出す短い縦線。ratio は隙の残り。
void DrawRecoveryBars(const RolePainter& painter, float ratio);
/// @brief 攻撃予告の線の先に出す、止まり線。
void DrawTelegraphStop(const RolePainter& painter, float distance, const myEngine::Vector4& color);
/// @brief 攻撃予告の色。固定したら明るい橙、狙っている間は tracking。
myEngine::Vector4 TelegraphColor(bool locked, const myEngine::Vector4& tracking);

/// @brief 攻撃予告の線を、体からこの距離だけ離して始める。
inline constexpr float kTelegraphStart = 1.5f;
/// @brief 攻撃予告で体を大きく見せる割合。
inline constexpr float kTelegraphBodyPulse = 0.10f;
/// @brief 狙っている間の予告の色（橙）。
inline constexpr myEngine::Vector4 kTrackingColor{1.8f, 0.50f, 0.12f, 0.52f};
/// @brief 攻撃後の隙の色（水色）。
inline constexpr myEngine::Vector4 kRecoveryColor{0.25f, 1.0f, 1.2f, 0.75f};
} // namespace expenemy
