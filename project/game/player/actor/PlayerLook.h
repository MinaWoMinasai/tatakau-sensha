#pragma once
#include "MathTypes.h"
#include "Object3d.h"
#include "game/player/combat/MainGunConfig.h"
#include <memory>
#include <vector>

class PlayerWeapons;

/// @brief 自機の見た目。本体と砲塔のモデルの配置・色・点滅、走る粒、倒れる演出を持つ。
class PlayerLook {
public:
    /// @brief 本体のモデルを借りる。所有権は移らない。
    void Initialize(myEngine::Object3d* body);
    /// @brief 主砲の砲身の数だけ、砲塔のモデルを作り直す。
    void RebuildBarrels(const std::vector<GunBarrelConfig>& barrels);

    void PlaceBody(const myEngine::Transform& body);
    /// @brief 砲塔を、本体の位置と照準の向き direction に合わせて置く。反動のぶん後ろへ下げる。
    void PlaceBarrels(const myEngine::Transform& body, const myEngine::Vector3& direction, const PlayerWeapons& weapons);

    /// @brief 生きている自機を描く。無敵の間は点滅し、被弾の光 feedback（0〜1）でふくらむ。
    void Draw(const myEngine::Transform& body, float invincibleSeconds, float feedback);
    /// @brief 倒れた直後の、ふくらむ白い本体を描く。終わっていれば何もしない。
    void DrawDefeat(const myEngine::Transform& body);

    void StartDefeat(const myEngine::Vector3& position);
    void UpdateDefeat(float deltaTime);

    /// @brief 走っている間、決まった間隔で後ろに粒を出す。
    void UpdateTrail(bool running, const myEngine::Vector3& position, const myEngine::Vector3& velocity, float deltaTime);

private:
    /// @brief 1本の砲塔のモデルと配置。
    struct Barrel {
        std::unique_ptr<myEngine::Object3d> object;
        myEngine::Transform transform;
    };

    void ApplyColor(float alpha, float flash);

    myEngine::Object3d* body_ = nullptr;
    myEngine::Vector4 bodyColor_{1.0f, 1.0f, 1.0f, 1.0f};
    std::vector<Barrel> barrels_;
    float trailTimer_ = 0.0f;
    float defeatTimer_ = 0.0f;
};
