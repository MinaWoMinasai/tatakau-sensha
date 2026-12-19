#pragma once
#include <numbers>

namespace myEngine {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTwoPi = 2.0f * kPi;  // 1周
constexpr float kHalfPi = 0.5f * kPi; // 直角
constexpr float kDegToRad = kPi / 180.0f;

/// @brief 度をラジアンにする。
constexpr float ToRadians(float degrees)
{
    return degrees * kPi / 180.0f;
}

/// @brief 2成分の座標・方向・大きさを表す値型。
struct Vector2 {
    float x;
    float y;
};

/// @brief 3成分の座標・方向・大きさを表す値型。
struct Vector3 {
    float x;
    float y;
    float z;

    /// @brief 乗算して自身へ反映する。
    inline Vector3& operator*=(float s)
    {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }

    /// @brief 減算して自身へ反映する。
    inline Vector3& operator-=(const Vector3& v)
    {
        x -= v.x;
        y -= v.y;
        z -= v.z;
        return *this;
    }

    /// @brief 加算して自身へ反映する。
    inline Vector3& operator+=(const Vector3& v)
    {
        x += v.x;
        y += v.y;
        z += v.z;
        return *this;
    }

    /// @brief 除算して自身へ反映する。
    inline Vector3& operator/=(float s)
    {
        x /= s;
        y /= s;
        z /= s;
        return *this;
    }
};

/// @brief 4成分の値を表す。色や同次座標などの用途に応じて成分を解釈する。
struct Vector4 {
    float x, y, z, w;

    /// @brief 加算して自身へ反映する。
    inline Vector4& operator+=(const Vector4& v)
    {
        x += v.x;
        y += v.y;
        z += v.z;
        w += v.w;
        return *this;
    }

    /// @brief 減算して自身へ反映する。
    inline Vector4& operator-=(const Vector4& v)
    {
        x -= v.x;
        y -= v.y;
        z -= v.z;
        w -= v.w;
        return *this;
    }

    /// @brief 乗算して自身へ反映する。
    inline Vector4& operator*=(float s)
    {
        x *= s;
        y *= s;
        z *= s;
        w *= s;
        return *this;
    }

    /// @brief 除算して自身へ反映する。
    inline Vector4& operator/=(float s)
    {
        x /= s;
        y /= s;
        z /= s;
        w /= s;
        return *this;
    }
};

/// @brief 色の明るさだけを k 倍にする（不透明度はそのまま）。
inline Vector4 ScaleRgb(const Vector4& color, float k)
{
    return {color.x * k, color.y * k, color.z * k, color.w};
}

/// @brief 色の不透明度だけを差し替える。
inline Vector4 WithAlpha(const Vector4& color, float alpha)
{
    return {color.x, color.y, color.z, alpha};
}

/// @brief 拡大率・回転・平行移動による3Dの姿勢を表す。
struct Transform {
    Vector3 scale;
    Vector3 rotate;
    Vector3 translate;
};

/// @brief 姿勢とワールド行列をまとめた配置データを表す。
struct Actor {
    Transform transform;
    float speed;
};

// 3x3の行列
/// @brief 3行3列の行列を表す。演算規約はCalculationの行列関数に従う。
struct Matrix3x3 {
    float m[3][3];
};

// 4x4の行列
/// @brief 4行4列の行列を表す。演算規約はCalculationの行列関数に従う。
struct Matrix4x4 {
    float m[4][4];
};

/// @brief 3Dの回転をクォータニオンで表す値型。
struct Quaternion {
    float x;
    float y;
    float z;
    float w;
};

/// @brief 座標軸。
enum AxisXYZ {
    kX,
    kY,
    kZ,
};

} // namespace myEngine
