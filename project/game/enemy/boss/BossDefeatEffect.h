#pragma once
#include "MathTypes.h"

namespace myEngine {
class Object3d;
}

namespace boss {
/// @brief ボスが倒れた後の演出。粒を出し、体を一瞬ふくらませて光らせ、決まった時間で終わる。
class DefeatEffect {
public:
    void Start(const myEngine::Vector3& position);
    void Stop();
    void Update(float deltaTime);
    /// @brief 演出中の体を描く。object の変換・色・照明は元に戻す。
    void Draw(myEngine::Object3d& object, const myEngine::Transform& transform) const;

private:
    bool playing_ = false;
    float effectTimer_ = 0.0f;
    float chargeTimer_ = 0.0f;
};
} // namespace boss
