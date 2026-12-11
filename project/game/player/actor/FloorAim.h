#pragma once
// 傾いたカメラのとき、マウスの位置から床（XY平面）の狙いの点を求める計算。値だけを扱う。
#include "Calculation.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace flooraim {

/// @brief 値が有限かを返す。
inline bool Finite(float value)
{
    return std::isfinite(value);
}

/// @brief ベクトルの全成分が有限かを返す。
inline bool Finite(const myEngine::Vector2& v)
{
    return Finite(v.x) && Finite(v.y);
}

/// @brief ベクトルの全成分が有限かを返す。
inline bool Finite(const myEngine::Vector3& v)
{
    return Finite(v.x) && Finite(v.y) && Finite(v.z);
}

/// @brief 行列の全要素が有限かを返す。
inline bool Finite(const myEngine::Matrix4x4& m)
{
    for (const auto& row : m.m) {
        for (float value : row) {
            if (!Finite(value)) {
                return false;
            }
        }
    }
    return true;
}

// エンジンの逆行列（特異行列のガードなしで割り算する）を使う前に行列式を検証する。
// 消去法では可逆かどうかを確かめるだけで、逆行列自体はエンジンの数学関数で求める。
// 問い合わせに失敗した場合は、呼び出し側の直前の行列を保つ。
inline bool TryInverseViewProjection(const myEngine::Matrix4x4& matrix, myEngine::Matrix4x4& output)
{
    if (!Finite(matrix)) {
        return false;
    }
    double values[4][4]{};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            values[row][column] = matrix.m[row][column];
        }
    }
    double determinant = 1;
    for (int column = 0; column < 4; ++column) {
        int pivot = column;
        for (int row = column + 1; row < 4; ++row) {
            if (std::abs(values[row][column]) > std::abs(values[pivot][column])) {
                pivot = row;
            }
        }
        if (std::abs(values[pivot][column]) <= 1.0e-12) {
            return false;
        }
        if (pivot != column) {
            for (int index = 0; index < 4; ++index) {
                std::swap(values[column][index], values[pivot][index]);
            }
            determinant = -determinant;
        }
        const double diagonal = values[column][column];
        determinant *= diagonal;
        for (int row = column + 1; row < 4; ++row) {
            const double factor = values[row][column] / diagonal;
            for (int index = column + 1; index < 4; ++index) {
                values[row][index] -= factor * values[column][index];
            }
        }
    }
    if (!std::isfinite(determinant) || std::abs(determinant) <= 1.0e-12) {
        return false;
    }
    const auto candidate = myEngine::Inverse(matrix);
    if (!Finite(candidate)) {
        return false;
    }
    const auto identity = myEngine::Multiply(matrix, candidate);
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            if (!Finite(identity.m[row][column]) || std::abs(identity.m[row][column] - (row == column ? 1.0f : 0.0f)) > .02f) {
                return false;
            }
        }
    }
    output = candidate;
    return true;
}

// 実際の照準にはこちらを使う。描画に使ったのと同じfloatのVPから表示中の床を直接解く。
// floatの逆行列では、near 0.1/far 5000でカメラの平行移動が大きな項の差として保存され、
// 同次座標の評価をdoubleで行ってもサブピクセルの精度が失われる。このガード付きの
// 2x2の床への制限はその逆行列の丸めを避ける。myEngine::Inverseは引き続き完全な可逆性を検証する。
inline bool TryScreenToFloorFromViewProjection(const myEngine::Vector2& pixel, const myEngine::Vector2& viewport,
                                               const myEngine::Matrix4x4& viewProjection, float floorZ, myEngine::Vector3& output)
{
    if (!Finite(pixel) || !Finite(viewport) || viewport.x <= 0 || viewport.y <= 0 || !Finite(floorZ)) {
        return false;
    }
    myEngine::Matrix4x4 checkedInverse;
    if (!TryInverseViewProjection(viewProjection, checkedInverse)) {
        return false;
    }
    const double x = 2.0 * pixel.x / viewport.x - 1.0, y = 1.0 - 2.0 * pixel.y / viewport.y;
    const double a = viewProjection.m[0][0] - x * viewProjection.m[0][3];
    const double b = viewProjection.m[1][0] - x * viewProjection.m[1][3];
    const double c = viewProjection.m[0][1] - y * viewProjection.m[0][3];
    const double d = viewProjection.m[1][1] - y * viewProjection.m[1][3];
    const double constantW = double(floorZ) * viewProjection.m[2][3] + viewProjection.m[3][3];
    const double first = x * constantW - double(floorZ) * viewProjection.m[2][0] - viewProjection.m[3][0];
    const double second = y * constantW - double(floorZ) * viewProjection.m[2][1] - viewProjection.m[3][1];
    const double determinant = a * d - b * c;
    const double norm = (std::max)({std::abs(a), std::abs(b), std::abs(c), std::abs(d)});
    if (!std::isfinite(determinant) || norm <= 1.0e-12 || std::abs(determinant) <= norm * norm * 1.0e-12) {
        return false;
    }
    const myEngine::Vector3 candidate{float((first * d - b * second) / determinant), float((a * second - first * c) / determinant), floorZ};
    if (!Finite(candidate)) {
        return false;
    }
    const double clipW = double(candidate.x) * viewProjection.m[0][3] + double(candidate.y) * viewProjection.m[1][3] + constantW;
    const double clipZ = double(candidate.x) * viewProjection.m[0][2] + double(candidate.y) * viewProjection.m[1][2] +
                         double(floorZ) * viewProjection.m[2][2] + viewProjection.m[3][2];
    if (!std::isfinite(clipW) || !std::isfinite(clipZ) || clipW <= 1.0e-8) {
        return false;
    }
    const double depth = clipZ / clipW;
    if (!std::isfinite(depth) || depth < 0 || depth > 1) {
        return false;
    }
    output = candidate;
    return true;
}

/// @brief ウィンドウのクライアント座標をビューポート座標へ変換する。
inline bool TryClientToViewport(const myEngine::Vector2& clientPixel, const myEngine::Vector2& clientSize,
                                const myEngine::Vector2& viewportSize, myEngine::Vector2& output)
{
    if (!Finite(clientPixel) || !Finite(clientSize) || !Finite(viewportSize) || clientSize.x <= 0 || clientSize.y <= 0 ||
        viewportSize.x <= 0 || viewportSize.y <= 0) {
        return false;
    }
    const myEngine::Vector2 candidate{clientPixel.x * viewportSize.x / clientSize.x, clientPixel.y * viewportSize.y / clientSize.y};
    if (!Finite(candidate)) {
        return false;
    }
    output = candidate;
    return true;
}

} // namespace flooraim
