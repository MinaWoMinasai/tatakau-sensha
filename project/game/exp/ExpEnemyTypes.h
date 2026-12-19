#pragma once
#include "ExpEnemyMagazineCycle.h"
#include "MathTypes.h"
#include <cstdint>
#include <optional>
#include <string_view>

enum class ExpEnemyType;

/// @brief 種類ごとの、見た目・体力・経験値の既定値。
struct ExpEnemyTypeParams {
    /// 配置データで使う名前。
    const char* name;
    const char* model;
    myEngine::Vector4 color;
    int hp;
    uint32_t expValue;
    myEngine::Vector3 scale{1.0f, 1.0f, 1.0f};
};

/// @brief 弾倉で撃つ敵戦車の、種類ごとの距離・動き・撃ち方。長さはワールド単位、速さは1秒あたり。
struct ExpEnemyGunRole {
    ExpEnemyMagazineCycle::Timing timing{};
    /// 自機から離れて保とうとする距離。
    float preferredDistance;
    float moveSpeed;
    /// 好みの距離で横へ回るときの、速さの倍率。
    float strafeScale;
    /// 狙っている間の、速さの倍率。
    float trackingMobility;
    /// 撃ち始める距離。
    float range;
    /// 予告の線の長さ。
    float telegraphLength;
    /// 短いダッシュをするか。
    bool canDash;
    float bulletSpeedScale;
    int bulletCount;
    float spreadAngleDeg;
    float bulletHp;
};

/// @brief 種類の既定値を返す。
const ExpEnemyTypeParams& GetExpEnemyTypeParams(ExpEnemyType type);

/// @brief 配置データの名前から種類を探す。無ければ空。
std::optional<ExpEnemyType> FindExpEnemyType(std::string_view name);

/// @brief 撃ち方の表を返す。専用の行が無い種類には、標準の戦車の行を返す。
const ExpEnemyGunRole& GetExpEnemyGunRole(ExpEnemyType type);
