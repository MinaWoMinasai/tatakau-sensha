#pragma once
#include "game/run/autotest/SurvivorAbilityDemo.h"
#include "game/run/autotest/SurvivorAutoTest.h"
#include "game/run/autotest/SurvivorLookDemo.h"
#include "game/run/autotest/SurvivorSectorScreens.h"
#include "game/run/autotest/SurvivorSectorShots.h"
#include "game/run/autotest/SurvivorSectorStats.h"
#include <nlohmann/json.hpp>
#include <optional>

namespace gameplay {
/// @brief 自動確認：ボットが区画を最後まで遊び、初めての場面の画面を保存し、測った値を autotest.json に書いて終わる（MYENGINE_SURVIVOR_AUTOTEST=1）。
/// @note 自機は無敵（体力の決まりを確かめる一瞬と、環境変数で倒す時刻を決めたときを除く）。
class SurvivorSectorTest final : public SurvivorAutoTest {
public:
    explicit SurvivorSectorTest(SurvivorRunParts& run);
    void Update(float dt) override;

private:
    /// @brief ボットの次の動き：進む向き・狙う点・目標までの距離。
    struct BotPlan {
        myEngine::Vector2 move{};
        myEngine::Vector3 aim{};
        float goalDistance = 0.0f;
    };
    /// @brief 持ち物の画面の段階。
    enum class InventoryStep {
        Waiting,
        Opened,
        Captured,
        Closed
    };

    /// @brief 見た目の写真を順に撮っている間か。
    bool UpdateDemos();
    /// @brief 見た目を確かめるスパナを置く（MYENGINE_SURVIVOR_HEALDEMO=1）。
    void PlaceHealDemo();
    BotPlan PlanMove() const;
    myEngine::Vector3 ChooseGoal(const myEngine::Vector3& self) const;
    /// @brief 体力の決まり：一度だけ無敵を外して当て、1回の上限・同じ相手の間隔・1秒の上限・傷を見る。
    void CheckHealthRules();
    /// @brief 持ち物の画面を1回開き、開いている間に区画の時計が進まないかを見る。
    void CheckInventory(float dt);
    /// @brief 環境変数で決めた時刻に、無敵を外す・削る。
    void ApplyPlannedDamage();
    /// @brief 区画が終わってから少し待ち、最後の画面を保存して、結果を書いて終える。
    void FinishIfDone();

    SurvivorSectorStats stats_;
    SurvivorSectorShots scenes_;
    SurvivorSectorScreens screens_;
    std::optional<SurvivorLookDemo> lookDemo_;
    std::optional<SurvivorAbilityDemo> abilityDemo_;
    float time_ = 0.0f;
    float clearedTime_ = -1.0f;
    bool captureQueued_ = false;
    bool healDemoDone_ = false;
    // 無敵を外す時刻と、削り始める時刻（区画の秒）。
    float deathAt_ = 0.0f;
    float drainAt_ = 0.0f;
    nlohmann::json healthCheck_;
    InventoryStep inventoryStep_ = InventoryStep::Waiting;
    float inventoryTimer_ = 0.0f;
    float inventoryElapsed_ = 0.0f;
    bool inventoryFrozen_ = false;
};

/// @brief 区画を通す自動確認の結果のうち、出撃の部品から読める値。
nlohmann::json BuildSectorReport(const SurvivorRunParts& run);
} // namespace gameplay
