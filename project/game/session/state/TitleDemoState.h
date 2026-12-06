#pragma once
#include "game/session/GameplayTypes.h"

namespace gameplay {
/// @brief タイトルの後ろで動かす見本（無限の場を戦車が自動で戦う）の状態。
struct TitleDemoState {
    /// @brief このプレイがタイトルの見本か。
    bool titleDemo_ = false;
    /// @brief 見本を始めてからの秒。
    float titleDemoSeconds_ = 0.0f;
};
} // namespace gameplay
