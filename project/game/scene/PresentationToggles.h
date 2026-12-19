#pragma once
#include <cstdint>

/// @brief シーンをまたいで保つ、遊ぶ人が切り替える表示の設定（Release でも使う）。変数は隠し、決まった関数からだけ変える。
class PresentationToggles {
public:
    /// @brief 真なら、画面全体と物ごとのブルームをすべて切る（F12）。
    static bool IsBloomOff()
    {
        return bloomOff_;
    }
    /// @brief 切り替えた回数。ゲーム中の画面がこれの変化を見て、切り替えたことを短く表示する。
    static uint32_t GetBloomSerial()
    {
        return bloomSerial_;
    }
    /// @brief ブルームのオンとオフを切り替える。
    static void ToggleBloom()
    {
        bloomOff_ = !bloomOff_;
        ++bloomSerial_;
    }
    /// @brief ブルームを切る。切り替えた回数には数えない（画面に知らせを出さない）。
    static void TurnBloomOff()
    {
        bloomOff_ = true;
    }

private:
    static inline bool bloomOff_ = false;
    static inline uint32_t bloomSerial_ = 0;
};
