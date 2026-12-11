#pragma once
#include <cstdint>

namespace expenemy {
/// @brief 燃えている状態。燃えている間は、決まった間隔で削られる。
class Burn {
public:
    /// @brief 火を付ける。燃えていれば、時間を延ばし強い方の威力にする。威力が0以下なら何もしない。
    void Ignite(float damagePerSecond, float seconds);
    /// @brief 時間を進め、削る量を返す。削る番でなければ0。
    uint32_t Advance(float deltaTime);

private:
    float remaining_ = 0.0f;
    float damagePerSecond_ = 0.0f;
    float nextTick_ = 0.0f;
};
} // namespace expenemy
