#pragma once
#include "Struct.h"
#include "game/run/TankEnemyCatalog.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <system_error>
#include <Windows.h>
#include <iomanip>
#include <sstream>
#include <string>

namespace gameplay::survivorrun {
// SurvivorRunController の実装を分けたファイル（SurvivorRun*.cpp）で共有する定数。

/// @brief 自動確認と遊んだ記録の出力先。
inline constexpr const char* kAutoTestDirectory = "generated/tank_survivor";
/// @brief 機体の遊び方のセーブ（解放・前に選んだ機体）。
inline constexpr const char* kHeroSavePath = "save/survivor_heroes.json";
/// @brief 無限の場（計画書 p7）の設定。
inline constexpr const char* kEndlessConfigPath = "resources/configs/survivor_endless.json";

/// @brief ゲームが読み書きする設定ファイル。MYENGINE_SURVIVOR_CONFIG があればそれ（自動確認で別の設定を使うとき）、無ければ無限の場の設定。
inline std::string ConfigPath()
{
    char path[260]{};
    if (GetEnvironmentVariableA("MYENGINE_SURVIVOR_CONFIG", path, sizeof(path)) > 0) {
        return path;
    }
    return kEndlessConfigPath;
}
inline constexpr const char* kContentPath = tankcontent::kCatalogPath;
// 格子 45×30 全体を外壁で囲んだ部屋（約90×60）。画面の約2×2.4倍の広さ。
inline constexpr const char* kArenaMap = "resources/maps/survivor_arena.csv";
inline const myEngine::Vector3 kPlayerStart{44.0f, 28.0f, 0.0f};
// 外壁の内側で、敵を置いてよい範囲（ワールド座標）。
inline constexpr float kSpawnMinX = 3.0f, kSpawnMaxX = 85.0f, kSpawnMinY = 3.0f, kSpawnMaxY = 55.0f;
/// @brief 敵を湧かせる所のまわりに、壁が無いことを確かめる半径。
inline constexpr float kSpawnClearance = 1.2f;

/// @brief 敵を湧かせてよい範囲の中へ寄せる。
inline myEngine::Vector3 ClampToSpawnArea(const myEngine::Vector3& position)
{
    return {(std::clamp)(position.x, kSpawnMinX, kSpawnMaxX), (std::clamp)(position.y, kSpawnMinY, kSpawnMaxY), position.z};
}
// 出口の候補。辺の中ほどの柱の外側（壁際）に置く。
inline const std::array<myEngine::Vector3, 4> kExitCandidates{
    {{44.0f, 52.0f, 0.0f}, {44.0f, 5.0f, 0.0f}, {6.0f, 28.0f, 0.0f}, {82.0f, 28.0f, 0.0f}}};

/// @brief 秒を「分:秒」の文字にする。
inline std::string Clock(float seconds)
{
    const int total = (std::max)(0, static_cast<int>(seconds));
    std::ostringstream text;
    text << total / 60 << ":" << std::setw(2) << std::setfill('0') << total % 60;
    return text.str();
}
} // namespace gameplay::survivorrun
