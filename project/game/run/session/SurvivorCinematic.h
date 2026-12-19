#pragma once
#include "Sprite.h"
#include "TextLabel.h"
#include "game/ui/session/SurvivorCinematicOverlay.h"
#include "game/session/GameWorld.h"
#include <memory>
#include <random>

namespace gameplay {
class SurvivorCinematicPhase;

/// @brief 育つ戦車の演出：宿敵の登場（止めて寄る）・宿敵の撃破（スローで寄る）・自機の撃破（寄る）。段階ごとの見せ方は、段階のクラス（SurvivorCinematicPhase）が持つ。ここは今の段階を1つ持ち、カメラの値をなめらかに寄せ、上下の黒い帯と題字を描く。
/// @note ゲームの進行は変えない。進行の側ですることは Update が返す Event で伝える。
class SurvivorCinematic {
public:
    enum class Mode {
        None,
        RivalIntro,
        RivalFight,
        RivalDefeat,
        PlayerDown
    };
    /// @brief この更新で起きたこと。FightStarted は登場を見せ終えて戦い始めた、DefeatFinished は撃破を見せ終えた。
    enum class Event {
        None,
        FightStarted,
        DefeatFinished
    };
    /// @brief 更新に要る、進行の側の今の状態。
    struct Frame {
        bool resultVisible = false;
        bool rivalActive = false;
        /// @brief カメラの傾きの倍率（設定の hud.cinematicTilt。0 で真上から）。
        float tiltScale = 0.0f;
    };

    /// @brief カメラの目標。
    struct Shot {
        myEngine::Vector3 focus{};  // 見る床の点
        float distance = 1.0f;      // 通常の距離に対する倍率（小さいほど寄る）
        float tilt = 0.0f;          // 手前へ傾ける角度（0 で真上から）
        float letterbox = 0.0f;     // 上下の黒い帯の出具合（0〜1）
    };

    explicit SurvivorCinematic(GameWorld& world);
    ~SurvivorCinematic();
    SurvivorCinematic(const SurvivorCinematic&) = delete;
    SurvivorCinematic& operator=(const SurvivorCinematic&) = delete;

    /// @brief 上下の黒い帯と題字を作る。
    void CreateUi();
    /// @brief 宿敵の登場を始める。
    void StartRivalIntro();
    /// @brief 宿敵の撃破を始める。position は倒れた位置。
    void StartRivalDefeat(const myEngine::Vector3& position);
    /// @brief 演出の段階（登場・戦闘・撃破・自機の撃破）を進め、カメラの値をなめらかに目標へ寄せる。
    /// @param dt 基準時間（秒）。
    /// @param random 爆発の位置をずらす乱数（出撃で共有している物）。
    Event Update(float dt, const Frame& frame, std::mt19937& random);
    /// @brief 演出のカメラがあれば、追従カメラの後にカメラの位置と傾きを上書きする。
    /// @note 傾けている間は、自機の照準を床の平面とのレイで求める。演出が終わると元の向きに戻す。
    void ApplyCamera();
    /// @brief 上下の黒い帯と、警告・名前を描く。
    void Draw();

    Mode GetMode() const;
    /// @brief 今の段階に入ってからの秒。
    float GetTime() const
    {
        return time_;
    }
    /// @brief 撃破の演出で見る点（倒れた位置）。
    const myEngine::Vector3& GetAnchor() const
    {
        return anchor_;
    }
    /// @brief 宿敵の登場の演出の進み（0〜1）。演出の外なら負（赤い戦車を白から赤へ戻して現すのに使う）。
    float RivalIntroProgress() const;
    /// @brief 宿敵の撃破の演出の進み（0〜1）。演出の外なら負（計画書 p12 の E1。赤い戦車を光らせて消すのに使う）。
    float RivalDefeatProgress() const;

private:
    /// @brief 段階を替え、その段階の時刻を0から数え直す。
    void ChangePhase(std::unique_ptr<SurvivorCinematicPhase> phase);
    /// @brief 演出のカメラを使うか。演出が終わっても、傾きと距離が戻りきるまでは使う。
    bool IsCameraActive() const;

    GameWorld& world_;
    // 今の段階（いつも1つある。演出が無ければ、ふだんの段階）。
    std::unique_ptr<SurvivorCinematicPhase> phase_;
    float time_ = 0.0f;
    myEngine::Vector3 anchor_{};
    // なめらかにしたカメラの値。
    Shot shot_{};
    bool shotReady_ = false;
    bool cameraTilted_ = false;
    myEngine::Vector3 cameraBaseRotation_{};
    std::unique_ptr<myEngine::Sprite> barTop_;
    std::unique_ptr<myEngine::Sprite> barBottom_;
    // 帯の上に重ねる警告・名前・閃光。
    SurvivorCinematicOverlay overlay_;
};
} // namespace gameplay
