#pragma once
#include "Sprite.h"
#include "Struct.h"
#include <array>
#include <memory>

/// @brief 画面の切り替えの演出（フェードイン・フェードアウト）の進行と描画を管理する。
/// @details ブラウン管のテレビの電源を切る・入れる動きにする。
/// 切るとき（FadeOut）：画面が上下から押しつぶされて光る横線になり、横線が縮んで点になって消える。
/// 入れるとき（FadeIn）：その逆で、点が横線に伸び、上下に開いて画面が出る。
class Fade {
public:
    /// @brief フェードの状態。
    enum class Status {
        None,    // フェードなし
        FadeIn,  // フェードイン中
        FadeOut, // フェードアウト中
    };

    /// @brief 使用する資源と初期状態を用意する。
    void Initialize();
    /// @brief 進みを1回分進め、板の位置と色を決める。
    void Update();
    /// @brief 今の状態を描く。描画の最後（ほかの絵の上）で呼ぶ。
    void Draw();

    /// @brief フェードを始める。duration は秒。
    void Start(Status status, float duration);
    /// @brief フェードを止める（何も描かない）。
    void Stop();
    /// @brief 終わったか。
    bool IsFinished() const;

private:
    /// @brief 電源を切る動きの進み（0 で画面のまま、1 で真っ黒）。フェードインは逆向きに進める。
    float OffProgress() const;
    /// @brief 進み u から、各板の位置・大きさ・色を決める。
    void Layout(float u);

    /// @brief 板の種類。黒い板（全面・上・下）と、光る板（画面の明るさ・横線の光2枚・横線の芯）。
    enum Layer : size_t {
        kBlack,
        kTop,
        kBottom,
        kBand,
        kGlowWide,
        kGlowNear,
        kCore,
        kLayerCount
    };

    std::array<std::unique_ptr<myEngine::Sprite>, kLayerCount> sprites_;
    std::array<bool, kLayerCount> visible_{};

    Status status_ = Status::None;
    // フェードの持続時間と、経過時間。
    float duration_ = 0.0f;
    float counter_ = 0.0f;
};
