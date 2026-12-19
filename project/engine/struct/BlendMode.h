#pragma once
#include <cstddef>

namespace myEngine {

/// @brief 描く色を、描画先の色とどう混ぜるか。
enum class BlendMode {
    None,   // 上書きする
    Normal, // 透明度で混ぜる
    Add,    // 足して光らせる
};

constexpr std::size_t kBlendModeCount = 3;

} // namespace myEngine
