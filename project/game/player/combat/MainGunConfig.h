#pragma once
#include "Struct.h"
#include <string>
#include <vector>

/// @brief 砲身の形。
enum class BarrelShape {
    Box,
    Heavy, // 太く、少し長い（榴弾砲）
};

/// @brief 車体の外形。
enum class TankBodyShape {
    Circle, // 武器を入れる前の初期の形
    Box,
    Pentagon,
};

/// @brief 砲身1本の位置・向き・大きさ。座標は、向いている方がX・横がYの自機基準。
struct GunBarrelConfig {
    BarrelShape shape = BarrelShape::Box;
    myEngine::Vector3 offset{0.72f, 0.0f, 0.0f};
    myEngine::Vector3 scale{1.25f, 0.24f, 0.24f};
    float angleDeg = 0.0f;
    /// @brief 砲身の付け根から銃口までの長さ。
    float muzzleForward = 0.95f;
};

/// @brief 主砲の砲塔と撃ち方。形態と武器の数値から作る（survivor::BuildMainGun）。倍率は自機の基礎の性能に掛ける。
struct MainGunConfig {
    std::string name = "基本砲";
    float reloadScale = 1.0f;
    float bulletSpeedScale = 1.0f;
    float bulletDamageScale = 1.0f;
    /// @brief 弾のばらつき（度）と、それを乱数で散らすか。
    float spreadAngleDeg = 10.0f;
    bool randomSpread = true;
    /// @brief 砲身を1本ずつ交互に撃つか。偽なら全部の砲身から同時に撃つ。
    bool alternateBarrels = false;
    /// @brief 右クリックのため撃ちを持つか。
    bool railCharge = false;
    TankBodyShape bodyShape = TankBodyShape::Circle;
    std::vector<GunBarrelConfig> barrels{GunBarrelConfig{}};
};
