#pragma once
#include "MathTypes.h"

class Stage;

/// @brief 敵が地形を調べる計算。射線を切る、見えるか、回り道をさがす。
namespace expenemy {
/// @brief origin + direction * distance までのXY射線を、最初に触れる有効ブロックのAABBへ切り詰める。
/// @note directionが単位ベクトルならdistanceはワールド距離。Z軸の交差は検査しない。
myEngine::Vector3 ClipRay(const Stage& stage, const myEngine::Vector3& origin, const myEngine::Vector3& direction, float distance);

/// @brief origin から target が見えるか。線分と交わるブロックの中心が target より近ければ、遮られているとみなす。
bool HasLineOfSight(const Stage& stage, const myEngine::Vector3& origin, const myEngine::Vector3& target);

/// @brief 障害物を体の幅 clearance だけ広げた2単位の格子で、次に通るセルの位置を返す。経路がなければ from。
myEngine::Vector3 FindWaypoint(const Stage& stage, const myEngine::Vector3& from, const myEngine::Vector3& target, float clearance);
} // namespace expenemy
