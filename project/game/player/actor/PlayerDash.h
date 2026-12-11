#pragma once
#include "MathTypes.h"
#include <cstdint>
#include <vector>

class Collider;

/// @brief 自機のダッシュ。続く時間と使えるまでの時間、ダッシュ中に敵へ体当たりした相手を持つ。
class PlayerDash {
public:
    /// @brief ダッシュの体当たりの結果。
    enum class Impact {
        None,       ///< 体当たりにならない
        AlreadyHit, ///< このダッシュで、もう当てた相手
        Hit,        ///< 今当てた
    };

    /// @brief 始める前の速さ（60FPS基準の1フレームあたり）。
    static constexpr float kSpeed = 0.3f;

    void Update(float deltaTime);
    /// @brief 始める。体当たりした相手は忘れる。
    void Start();
    void Reset();

    bool IsDashing() const
    {
        return dashing_;
    }

    bool CanStart() const
    {
        return cooldown_ <= 0.0f;
    }

    /// @brief ダッシュの始めに触れた敵へ、damage と押し返しを与える。position と velocity は自機の今の値。
    Impact TryImpact(Collider* target, const myEngine::Vector3& position, const myEngine::Vector3& velocity, uint32_t damage);

private:
    bool dashing_ = false;
    float remaining_ = 0.0f;
    float cooldown_ = 0.0f;
    std::vector<uint64_t> hitTargets_;
};
