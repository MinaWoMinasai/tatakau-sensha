#pragma once
#include "game/session/GameWorld.h"
#include "game/run/session/SurvivorTutorialSteps.h"
#include "game/ui/session/NeonMenuKit.h"
#include <memory>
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

/// @brief はじめての説明。動く → 狙う → 拾う → えらぶ → 必殺技を、実際にやると進む。
/// 段ごとの動きと絵は、段のクラス（SurvivorTutorialStep）が持つ。ここは今の段を1つ持ち、動かす・飛ばす・共通の絵を出す。
class SurvivorTutorial {
public:
    SurvivorTutorial(GameWorld& world, SurvivorTutorialHost& host);
    ~SurvivorTutorial();
    SurvivorTutorial(const SurvivorTutorial&) = delete;
    SurvivorTutorial& operator=(const SurvivorTutorial&) = delete;

    /// @brief 説明を始める。終わるまで、自機は当たらない。
    void Start();
    void Update(float dt);
    /// @brief 説明の後に出す、ゲームの目的の残りの秒を進める。
    void UpdateGoal(float dt);

    /// @brief 説明の途中か。
    bool IsActive() const
    {
        return step_ != nullptr;
    }
    /// @brief 今の段の番号と、段の中の進み（確認用の記録）。説明でなければ番号は負。
    int GetStepIndex() const
    {
        return step_ ? step_->GetIndex() : -1;
    }
    int GetStepProgress() const
    {
        return step_ ? step_->GetProgress() : 0;
    }
    /// @brief 撃ってよいか。説明でなければ真。
    bool AllowsFiring() const
    {
        return !step_ || step_->AllowsFiring();
    }
    /// @brief 説明か、その後のゲームの目的を、画面に出すか。
    bool IsGuideVisible() const
    {
        return IsActive() || goalTimer_ > 0.0f;
    }
    /// @brief Q のゲージを目立たせるか。
    bool WantsUltimateHighlight() const
    {
        return step_ && step_->WantsUltimateHighlight();
    }
    /// @brief 今の段で自機に行ってほしい場所（次の輪・いちばん近い欠片）があれば、at に入れて真を返す。
    bool FindGoal(myEngine::Vector3& at);

    /// @brief 操作の絵・進み具合・飛ばす案内を積む。
    void QueueGuide();
    void DrawGuide();
    /// @brief 初めての強化の画面に添える、キーの絵を kit に積む。dt は絵の点滅を進める時間。
    void QueueCardHints(NeonMenuKit& kit, float dt);

private:
    /// @brief 説明を終え、本番を始める。
    void End();
    void QueueProgress(const SurvivorTutorialFrame& frame);
    void QueueSkip(const SurvivorTutorialFrame& frame);

    GameWorld& world_;
    SurvivorTutorialHost& host_;
    NeonMenuKit kit_;
    // 段に渡す物（host_ と kit_ より後に作る）。
    SurvivorTutorialScene scene_;
    // 今の段。説明でなければ空。
    std::unique_ptr<SurvivorTutorialStep> step_;
    float skip_ = 0.0f;
    bool noDamageBefore_ = false;
    float goalTimer_ = 0.0f;
};
} // namespace gameplay
