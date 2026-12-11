#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief GameplayQueriesの処理を担当し、同じプレイの共有状態を借用する。
class GameplayQueries {
public:
    explicit GameplayQueries(GameWorld& world) : world_(world) {}

    /// @brief 終了済みであるか判定する。
    bool IsFinished() const;

    /// @brief 最終差分時間を返す。
    float GetFinalDeltaTime() const;

    /// @brief 後処理ガウシアン強度を返す。
    float GetPostGaussianIntensity() const;

    /// @brief 後処理演出パルスを返す。
    PostEffectPulse GetPostEffectPulse() const;

    /// @brief 画面演出状態を返す。
    ScreenEffectState GetScreenEffectState() const;

    bool IsNeonShowcaseActive() const;

    DeveloperShowcaseState GetDeveloperShowcaseState();

    /// @brief 開発者用にポストエフェクトのパラメータを記録する。
    void RecordDeveloperPostParameters(const myEngine::BloomParam& param);

    /// @brief 開発者用にフレームを記録する。
    void RecordDeveloperFrame(myEngine::DirectXCommon& dx);

    /// @brief 次のシーン名前を返す。
    std::string GetNextSceneName() const;

    /// @brief ラン以外、またはランでライバルが有効な場合true。死亡判定は別に必要。
    bool IsRunRivalActive() const;


    /// @brief ワールド座標を画面上の正規化座標へ変換する。
    myEngine::Vector2 WorldToScreenUv(const myEngine::Vector3& worldPos) const;

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    /// @brief 開発者用キャプチャのメタデータを作る。
    nlohmann::json MakeDeveloperGameCaptureMetadata(myEngine::DirectXCommon& dx) const;

    /// @brief 開発用の、説明付きの画面の保存を頼む。
    void RequestDeveloperCapture(const std::string& directory, const std::string& name)
    {
        developerGameCapture_.Request(directory, name, {});
    }

    /// @brief 写し終えた画面を書き出す。
    void ResolveDeveloperCapture(myEngine::DirectXCommon& dx)
    {
        developerGameCapture_.Resolve(dx);
    }

    const NeonShowcaseCapture& GetDeveloperCapture() const
    {
        return developerGameCapture_;
    }
#endif
private:
    GameWorld& world_;
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    NeonShowcaseCapture developerGameCapture_;
    myEngine::BloomParam developerCompositeParams_{};
    bool developerCompositeParamsAvailable_ = false;
#endif
};
} // namespace gameplay
