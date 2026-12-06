#pragma once
#include "game/session/GameWorld.h"
#include <string>

namespace gameplay {
/// @brief 画面の写真（自動確認と手動の撮影）。描いた後のバックバッファを読み戻して PNG に書く。
/// @note 頼む（Request）→ 描いた後に写す（Copy）→ 次のフレームの初めに書き出す（Finish）の順に呼ぶ。
class RunCapture {
public:
    explicit RunCapture(GameWorld& world) : world_(world) {}

    /// @brief 次に描いた画面を name.png として撮るよう頼む（撮っている途中なら何もしない）。
    void Request(const std::string& name);
    /// @brief 描いた後のバックバッファを、読み戻しの領域へ写す。
    void Copy();
    /// @brief 写した画面を PNG に書き出す。
    void Finish();

private:
    GameWorld& world_;
};
} // namespace gameplay
