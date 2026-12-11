#pragma once
#include <string>
#include <utility>

/// @brief タイトルとゲームのシーンの間で、次の出撃の始め方を渡す。変数は隠し、決まった関数からだけ変える。
class GameStartSession {
public:
    /// @brief 次の出撃を、はじめての説明から始める。
    static void RequestTutorial()
    {
        tutorialRequested_ = true;
    }

    /// @brief 説明の要求を一度だけ取り出す。
    static bool ConsumeTutorialRequest()
    {
        return std::exchange(tutorialRequested_, false);
    }

    /// @brief 説明から始めるよう頼まれているか。
    static bool IsTutorialRequested()
    {
        return tutorialRequested_;
    }

    /// @brief 機体を選ぶ画面で選んだ機体のキー。「もう一度」でも同じ機体で始める。空なら設定の start で始める。
    static const std::string& GetHeroKey()
    {
        return heroKey_;
    }
    static void SetHeroKey(std::string key)
    {
        heroKey_ = std::move(key);
    }

private:
    static inline bool tutorialRequested_ = false;
    static inline std::string heroKey_;
};
