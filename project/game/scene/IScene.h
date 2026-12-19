#pragma once
#include <functional>
#include <string>
#include <string_view>
#include "FixedTimestep.h"
#include "Struct.h"
#include "PostEffectSettings.h"

namespace myEngine {
class Camera;
class DirectXCommon;
} // namespace myEngine

/// @brief 初期化・更新・描画と画面効果の共通契約を定義する。
class IScene {
public:
    // 画面効果の設定はエンジン側（PostEffectSettings.h）で定義し、シーンからも同じ名前で使えるようにする。
    using DeveloperShowcaseState = myEngine::DeveloperShowcaseState;
    using PostEffectPulse = myEngine::PostEffectPulse;
    using ScreenEffectState = myEngine::ScreenEffectState;
    using WaterPostProcessSettings = myEngine::WaterPostProcessSettings;
    using ArenaLookSettings = myEngine::ArenaLookSettings;
    using BloomViewSettings = myEngine::BloomViewSettings;

    /// @brief シーン描画の区間ごとの所要時間を記録する。
    struct RenderProfile {
        float frameTotalMs = 0.0f;
        float messagePumpMs = 0.0f;
        float inputImGuiBeginMs = 0.0f;
        float engineUpdateMs = 0.0f;
        float sceneUpdateMs = 0.0f;
        float imguiBuildMs = 0.0f;
        float drawSetupMs = 0.0f;
        float drawRecordMs = 0.0f;
        float scenePostMs = 0.0f;
        float globalBloomMs = 0.0f;
        float afterPostMs = 0.0f;
        float spriteMs = 0.0f;
        float imguiDrawMs = 0.0f;
        float postDrawMs = 0.0f;
        float submitCloseMs = 0.0f;
        float submitExecuteMs = 0.0f;
        float presentMs = 0.0f;
        float fenceWaitMs = 0.0f;
        float fpsLimitMs = 0.0f;
        float submitResetMs = 0.0f;
    };

    virtual ~IScene() = default;
    /// @brief 使用する資源と初期状態を用意する。呼び出し側で渡した利用先は、その利用期間中有効に保つ。
    virtual void Initialize() = 0;

    /// @brief 初期化を1ステップ進める。完了したらtrueを返す。既定では一度にすべて初期化する。
    virtual bool InitializeStep()
    {
        Initialize();
        return true;
    }

    /// @brief 簡易描画（ポストエフェクトなし）で描画するかを返す。
    virtual bool UsesSimpleRendering() const
    {
        return false;
    }

    /// @brief 表示しながら裏で重い初期化を少しずつ進めている間はtrueを返す。
    /// trueの間は、遅れた時間を固定ステップでまとめて追い上げず、描画1回につき更新1回にする。
    virtual bool IsLoadingInBackground() const
    {
        return false;
    }

    /// @brief シーン切り替え中もタイトルを表示し続けるかを返す。
    virtual bool KeepTitleDuringTransition() const
    {
        return false;
    }

    /// @brief シーン切り替えの直前に呼ばれる。
    virtual void PrepareForTransition() {}

    /// @brief エンジンの初期化が完了したときに呼ばれる。
    virtual void OnEngineReady() {}

    /// @brief 現在の状態を1回分進める。初期化後、描画に必要な状態を更新するために呼ぶ。
    virtual void Update() = 0;
    /// @brief 現在の状態を描画する。描画先と対応するパイプラインの準備後に呼ぶ。
    /// @note ポストエフェクトをかけない描画だけ。持たないシーンは何も書かなくてよい。
    virtual void Draw() {}

    /// @brief 影を描画する。
    virtual void DrawShadow() {}

    /// @brief 後処理演出3Dを描画する。
    virtual void DrawPostEffect3D() {}

    /// @brief 後の後処理演出3Dを描画する。
    virtual void DrawAfterPostEffect3D() {}

    /// @brief スプライトを描画する。
    virtual void DrawSprite() {}

    /// @brief 最終差分時間を返す。
    virtual float GetFinalDeltaTime() const
    {
        return myEngine::kFixedStepSeconds;
    } // デフォルトは60FPS

    virtual float GetPostGaussianIntensity() const
    {
        return 0.0f;
    }

    /// @brief 後処理演出パルスを返す。
    virtual PostEffectPulse GetPostEffectPulse() const
    {
        return {};
    }

    /// @brief 画面演出状態を返す。
    virtual ScreenEffectState GetScreenEffectState() const
    {
        return {};
    }

    /// @brief 水面のポストエフェクトの設定を返す。
    virtual WaterPostProcessSettings GetWaterPostProcessSettings() const
    {
        return {};
    }

    /// @brief アリーナ表示の設定を返す。既定は無効。
    virtual ArenaLookSettings GetArenaLookSettings() const
    {
        return {};
    }

    /// @brief ブルームの比較表示の設定を返す。既定は通常表示。
    virtual BloomViewSettings GetBloomViewSettings() const
    {
        return {};
    }

    /// @brief 描画区間の計測値を設定する。
    virtual void SetRenderProfile(const RenderProfile& profile)
    {
        (void)profile;
    }

    virtual DeveloperShowcaseState GetDeveloperShowcaseState()
    {
        return {};
    }

    /// @brief 開発者用にポストエフェクトのパラメータを記録する。
    virtual void RecordDeveloperPostParameters(const myEngine::BloomParam&) {}

    /// @brief 開発者用にフレームを記録する。
    virtual void RecordDeveloperFrame(myEngine::DirectXCommon&) {}

    // シーン終了判定（SceneManagerがチェックする）
    virtual bool IsFinished() const
    {
        return false;
    }

    /// @brief 次のシーン名前を返す。
    virtual std::string GetNextSceneName() const
    {
        return "";
    }

    /// @brief その名前のシーンがあるかの調べ方を受け取る（SceneManager が、作った直後に渡す）。
    void SetSceneLookup(std::function<bool(std::string_view)> lookup)
    {
        sceneLookup_ = std::move(lookup);
    }

protected:
    /// @brief その名前のシーンへ移れるか。
    bool IsSceneAvailable(std::string_view name) const
    {
        return sceneLookup_ && sceneLookup_(name);
    }

private:
    std::function<bool(std::string_view)> sceneLookup_;
};
