#pragma once
#include "game/session/GameWorld.h"
#include <string>

namespace gameplay {
/// @brief タイトルの後ろで動かす見本の始め・時計・画面の写真を担当する。戦車の動きは SurvivorRunController が決める。
class TitleDemoController {
public:
    explicit TitleDemoController(GameWorld& world) : world_(world) {}

    /// @brief タイトルデモを有効にする。
    void EnableTitleDemo();

    /// @brief タイトルデモであるか判定する。
    bool IsTitleDemo() const;

    /// @brief タイトルデモの画面を、指定した名前でPNGに保存するよう予約する。
    void RequestTitleDemoCapture(const std::string& name);

    /// @brief タイトルデモの画面を、保存用にコピーする。
    void CopyTitleDemoCapture();

    /// @brief 予約していたタイトルデモの画面を、PNGに書き出す。
    void FlushTitleDemoCapture();

    /// @brief タイトルデモを初期化する（自機は倒れない）。
    void InitializeTitleDemo();

    /// @brief タイトルデモの時計を進める。
    /// @param dt この処理で進める経過時間（秒）。
    void UpdateTitleDemo(float dt);

private:
    GameWorld& world_;
};
} // namespace gameplay
