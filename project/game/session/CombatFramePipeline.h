#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief CombatFramePipelineの処理を担当し、同じプレイの共有状態を借用する。
class CombatFramePipeline {
public:
    explicit CombatFramePipeline(GameWorld& world) : world_(world) {}

    /// @brief シーンの状態に応じて戦闘・演出・進行を更新する。戦闘の呼び出し順は実装内に記載する。
    void Update();

    /// @brief 戦闘へ渡した、この回の時間（減速を含む。止まっている間は0）。
    float GetDeltaTime() const
    {
        return finalDeltaTime_;
    }

    /// @brief 戦闘を進めた時間の合計。
    float GetPlayTime() const
    {
        return playTime_;
    }

    /// @brief ブルームの見比べの番号（0：すべて、1：オフ、2〜6：にじみの1段、7：にじみだけ）。
    int GetBloomView() const
    {
        return bloomView_;
    }

    /// @brief ブルームの見比べで、画面を止めているか。
    bool IsBloomViewFrozen() const
    {
        return bloomViewFreeze_;
    }

    /// @brief 減速しているか（後処理の見た目を変える）。
    bool IsSlowMotion() const
    {
        return slowMotionPostActive_;
    }

    /// @brief 画面の切り替わりのぼかしの強さ。
    float GetSceneBlur() const
    {
        return sceneFadeBlurIntensity_;
    }

    /// @brief ダメージ床の点滅の時計。
    float GetDamageBlockPulseTime() const
    {
        return stageDamageBlockPulseTime_;
    }

    /// @brief 開発用の三角の見本の向き。
    float GetTriangleDemoRotation() const
    {
        return neonTriangleDemoRotation_;
    }

    void SetBloomView(int view)
    {
        bloomView_ = view;
    }

    /// @brief 画面の切り替わりのぼかしを始める。
    void StartSceneBlur()
    {
        sceneFadeBlurTimer_ = sceneFadeBlurDuration_;
        sceneFadeBlurIntensity_ = 1.0f;
    }
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    /// @brief 開発用の傾けた視点を、今のカメラに重ねているか。
    bool IsStageTilted() const
    {
        return developerStageTiltApplied_;
    }

    /// @brief 傾ける前のカメラの位置。
    const myEngine::Vector3& GetStageBaseCamera() const
    {
        return developerStageBaseCamera_;
    }
#endif
private:
    /// @brief 開発用のブルームの見比べ（B・V キー）を進める。画面を止めている間は true を返し、この回の更新をやめる。
    bool UpdateBloomComparison();

    /// @brief F12 でブルームを切り替えたことを、画面の下に短く出す。
    void UpdateBloomCaption();

    /// @brief 開発用の見本の画面と、戦闘を止めた見比べを進める。どちらかの間は true を返し、この回の更新をやめる。
    bool UpdateFrozenDeveloperView(float baseDeltaTime);

    /// @brief 演出の減速・止めている画面から、戦闘へ渡す時間を決める。
    void UpdateTimeScale(float baseDeltaTime);

    /// @brief 点滅・画面の切り替わりのぼかしの時計を進める。
    void UpdatePresentationTimers(float baseDeltaTime);

    /// @brief 開発用の画面を出し、F7〜F12 のキーを受ける。見本の画面の間は true を返し、この回の更新をやめる。
    bool UpdateDeveloperUi(float baseDeltaTime);

    /// @brief 開発用の傾けた視点を、元のカメラへ戻す。
    void RestoreStageTilt();

    /// @brief カメラを、自機の追従・演出・開発用の傾きの順に決めて更新する。
    void UpdateCamera(float baseDeltaTime);

    /// @brief カメラを自機へなめらかに寄せ、場の端で止め、揺れを足す。
    void FollowPlayerWithCamera(float baseDeltaTime);

    /// @brief 開発用の傾けた視点を、追従カメラに重ねる。
    void ApplyStageTilt();

    /// @brief 背景と、飾りの3D物体を更新する。
    void UpdateBackground(float baseDeltaTime);

    /// @brief 戦闘の1回分を進める。場、自機と敵と弾、当たり判定、その結果の順。
    void UpdateBattle(float baseDeltaTime);

    /// @brief 自機・敵・弾を順に動かす。
    void UpdateBattleActors(float baseDeltaTime);

    /// @brief 当たり判定を行い、開発用の当たりの輪を出す。
    void UpdateBattleCollisions();

    /// @brief 戦闘を進めない間の、撃破と死亡の演出を進める。
    void UpdateOutsideBattle(float baseDeltaTime);

    /// @brief ボスの見た目・特殊攻撃の演出・ポストエフェクトを進める。
    void UpdateCombatPresentation(float baseDeltaTime);

    /// @brief パーティクルと、撃破したときの画面の脈打ちを進める。
    void UpdateParticles(float baseDeltaTime);

    GameWorld& world_;
    float timeScale_ = 1.0f;
    // 1.0 が通常、0.2 なら 5倍スロー
    float finalDeltaTime_ = myEngine::kFixedStepSeconds;
    float playTime_ = 0.0f;
    // 演出確認用のBloom解説: [B]で表示を切り替え、[V]でフレームを止める。
    // 0: すべて、1: オフ、2..6: ピラミッドの1レベル（1/2 .. 1/32）、7: Bloom成分のみ。
    int bloomView_ = 0;
    bool bloomViewFreeze_ = false;
    /// @brief 最後に見た F12 のブルームの切り替えの回数（PresentationToggles::bloomSerial）。
    uint32_t bloomToggleSeen_ = 0;
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    bool developerStageTiltApplied_ = false;
    myEngine::Vector3 developerStageBaseCamera_{};
    myEngine::Vector3 developerStageBaseRotation_{};
#endif
    bool slowMotionPostActive_ = false;
    float sceneFadeBlurTimer_ = 0.0f;
    float sceneFadeBlurDuration_ = 2.0f;
    float sceneFadeBlurIntensity_ = 0.0f;
    float stageDamageBlockPulseTime_ = 0.0f;
    float neonTriangleDemoRotation_ = 0.0f;
};
} // namespace gameplay
