#pragma once
#include <nlohmann/json.hpp>
#include "MathTypes.h"

namespace gameplay::detail {

/// @brief {"x": .., "y": .., ...} の形を、向きや色として読む。names と members は同じ順で渡す。無い成分は fallback のまま。
template <class Vector, size_t Count>
Vector ReadJsonComponents(const nlohmann::json& json, const Vector& fallback, const char* const (&names)[Count],
                          float Vector::* const (&members)[Count])
{
    Vector value = fallback;
    if (!json.is_object()) {
        return value;
    }
    for (size_t i = 0; i < Count; ++i) {
        if (const auto found = json.find(names[i]); found != json.end() && found->is_number()) {
            value.*members[i] = found->template get<float>();
        }
    }
    return value;
}

/// @brief JSON から2成分の値を読む。
inline myEngine::Vector2 ReadJsonVector2(const nlohmann::json& json, const myEngine::Vector2& fallback)
{
    using V = myEngine::Vector2;
    return ReadJsonComponents<V, 2>(json, fallback, {"x", "y"}, {&V::x, &V::y});
}

/// @brief JSON から3成分の値を読む。
inline myEngine::Vector3 ReadJsonVector3(const nlohmann::json& json, const myEngine::Vector3& fallback)
{
    using V = myEngine::Vector3;
    return ReadJsonComponents<V, 3>(json, fallback, {"x", "y", "z"}, {&V::x, &V::y, &V::z});
}

/// @brief JSON から4成分の値（色など）を読む。
inline myEngine::Vector4 ReadJsonVector4(const nlohmann::json& json, const myEngine::Vector4& fallback)
{
    using V = myEngine::Vector4;
    return ReadJsonComponents<V, 4>(json, fallback, {"x", "y", "z", "w"}, {&V::x, &V::y, &V::z, &V::w});
}

/// @brief 2成分の値を JSON にする。
inline nlohmann::json WriteJsonVector2(const myEngine::Vector2& value)
{
    return {{"x", value.x}, {"y", value.y}};
}

/// @brief 3成分の値を JSON にする。
inline nlohmann::json WriteJsonVector3(const myEngine::Vector3& value)
{
    return {{"x", value.x}, {"y", value.y}, {"z", value.z}};
}

/// @brief 4成分の値を JSON にする。
inline nlohmann::json WriteJsonVector4(const myEngine::Vector4& value)
{
    return {{"x", value.x}, {"y", value.y}, {"z", value.z}, {"w", value.w}};
}

} // namespace gameplay::detail
