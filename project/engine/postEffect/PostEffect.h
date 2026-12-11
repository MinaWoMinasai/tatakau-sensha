#pragma once
#include "DirectXCommon.h"
#include "BloomConstantBuffer.h"
#include <initializer_list>

namespace myEngine {

/// @brief 全画面描画で使用するパイプラインの共通操作を提供する。
class PostEffect {
public:
    /// @brief 使用する資源と初期状態を用意する。呼び出し側で渡した利用先は、その利用期間中有効に保つ。
    void Initialize(DirectXCommon* dxCommon, BloomConstantBuffer* bloomCB);
    /// @brief 1枚の画像を読んで、全画面に描く。描画先と対応するパイプラインの準備後に呼ぶ。
    void Draw(PipelineId pipeline, D3D12_GPU_DESCRIPTOR_HANDLE sourceSRV);
    /// @brief ブルームの明るい部分を抽出して描画する。
    void DrawBloomExtract(D3D12_GPU_DESCRIPTOR_HANDLE sceneSRV, D3D12_GPU_DESCRIPTOR_HANDLE materialSRV);
    /// @brief 合成を描画する。
    void DrawComposite(D3D12_GPU_DESCRIPTOR_HANDLE sceneSRV, D3D12_GPU_DESCRIPTOR_HANDLE bloomSRV, D3D12_GPU_DESCRIPTOR_HANDLE depthSRV,
                       D3D12_GPU_DESCRIPTOR_HANDLE normalSRV, D3D12_GPU_DESCRIPTOR_HANDLE ssrSRV, D3D12_GPU_DESCRIPTOR_HANDLE materialSRV,
                       D3D12_GPU_DESCRIPTOR_HANDLE ssaoSRV, D3D12_GPU_DESCRIPTOR_HANDLE motionVectorSRV);
    /// @brief 動きベクトル解決を描画する。
    void DrawMotionVectorResolve(D3D12_GPU_DESCRIPTOR_HANDLE depthSRV);
    /// @brief 時間方向解決を描画する。
    void DrawTemporalResolve(D3D12_GPU_DESCRIPTOR_HANDLE currentSceneSRV, D3D12_GPU_DESCRIPTOR_HANDLE historySceneSRV,
                             D3D12_GPU_DESCRIPTOR_HANDLE depthSRV, D3D12_GPU_DESCRIPTOR_HANDLE normalSRV,
                             D3D12_GPU_DESCRIPTOR_HANDLE materialSRV, D3D12_GPU_DESCRIPTOR_HANDLE motionVectorSRV);
    /// @brief 発光の残光（ブラウン管の焼き付き）を前フレームから再投影して重ねる。
    void DrawPhosphorPersistence(D3D12_GPU_DESCRIPTOR_HANDLE currentSceneSRV, D3D12_GPU_DESCRIPTOR_HANDLE historySRV,
                                 D3D12_GPU_DESCRIPTOR_HANDLE motionVectorSRV);
    /// @brief 中間提示画像（3D＋UI）へブラウン管の歪み・枠・走査線をかけて描く。
    void DrawCrtPresent(D3D12_GPU_DESCRIPTOR_HANDLE presentSRV);
    /// @brief SSAO解決を描画する。
    void DrawSSAOResolve(D3D12_GPU_DESCRIPTOR_HANDLE depthSRV, D3D12_GPU_DESCRIPTOR_HANDLE normalSRV,
                         D3D12_GPU_DESCRIPTOR_HANDLE materialSRV);
    /// @brief SSAODenoiseを描画する。
    void DrawSSAODenoise(D3D12_GPU_DESCRIPTOR_HANDLE ssaoSRV, D3D12_GPU_DESCRIPTOR_HANDLE depthSRV, D3D12_GPU_DESCRIPTOR_HANDLE normalSRV,
                         D3D12_GPU_DESCRIPTOR_HANDLE materialSRV);
    /// @brief SSR解決を描画する。
    void DrawSSRResolve(D3D12_GPU_DESCRIPTOR_HANDLE sceneSRV, D3D12_GPU_DESCRIPTOR_HANDLE depthSRV, D3D12_GPU_DESCRIPTOR_HANDLE normalSRV,
                        D3D12_GPU_DESCRIPTOR_HANDLE materialSRV);
    /// @brief SSRDenoiseを描画する。
    void DrawSSRDenoise(D3D12_GPU_DESCRIPTOR_HANDLE ssrSRV, D3D12_GPU_DESCRIPTOR_HANDLE depthSRV, D3D12_GPU_DESCRIPTOR_HANDLE normalSRV,
                        D3D12_GPU_DESCRIPTOR_HANDLE materialSRV);
    /// @brief オブジェクト合成を描画する。
    void DrawObjectComposite(D3D12_GPU_DESCRIPTOR_HANDLE objectSRV, D3D12_GPU_DESCRIPTOR_HANDLE bloomSRV, bool outputToHdr = true);
    /// @brief オブジェクト輪郭追加を描画する。
    void DrawObjectOutlineAdd(D3D12_GPU_DESCRIPTOR_HANDLE objectSRV, D3D12_GPU_DESCRIPTOR_HANDLE bloomSRV, bool outputToHdr = true);
    /// @brief オブジェクトブルーム追加を描画する。
    void DrawObjectBloomAdd(D3D12_GPU_DESCRIPTOR_HANDLE bloomSRV, bool outputToHdr = true);

private:
    /// @brief シェーダーが読む画像の入れ場所。値はルートパラメーターの番号。
    enum class Slot : UINT {
        Source = 1,       // 主に加工する画像
        Second = 2,       // ブルーム・前のフレームなど、重ねる画像
        Depth = 3,        // 深度
        Normal = 4,       // 法線
        Reflection = 5,   // 画面内の反射
        Material = 6,     // マテリアル
        Occlusion = 7,    // 環境遮蔽
        MotionVector = 8, // 動きベクトル
    };

    /// @brief 入れ場所と、そこへ入れる画像の組。
    struct Input {
        Slot slot;
        D3D12_GPU_DESCRIPTOR_HANDLE srv;
    };

    /// @brief 全画面に描く。使わない入れ場所には sourceSRV を入れておく。
    void Draw(PipelineId pipeline, D3D12_GPU_DESCRIPTOR_HANDLE sourceSRV, std::initializer_list<Input> inputs);

    DirectXCommon* dxCommon_ = nullptr;
    BloomConstantBuffer* bloomCB_ = nullptr;
};

} // namespace myEngine
