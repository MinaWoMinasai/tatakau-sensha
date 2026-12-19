#pragma once
#include "game/run/session/SurvivorRunParts.h"
#include <chrono>
#include <memory>
#include <set>
#include <string>

namespace gameplay {
/// @brief 自動確認の写真：画面の保存を頼む（generated/tank_survivor/ の中。描画で写し、次の更新で書き出す）。
class SurvivorTestShots {
public:
    explicit SurvivorTestShots(GameWorld& world) : world_(world) {}

    /// @brief 前に頼んだ保存が終わっていて、次を頼めるか。
    bool CanTake() const;
    /// @brief name の名前で撮る。頼めないときは何もしない。
    void Take(const std::string& name);
    /// @brief まだ撮っていない名前なら撮る。撮ったら真。
    bool TakeOnce(const std::string& name);

    bool IsTaken(const std::string& name) const
    {
        return taken_.contains(name);
    }

private:
    GameWorld& world_;
    std::set<std::string> taken_;
};

/// @brief name のファイル（generated/tank_survivor/ の中）に text を書く。
void WriteTestFile(const std::string& name, const std::string& text);

/// @brief 自動確認1つ。遊ぶ側のクラスの外から、自機を動かし、画面を保存し、測った値を書いて、終わったらゲームを閉じる。
/// @note どれを動かすかは環境変数で決まる（SurvivorTestOptions）。新しい確認は、このクラスを継いで MakeSurvivorAutoTest に足す。
class SurvivorAutoTest {
public:
    explicit SurvivorAutoTest(SurvivorRunParts& run) : run_(run), shots_(run.world) {}

    virtual ~SurvivorAutoTest() = default;
    SurvivorAutoTest(const SurvivorAutoTest&) = delete;
    SurvivorAutoTest& operator=(const SurvivorAutoTest&) = delete;

    virtual void Update(float dt) = 0;

    /// @brief 真なら、出撃を進めずに、この確認だけを動かす。
    virtual bool ReplacesRun() const
    {
        return false;
    }

    /// @brief 拠点の画面（機体を選ぶ・出撃する）から始めるか。
    virtual bool StartsAtBase() const
    {
        return true;
    }

    /// @brief 宿敵の撃破の演出が終わった。ここで確認を終えるなら真（出撃の終わりの処理をしない）。
    virtual bool FinishAtRivalDefeat()
    {
        return false;
    }

protected:
    /// @brief 確認を終えて、ゲームを閉じる。
    void Finish();

    SurvivorRunParts& run_;
    SurvivorTestShots shots_;
};

/// @brief 環境変数で選ばれた自動確認を作る。選ばれていなければ空。
std::unique_ptr<SurvivorAutoTest> MakeSurvivorAutoTest(SurvivorRunParts& run);

/// @brief 描いた回数から、前に見てからの fps を出す。
class SurvivorFpsMeter {
public:
    explicit SurvivorFpsMeter(const uint64_t& drawnFrames);
    /// @brief 前に呼んでから今までの fps を返し、数え直す。
    double Take();

private:
    const uint64_t& drawnFrames_;
    uint64_t frames_ = 0;
    std::chrono::steady_clock::time_point start_;
};
} // namespace gameplay
