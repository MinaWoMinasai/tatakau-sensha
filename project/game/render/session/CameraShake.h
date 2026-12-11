#pragma once
#include <algorithm>

namespace gameplay {
/// @brief カメラのゆれ。強さは、残り時間の割合の2乗で弱まる。終わると強さも0に戻す
/// （残すと、次に強い方を取るとき、前の強さでゆれてしまう）。
class CameraShake {
public:
    /// @brief この長さと強さで、ゆれを始め直す。
    void Start(float seconds, float power)
    {
        duration_ = timer_ = seconds;
        power_ = power;
    }

    /// @brief 始め直すが、今のゆれのほうが強ければ、その強さを残す。
    void StartAtLeast(float seconds, float power)
    {
        Start(seconds, (std::max)(power_, power));
    }

    /// @brief 前と同じ長さで、この強さで始め直す。
    void Restart(float power)
    {
        Start(duration_, power);
    }

    /// @brief 前と同じ長さで始め直す。今のゆれのほうが強ければ、その強さを残す。
    void Extend(float power)
    {
        StartAtLeast(duration_, power);
    }

    /// @brief 時間を進め、今の強さを返す。
    float Update(float dt)
    {
        if (timer_ <= 0.0f) {
            return 0.0f;
        }
        timer_ -= dt;
        const float power = GetPower();
        if (timer_ <= 0.0f) {
            power_ = 0.0f;
        }
        return power;
    }

    bool IsActive() const
    {
        return timer_ > 0.0f;
    }

    /// @brief 今の強さ（時間で弱まった分を含む）。
    float GetPower() const
    {
        const float left = duration_ > 0.0f ? (std::clamp)(timer_ / duration_, 0.0f, 1.0f) : 0.0f;
        return power_ * left * left;
    }

    /// @brief 始めたときの強さ。
    float GetPeakPower() const
    {
        return power_;
    }

    float GetRemainingSeconds() const
    {
        return timer_;
    }

private:
    float timer_ = 0.0f;
    float duration_ = 0.65f;
    float power_ = 0.0f;
};
} // namespace gameplay
