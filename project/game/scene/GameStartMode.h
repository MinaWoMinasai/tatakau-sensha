#pragma once
#include <string>

namespace GameStartSession {

// 設定の「説明をもう一度」（計画書 p11 の R3）。
inline bool tutorialRequested = false;

// 機体を選ぶ画面で選んだ機体のキー（計画書 p16 の A3）。「もう一度」でも同じ機体で始める。空なら設定の start。
inline std::string heroKey;

/// @brief 次の出撃を、はじめての説明から始める。
inline void RequestTutorial()
{
    tutorialRequested = true;
}

/// @brief 説明の要求を一度だけ取り出す。
inline bool ConsumeTutorialRequest()
{
    const bool requested = tutorialRequested;
    tutorialRequested = false;
    return requested;
}

} // namespace GameStartSession
