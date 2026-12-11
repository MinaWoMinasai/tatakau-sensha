#pragma once
#include "CpuParticleSimulation.h"
#include "GpuBufferTypes.h"
#include "GpuParticleSimulation.h"
#include "NeonParticleEffects.h"
#include "ParticleEditor.h"
#include "ParticleEffectLibrary.h"
#include "ParticleFactory.h"
#include <memory>
#include <string>
#include <vector>
#include <wrl.h>
#include <d3d12.h>

namespace myEngine {

class Camera;
class DebugCamera;
class DirectXCommon;
class Model;
class SrvManager;
struct Particle;

/// @brief 粒の窓口。設定の表・ネオンの演出・動かし方（CPU か GPU）をつなぎ、粒に共通のモデルと明かりで描く。
class ParticleManager {
public:
    /// @brief 共有インスタンスを返す。呼び出し側は取得したポインターをdeleteしない。
    static ParticleManager* GetInstance();

    /// @brief 描画に必要なリソースを作成する。
    void Initialize(DirectXCommon* dxCommon, SrvManager* srvManager);
    /// @brief 現在の状態を1回分進める。初期化後、描画に必要な状態を更新するために呼ぶ。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void Update(float deltaTime, Camera* camera, DebugCamera* debugCamera = nullptr);
    /// @brief 現在の状態を描画する。描画先と対応するパイプラインの準備後に呼ぶ。
    void Draw();

    /// @brief 名前の設定に従って粒を出す。
    void Emit(const std::string& effectName, const Vector3& position, uint32_t count);
    /// @brief 1粒を出す。
    void Emit(const myEngine::Particle& particle);
    /// @brief 命中演出を発生させる。
    void EmitHitEffect(const Vector3& position);
    /// @brief ネオン死亡演出を発生させる。
    /// @param shakeScale 強い光のときに起きるカメラのゆれの倍率（光と画面のゆがみはそのまま）。
    void EmitNeonDeathEffect(const Vector3& position, const Vector4& primaryColor, const Vector4& secondaryColor, float strength = 1.0f,
                             float shakeScale = 1.0f);
    /// @brief ネオン衝撃演出を発生させる。
    void EmitNeonImpactEffect(const Vector3& position, const Vector3& impactNormal, const Vector4& color, uint32_t count = 10);
    /// @brief ネオン移動演出を発生させる。
    void EmitNeonMovementEffect(const Vector3& position, const Vector3& movementDirection);
    /// @brief 画面パルスイベントの未処理分を取り出し、内部の保留分を消費済みにする。
    std::vector<ScreenPulseEvent> ConsumeScreenPulseEvents()
    {
        return neonEffects_.ConsumePulses();
    }
    /// @brief ネオン三角形イベントの未処理分を取り出し、内部の保留分を消費済みにする。
    std::vector<NeonTriangleEvent> ConsumeNeonTriangleEvents()
    {
        return neonEffects_.ConsumeTriangles();
    }
    /// @brief ネオン三角形演出方式を設定する。
    void SetNeonTriangleEffectMode(NeonTriangleEffectMode mode)
    {
        neonEffects_.SetMode(mode);
    }

    /// @brief 粒の設定の表を返す。
    ParticleEffectLibrary& GetLibrary()
    {
        return library_;
    }

    /// @brief ImGUI編集画面を描画する。
    void DrawImGuiEditor()
    {
        editor_.Draw(*this);
    }

    /// @brief CPU で動かしている粒の数を返す。
    uint32_t GetActiveCount() const
    {
        return cpu_.GetActiveCount();
    }

    /// @brief 描画可能粒子が存在するか判定する。
    bool HasDrawableParticles() const
    {
        return simulation_->HasDrawable();
    }

    /// @brief GPU で粒を動かすかを切り替える。出ていた粒は消える。
    void SetUseGpuUpdate(bool useGpuUpdate);

    /// @brief GPU で粒を動かしているか。
    bool IsUseGpuUpdate() const
    {
        return simulation_ == &gpu_;
    }

private:
    ParticleManager() = default;
    ~ParticleManager() = default;
    /// @brief 粒に共通の、四角形のモデルを作る。
    void CreateModel();
    /// @brief 粒に共通の、材質・明かり・カメラの定数を作る。
    void CreateConstants();

    DirectXCommon* dxCommon_ = nullptr;
    ParticleFactory factory_;
    ParticleEffectLibrary library_;
    NeonParticleEffects neonEffects_{factory_, library_};
    ParticleEditor editor_;

    CpuParticleSimulation cpu_{factory_};
    GpuParticleSimulation gpu_;
    ParticleSimulation* simulation_ = &gpu_;

    // 手続き的な輪郭は余白付きの四角形を自前で持つ。共有のOBJ素材は変更しない。
    std::unique_ptr<Model> model_;
    Microsoft::WRL::ComPtr<ID3D12Resource> materialResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> directionalLightResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> cameraResource_;
    CameraData* cameraData_ = nullptr;
};

} // namespace myEngine
