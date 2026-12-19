#pragma once
#include "BloomConstantBuffer.h"
#include "BloomPyramid.h"
#include "PostEffect.h"
#include "PostEffectCamera.h"
#include "PostEffectOptions.h"
#include "PostEffectPasses.h"
#include "SceneTargets.h"
#include "ScreenEffectComposer.h"

namespace myEngine {

/// @brief 場面を描いた画像に、ブルーム・反射・残光などの画面効果を順にかけ、1枚に合成する。
/// 設定は PostEffectOptions、一時的な演出は ScreenEffectComposer、カメラの行列は PostEffectCamera が持つ。
class Bloom {
public:
    /// @brief 使用する資源と初期状態を用意する。呼び出し側で渡した利用先は、その利用期間中有効に保つ。
    void Initialize(DirectXCommon* dxCommon, SrvManager* srvManager, RtvManager* rtvManager);
    /// @brief 編集画面を描き、今のフレームの設定を決める。
    /// @param frameSettings 現在のシーンが求める水面・アリーナ表示・ブルーム比較の設定と経過時間。
    void Update(const BloomFrameSettings& frameSettings);
    /// @brief 1. 場面を描く先を用意する。
    void PreDraw();
    /// @brief 2. 場面を描いた後に、画面効果をかけて合成する。
    void PostDraw();
    /// @brief 3D合成とUIを重ねた中間画像を、ブラウン管処理つきでバックバッファへ写す。UI描画の後に呼ぶ。
    void PresentToBackBuffer();

    void SetGrayscaleEnabled(bool enabled);
    /// @brief ガウシアン上書き設定を設定する。
    void SetGaussianOverride(float intensity);
    /// @brief Transientパルスを設定する。
    void SetTransientPulse(float bloomBoost, float chromAbAmount, const Vector2& center, float radius, float width, float strength);
    /// @brief 画面演出状態を設定する。
    void SetScreenEffectState(const ScreenEffectState& state);
    // シーンの既定値では無効。カメラや設定を渡すのはDeveloper Showcaseだけ。
    void SetDeveloperShowcaseState(const DeveloperShowcaseState& state);

    /// @brief 最後に合成で使った値を返す。
    const BloomParam& GetLastCompositeParams() const
    {
        return lastCompositeParams_;
    }

private:
    /// @brief 画面効果をかける途中の画像。
    struct FrameImages {
        D3D12_GPU_DESCRIPTOR_HANDLE scene{};
        uint32_t sceneSrvIndex = 0;
        D3D12_GPU_DESCRIPTOR_HANDLE bloom{};
        D3D12_GPU_DESCRIPTOR_HANDLE bloomSource{};
        D3D12_GPU_DESCRIPTOR_HANDLE occlusion{};
        D3D12_GPU_DESCRIPTOR_HANDLE reflection{};

        void SetScene(RenderTexture& texture)
        {
            scene = texture.GetGPUHandle();
            sceneSrvIndex = texture.GetSrvIndex();
        }
    };

    /// @brief 今の設定から、このフレームを描く値を作る。比べる表示の上書きは、ここで作った値だけに効く。
    BloomParam MakeFrameParam() const;
    /// @brief 見本の表示の値にする。
    void ApplyShowcase(BloomParam& param) const;
    /// @brief 前のフレームの画像と行列を使わない表示か。
    bool IsHistorySuppressed() const;
    void RenderRandom(const BloomParam& param, FrameImages& images);
    void RenderMotionVector(const BloomParam& param);
    /// @brief 前のフレームと重ねて、輪郭のちらつきを抑える。
    void RenderTemporal(BloomParam& param, FrameImages& images);
    /// @brief 前のフレームの光を、少し残して重ねる。
    void RenderPhosphor(const BloomParam& param, FrameImages& images);
    void RenderOcclusion(const BloomParam& param, FrameImages& images);
    void RenderReflection(const BloomParam& param, FrameImages& images);
    void RenderBloom(const BloomParam& param, FrameImages& images);
    void Composite(const BloomParam& param, const FrameImages& images);

    /// @brief 演出を重ね直し、シェーダーへ渡す値を更新する。
    void Recompose();
    /// @brief 前のフレームの履歴（時間方向の合成に使う）を捨てる。
    void ResetTemporalHistory();

    DirectXCommon* dxCommon_ = nullptr;
    SrvManager* srvManager_ = nullptr;

    PostEffectOptions options_;
    BloomParam param_{};
    BloomParam lastCompositeParams_{};
    ScreenEffectComposer composer_;
    PostEffectCamera camera_;
    DeveloperShowcaseState showcase_{};
    float timer_ = 0.0f;

    BloomConstantBuffer constants_;
    PostEffect postEffect_;
    BloomPyramid pyramid_;

    SceneTargets scene_;
    RenderTexture random_;
    RenderTexture motionVector_;
    HistoryBuffer temporal_;
    HistoryBuffer phosphor_;
    DenoisedPass occlusion_;
    DenoisedPass reflection_;
    HalfSizeBlur blur_;
    RenderTexture present_;
    bool presentTargetActive_ = false;
};

} // namespace myEngine
