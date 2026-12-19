#pragma once
#include "MathTypes.h"
#include "NeonParticlePresentation.h"
#include <cstdint>
#include <string>
#include <nlohmann/json.hpp>

namespace myEngine {

// エミッター形状
enum class EmitterShape : uint32_t {
    Point = 0,
    Sphere = 1,
    Box = 2
};
// イージングタイプ
enum class EasingType : uint32_t {
    Linear = 0,
    EaseIn = 1,
    EaseOut = 2
};

// エフェクト設定構造体
/// @brief パーティクルの発生数・姿勢・速度・色・寿命を指定する。
struct ParticleEmitterConfig {
    Vector3 position = {0, 0, 0};
    float speedMin = 0.0f;
    float speedMax = 1.0f;
    float lifeTimeMin = 2.0f;
    float lifeTimeMax = 3.0f;
    Vector3 gravity = {0.0f, -0.08f, 0.0f};
    float startScale = 1.0f;
    float endScale = 0.0f;
    Vector3 startScaleMin = {1.0f, 1.0f, 1.0f};
    Vector3 startScaleMax = {1.0f, 1.0f, 1.0f};
    Vector3 endScaleMin = {0.0f, 0.0f, 0.0f};
    Vector3 endScaleMax = {0.0f, 0.0f, 0.0f};
    Vector4 startColor = {1, 1, 1, 1};
    Vector4 endColor = {1, 1, 1, 0};
    std::string modelPath = "plane.obj";
    EmitterShape emitterShape = EmitterShape::Point;
    Vector3 shapeSize = {1.0f, 1.0f, 1.0f};
    EasingType easingType = EasingType::Linear;
    bool isBillboard = false;
    bool alignToVelocity = false;
    // 発光する輪郭と、CPU/GPUで一致させた単一の寿命フェードを明示的に有効にする。
    bool neonRadiance = false;
    NeonParticleShape neonShape = NeonParticleShape::Triangle;

    /// @brief 保存する設定をJSON形式へ変換して返す。
    nlohmann::json ToJson() const;
    /// @brief JSONの値を対応する設定項目へ読み取る。省略時の扱いは各項目の既定値に従う。
    void FromJson(const nlohmann::json& j);
};

} // namespace myEngine
