#pragma once
#include "game/session/GameWorld.h"
#include "game/ui/session/NeonMenuKit.h"
#include <string>
#include <vector>

namespace gameplay {
class SurvivorPickups;

/// @brief はじめての説明が、進行の側（SurvivorRunController）に頼むこと。説明に要る分だけにしぼる。
class SurvivorTutorialHost {
public:
    virtual ~SurvivorTutorialHost() = default;
    /// @brief 敵の形（0 四角・1 三角・2 五角）を1つ置く。chaseScale は、寄ってくる速さの倍率（0 なら動かない）。
    virtual void SpawnTutorialEnemy(size_t shape, const myEngine::Vector3& at, float chaseScale, int hp) = 0;
    virtual int CountTutorialEnemies() const = 0;
    virtual void PlayTutorialSound(const char* name) = 0;
    virtual SurvivorPickups& TutorialPickups() = 0;
    /// @brief 床の欠片を片付け、places に1つずつ置く。
    virtual void DropTutorialShards(const std::vector<myEngine::Vector3>& places) = 0;
    /// @brief 経験値のゲージを、3つのうち collected 個ぶんまで進める。
    virtual void SetTutorialExp(int collected) = 0;
    /// @brief レベルを1つ上げ、強化の画面を開く。
    virtual void StartTutorialLevelUp() = 0;
    /// @brief 強化を選び終わったか。
    virtual bool IsTutorialLevelUpDone() const = 0;
    /// @brief Q のゲージを満タンにする、または空にする。
    virtual void SetTutorialUltimate(bool full) = 0;
    virtual bool IsTutorialUltimateActive() const = 0;
    /// @brief 時間・湧き方・HP・Q を始めの値に戻し、そのまま本番を始める。
    virtual void StartMainRun() = 0;
};

/// @brief はじめての説明（計画書 p11 の R3）。動く → 狙う → 拾う → えらぶ → Q を、実際にやると進む。今の段と、操作の絵を持つ。
class SurvivorTutorial {
public:
    enum Step {
        kMove,
        kAim,
        kCollect,
        kChoose,
        kUltimate,
        kStepCount
    };

    SurvivorTutorial(GameWorld& world, SurvivorTutorialHost& host) : world_(world), host_(host) {}

    /// @brief 説明を始める。終わるまで、自機は当たらない。
    void Start();
    void Update(float dt);
    /// @brief 説明の後に出す、ゲームの目的の残りの秒を進める。
    void UpdateGoal(float dt);

    /// @brief 説明の途中か。
    bool IsActive() const
    {
        return step_ >= 0;
    }
    /// @brief 今の段（Step）。説明でなければ負。
    int GetStep() const
    {
        return step_;
    }
    /// @brief 段の中の進み（段ごとに意味が違う）。
    int GetStage() const
    {
        return stage_;
    }
    /// @brief 説明か、その後のゲームの目的を、画面に出すか。
    bool IsGuideVisible() const
    {
        return IsActive() || goalTimer_ > 0.0f;
    }
    /// @brief Q のゲージを目立たせるか。
    bool WantsUltimateHighlight() const
    {
        return step_ == kUltimate && stage_ == 0;
    }
    /// @brief 動く段の、次に通る輪の位置。
    myEngine::Vector3 GetMark() const;

    /// @brief 操作の絵・進み具合・飛ばす案内を積む。
    void QueueGuide();
    void DrawGuide();
    /// @brief 初めての強化の画面に添える、キーの絵を kit に積む。dt は絵の点滅を進める時間。
    void QueueCardHints(NeonMenuKit& kit, float dt);

private:
    void NextStep();
    void End();
    /// @brief 段ごとの絵（unit は、世界の1の画面での長さ。pulse は点滅の 0〜1）。
    struct GuideFrame {
        myEngine::Vector2 self{};
        float unit = 1.0f;
        float pulse = 0.0f;
        bool pad = false;
    };
    void QueueProgress(const GuideFrame& frame);
    void QueueMoveStep(const GuideFrame& frame);
    void QueueAimStep(const GuideFrame& frame);
    void QueueAimMouse(const GuideFrame& frame, bool manual);
    void QueueCollectStep(const GuideFrame& frame);
    void QueueSkip(const GuideFrame& frame);

    GameWorld& world_;
    SurvivorTutorialHost& host_;
    int step_ = -1;
    int stage_ = 0;
    float time_ = 0.0f;
    float skip_ = 0.0f;
    bool noDamageBefore_ = false;
    myEngine::Vector3 origin_{};
    std::vector<myEngine::Vector3> drops_;
    NeonMenuKit kit_;
    float goalTimer_ = 0.0f;
};
} // namespace gameplay
