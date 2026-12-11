#pragma once
#include "game/session/GameWorld.h"
#include <cstdint>
#include <deque>
#include <functional>
#include <utility>

namespace gameplay {
/// @brief 試す場（F4。計画書 p13 の A3）：動かない的を置いて撃ち比べ、直近の数秒の「1秒あたりの威力」を出す。窓の開閉、的の置き方、威力の記録を持つ。
/// @note 試す場の間に湧きと時計を止めるのは進行の側（IsOn を見る）。機体・強化・副武器・パークを選ぶ所は、進行の側の物なので描く関数を受け取る。
class SurvivorPractice {
public:
    /// @brief 敵の形を1つ湧かせる。chase が真なら自機へ寄ってくる。湧けたら真。
    using SpawnFunction = std::function<bool(const char* prefab, const myEngine::Vector3& position, bool chase)>;
    /// @brief 機体と強化を選ぶ所を描く。機体を替えたら真（威力を数え直す）。
    using BuildPanelFunction = std::function<bool()>;

    SurvivorPractice(GameWorld& world, SpawnFunction spawn) : world_(world), spawn_(std::move(spawn)) {}

    /// @brief 窓を開いているか。
    bool IsOpen() const
    {
        return open_;
    }
    /// @brief 試す場にしているか。
    bool IsOn() const
    {
        return on_;
    }
    /// @brief 倒れない的を満タンに戻し、与えた威力を控える。damageDealt は出撃で与えた威力の合計。
    void Update(float dt, uint64_t damageDealt);
    /// @brief 窓を描く（開発用の構成だけ）。keyEnabled なら F4 で開閉する。
    void DrawPanel(bool keyEnabled, uint64_t damageDealt, const BuildPanelFunction& drawBuild);

private:
    /// @brief 試す場に入る・出る。入ると今の敵を報酬なしで消し、的を置き、自機を当たらないようにする。
    void SetOn(bool on, uint64_t damageDealt);
    /// @brief 的を、自機の上へ扇に並べる。
    void PlaceTargets();
    void PlaceEnemy(const myEngine::Vector3& at);
    /// @brief 残っている敵を全部、報酬なしで消す。
    void ClearEnemies();
    /// @brief 1秒あたりの威力を数え直す。
    void ResetMeter(uint64_t damageDealt);
    void DrawMeter(uint64_t damageDealt);
    void DrawTargets(uint64_t damageDealt);

    GameWorld& world_;
    SpawnFunction spawn_;
    bool open_ = false;
    bool on_ = false;
    /// @brief 入る前の「当たらない」。出るときに戻す。
    bool noDamageBefore_ = false;
    // 置く的：形（並びは SurvivorPractice.cpp）・寄ってくるか・倒れないか・HP・数・距離・広がり（度）。
    int prefab_ = 0;
    bool moving_ = false;
    bool immortal_ = true;
    int hp_ = 200;
    int targets_ = 3;
    float distance_ = 9.0f;
    float spread_ = 60.0f;
    // 数え始めてからの秒と、そのときの与えた威力。直近の（秒, 与えた威力の合計）。
    float time_ = 0.0f;
    uint64_t startDamage_ = 0;
    std::deque<std::pair<float, uint64_t>> samples_;
};
} // namespace gameplay
