#pragma once
#include "game/session/GameplayTypes.h"

namespace gameplay {
/// @brief ValidationStateに属する資源と実行状態を保持する。
struct ValidationState {
    float neonTriangleDemoLineWidth_ = 0.16f;

    float neonTriangleDemoRotateSpeed_ = 0.75f;

    float neonTriangleDemoRotation_ = 0.0f;

    myEngine::Vector4 neonTriangleDemoColor_ = {0.15f, 0.95f, 1.0f, 1.0f};
};
} // namespace gameplay
