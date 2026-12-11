#pragma once
#include "game/session/GameWorld.h"
#include <memory>
#include <string>

namespace gameplay {
class NeonMenuKit;
class SurvivorTutorialHost;
class SurvivorTutorialStep;

/// @brief はじめての説明の段が使う物。段は説明の本体（SurvivorTutorial）の中身を直接さわらず、ここにある物だけを使う。
struct SurvivorTutorialScene {
    GameWorld& world;
    SurvivorTutorialHost& host;
    NeonMenuKit& kit;
    /// @brief 説明が始まってからの秒（点滅や動きに使う）。
    float time = 0.0f;
};

/// @brief 絵を積むときの、画面の側の値。unit は世界の1の画面での長さ、pulse は点滅の 0〜1。
struct SurvivorTutorialFrame {
    myEngine::Vector2 self{};
    float unit = 1.0f;
    float pulse = 0.0f;
    bool pad = false;
};

/// @brief 1回の更新の結果。段が自分で、続ける・次の段へ進む・説明を終える、のどれかを決める。
struct SurvivorTutorialChange {
    enum class Kind {
        Stay,
        Next,
        Finish
    };
    Kind kind = Kind::Stay;
    /// @brief 次の段（kind が Next のとき）。
    std::unique_ptr<SurvivorTutorialStep> next;
};

/// @brief はじめての説明の段（状態）の共通の型。始める・進める・絵を積むを、段ごとに書く。次の段は、段が自分で決める。
/// 段を足すとき：SurvivorTutorialSteps.cpp にクラスを1つ足し、前の段の Update から次として返す。
class SurvivorTutorialStep {
public:
    virtual ~SurvivorTutorialStep() = default;

    /// @brief 何番目の段か（0 から。進み具合の管と、確認用の記録に使う）。
    virtual int GetIndex() const = 0;
    /// @brief 段の中の進み（段ごとに意味が違う。確認用の記録に使う）。
    virtual int GetProgress() const
    {
        return 0;
    }
    /// @brief 画面の上に出す見出し。
    virtual std::string GetTitle(bool pad) const = 0;

    /// @brief 段を始める。
    virtual void Enter(SurvivorTutorialScene& scene) = 0;
    /// @brief 段を進め、続けるか・次へ進むか・終えるかを返す。
    virtual SurvivorTutorialChange Update(SurvivorTutorialScene& scene, float dt) = 0;
    /// @brief 段の操作の絵を積む。
    virtual void Queue(SurvivorTutorialScene& scene, const SurvivorTutorialFrame& frame) const = 0;

    /// @brief 撃ってよいか。
    virtual bool AllowsFiring() const
    {
        return true;
    }
    /// @brief 必殺技を使ってよいか。だめな間は、ゲージを空に保つ。
    virtual bool AllowsUltimate() const
    {
        return false;
    }
    /// @brief 必殺技のゲージを目立たせるか。
    virtual bool WantsUltimateHighlight() const
    {
        return false;
    }
    /// @brief 自機に行ってほしい場所が決まっていれば、at に入れて真を返す。
    virtual bool FindGoal(SurvivorTutorialScene& scene, myEngine::Vector3& at) const
    {
        (void)scene;
        (void)at;
        return false;
    }
};

/// @brief 最初の段（動く）を作る。
std::unique_ptr<SurvivorTutorialStep> MakeFirstTutorialStep();
/// @brief 説明の段の数。
inline constexpr int kSurvivorTutorialStepCount = 5;

} // namespace gameplay
