#pragma once
#include "PostEffectOptions.h"

namespace myEngine {

/// @brief 編集画面に出す、前のフレームと重ねる処理の今の様子。
struct PostEffectTemporalStatus {
    Vector2 jitter{};
    float matrixDelta = 0.0f;
    bool hasHistory = false;
};

/// @brief 画面効果の編集画面（ImGui）を描き、触った値を param と options へ書く。
/// @return 前のフレームの履歴を捨てるべきなら true。
bool DrawPostEffectPanel(BloomParam& param, PostEffectOptions& options, const PostEffectTemporalStatus& temporal);

} // namespace myEngine
