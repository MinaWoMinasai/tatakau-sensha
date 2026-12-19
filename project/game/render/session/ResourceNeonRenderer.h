#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief ResourceNeonRendererの処理を担当し、同じプレイの共有状態を借用する。
class ResourceNeonRenderer {
public:
    explicit ResourceNeonRenderer(GameWorld& world) : world_(world) {}

    /// @brief 経験値敵ネオン塗りつぶしモデルを描画する。
    void DrawExpEnemyNeonFillModels();

    /// @brief 経験値敵ネオン深度線を描画する。
    void DrawExpEnemyNeonDepthLines();

    /// @brief 経験値敵のネオンの図形を描画待ちに積む。
    void QueueExpEnemyNeonShapes(const myEngine::Vector3& cameraRight, const myEngine::Vector3& cameraUp,
                                 const myEngine::Vector3& cameraForward);

    /// @brief 床のどこを見ているか（画面の外の物を省くときの中心）。
    myEngine::Vector3 GetFloorVisibilityCenter() const;
    /// @brief 画面に入りそうな近さか。margin は余裕、extent は物の半分の大きさ（横・縦）。
    bool IsNearCamera2D(const myEngine::Vector3& worldPos, float margin = 0.0f, const myEngine::Vector2& extent = {}) const;

private:
    /// @brief 形ごとの、線で描くときの半径（画面の外かどうかを調べるのにも使う）。
    float NeonShapeRadius(ExpEnemyType type) const;
    GameWorld& world_;
};
} // namespace gameplay
