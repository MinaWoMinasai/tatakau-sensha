#pragma once
#include "DirectXCommon.h"
#include "Camera.h"
#include "DebugCamera.h"
#include "SrvManager.h"
#include "ShadowMap.h"
#include <algorithm>

namespace myEngine {

/// @brief 3Dオブジェクトの描画で共有するカメラ・パイプライン・ライトを管理する。
class Object3dCommon {
public:
    // シングルトン
    static Object3dCommon* GetInstance();

    // 初期化
    void Initialize(DirectXCommon* dxCommon, SrvManager* srvManager, ShadowMap* shadowMap);

    /// @brief 現在の状態を1回分進める。初期化後、描画に必要な状態を更新するために呼ぶ。
    void Update();

    // 共通描画設定
    void PreDraw(BlendMode blendMode);

    /// @brief DirectXの共通基盤を返す。
    DirectXCommon* GetDxCommon()
    {
        return dxCommon_;
    }

    /// @brief 既定値カメラを設定する。
    void SetDefaultCamera(Camera* camera)
    {
        defaultCamera_ = camera;
    }

    /// @brief 既定値カメラを返す。
    Camera* GetDefaultCamera()
    {
        return defaultCamera_;
    }

    /// @brief 既定のデバッグカメラを設定する。
    void SetDebugDefaultCamera(DebugCamera* debugCamera)
    {
        debugDefaultCamera_ = debugCamera;
    }

    /// @brief デバッグカメラを返す。
    DebugCamera* GetDebugCamera()
    {
        return debugDefaultCamera_;
    }

    /// @brief デバッグカメラを使っているかを返す。
    bool GetIsDebugCamera() const
    {
        return isDebugCamera_;
    }

    /// @brief デバッグカメラを使うかを設定する。
    void SetIsDebugCamera(bool isDebugCamera)
    {
        isDebugCamera_ = isDebugCamera;
    }

    /// @brief 開発用の窓（light）を出すかを設定する。
    void SetDebugUiEnabled(bool enabled)
    {
        debugUiEnabled_ = enabled;
    }

    /// @brief ライト視点射影を返す。
    const Matrix4x4& GetLightViewProjection() const
    {
        return lightViewProjection_;
    }

    /// @brief SRV管理を返す。
    SrvManager* GetSrvManager()
    {
        return srvManager_;
    }

    /// @brief 影マップを返す。
    ShadowMap* GetShadowMap()
    {
        return shadowMap_;
    }

    /// @brief 平行光源の向きを返す。
    const Vector3& GetLightDir() const
    {
        return lightDir_;
    }

private:
    DirectXCommon* dxCommon_ = nullptr;

    Camera* defaultCamera_ = nullptr;
    DebugCamera* debugDefaultCamera_ = nullptr;

    bool isDebugCamera_ = false;
    bool debugUiEnabled_ = true;
    Matrix4x4 lightViewProjection_;
    SrvManager* srvManager_ = nullptr;
    ShadowMap* shadowMap_ = nullptr;

    BlendMode blendMode_;

    Vector3 lightDir_;
    Vector3 shadowFocus_ = {0.0f, 0.0f, 0.0f};
    float shadowRange_ = 500.0f;
};

} // namespace myEngine
