#include "game/run/autotest/SurvivorSectorTest.h"
#include "game/run/session/SurvivorHealPickups.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorHeroSelect.h"
#include "game/run/session/SurvivorInventory.h"
#include "game/run/session/SurvivorLevelUp.h"
#include "game/run/session/SurvivorPickups.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/run/session/SurvivorWaveShop.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace gameplay {

namespace {
/// @brief 打ち切る目安の秒と、波を全部通さないとき・通すときに足す秒。
constexpr float kTimeoutSeconds = 240.0f;
constexpr float kShortRunExtra = 90.0f;
constexpr float kFullRunExtra = 300.0f;
constexpr float kAfterClearSeconds = 1.5f;
constexpr float kHealthCheckSeconds = 5.0f;
constexpr float kHealDemoSeconds = 5.0f;
// 持ち物の画面を開く区画の秒と、開いてから撮る・閉じるまでの秒。
constexpr float kInventorySeconds = 150.0f;
constexpr float kInventoryShot = 0.8f;
constexpr float kInventoryClose = 1.6f;
// ボットの動き：狙う・拾いに行く距離、宿敵との間。
constexpr float kAimDistance = 30.0f;
constexpr float kHealDistance = 14.0f;
constexpr float kShardDistance = 12.0f;
constexpr float kRivalDistance = 8.0f;
/// @brief 環境変数で決めていない時刻（来ない）。
constexpr float kNever = 1.0e9f;

float ReadSeconds(const char* name)
{
    char value[16]{};
    const DWORD length = GetEnvironmentVariableA(name, value, sizeof(value));
    return length > 0 && length < sizeof(value) ? static_cast<float>(std::atof(value)) : kNever;
}
} // namespace

SurvivorSectorTest::SurvivorSectorTest(SurvivorRunParts& run)
    : SurvivorAutoTest(run), stats_(run), scenes_(run, shots_), screens_(run, shots_)
{
    if (SurvivorLookDemo::IsRequested()) {
        lookDemo_.emplace(run, shots_);
    }
    if (SurvivorAbilityDemo::IsRequested()) {
        abilityDemo_.emplace(run, shots_);
    }
    // MYENGINE_SURVIVOR_DEATH=秒：その区画の時刻で無敵を外し、倒れた演出と結果画面を確かめる（敵に倒されるのを待つので、死因も本物になる）。
    // MYENGINE_SURVIVOR_DRAIN=秒：その時刻から、無敵を外して毎フレーム自機を削る（予備の動力と反応装甲の確認）。
    deathAt_ = ReadSeconds("MYENGINE_SURVIVOR_DEATH");
    drainAt_ = ReadSeconds("MYENGINE_SURVIVOR_DRAIN");
}

void SurvivorSectorTest::Update(float dt)
{
    if (run_.levelUp.IsOpen()) {
        screens_.AnswerLevelUp();
        return;
    }
    PlaceHealDemo();
    if (UpdateDemos() || scenes_.CaptureFirstScenes()) {
        return;
    }
    // 拠点とショップの間は、確認の時間を進めない。
    if (run_.heroSelect.IsOpen()) {
        screens_.OperateBase();
        return;
    }
    if (run_.shop.IsOpen()) {
        screens_.OperateShop();
        return;
    }
    time_ += dt;
    const BotPlan plan = PlanMove();
    scenes_.CaptureTuningPanel();
    // Q はゲージが満タンになったら押す（次の更新で使う）。
    run_.options.ultimatePress = run_.hero.IsUltimateFull();
    CheckHealthRules();
    auto& player = *run_.world.resources.player_;
    player.GetControls().SetDemoInput(true, plan.move, plan.aim, true, false);
    // 長砲身：5秒ごとに0.7秒、右クリックを押してため撃ちする。
    player.GetControls().SetDemoSpecialHold(player.GetWeapons().GetMainGun().railCharge && std::fmod(time_, 5.0f) < 0.7f);
    CheckInventory(dt);
    scenes_.CaptureScenes();
    ApplyPlannedDamage();
    stats_.Update(dt, time_, plan.goalDistance);
    FinishIfDone();
}

bool SurvivorSectorTest::UpdateDemos()
{
    if (run_.heroSelect.IsOpen()) {
        return false;
    }
    return (lookDemo_ && lookDemo_->Update()) || (abilityDemo_ && abilityDemo_->Update());
}

void SurvivorSectorTest::PlaceHealDemo()
{
    // 自機の左上に小さいスパナ、右上に中ボスのスパナを置く（まだ敵の少ない所で見た目を確かめる）。
    if (healDemoDone_ || run_.heroSelect.IsOpen() || run_.state.elapsed < kHealDemoSeconds) {
        return;
    }
    healDemoDone_ = true;
    if (GetEnvironmentVariableA("MYENGINE_SURVIVOR_HEALDEMO", nullptr, 0) > 0) {
        const myEngine::Vector3 self = run_.world.resources.player_->GetWorldPosition();
        run_.heals.Place(self + myEngine::Vector3{-7.0f, 4.0f, 0.0f}, false);
        run_.heals.Place(self + myEngine::Vector3{7.0f, 4.0f, 0.0f}, true);
    }
}

myEngine::Vector3 SurvivorSectorTest::ChooseGoal(const myEngine::Vector3& self) const
{
    if (run_.rival.IsActive()) {
        // 宿敵がいる間は、宿敵から少し離れた位置へ寄る。
        const myEngine::Vector3 rival = run_.world.resources.enemy_->GetWorldPosition();
        const myEngine::Vector3 away{self.x - rival.x, self.y - rival.y, 0.0f};
        const float distance = myEngine::Length(away);
        return distance > 0.1f ? rival + away * (kRivalDistance / distance) : rival;
    }
    // スパナは欠片より先に拾いに行く。何も無ければ、部屋の中央のまわりを回る。
    myEngine::Vector3 goal{};
    if (run_.heals.FindNearest(self, kHealDistance, goal) || run_.pickups.FindNearest(self, kShardDistance, goal)) {
        return goal;
    }
    const float angle = time_ * 0.35f;
    return survivorrun::kPlayerStart + myEngine::Vector3{std::cos(angle) * 18.0f, std::sin(angle) * 11.0f, 0.0f};
}

SurvivorSectorTest::BotPlan SurvivorSectorTest::PlanMove() const
{
    const myEngine::Vector3 self = run_.world.resources.player_->GetWorldPosition();
    BotPlan plan;
    plan.aim = self + myEngine::Vector3{6.0f, 0.0f, 0.0f};
    if (const ExpEnemy* nearest = run_.world.resources.enemyManager_->FindNearestEnemy(self, kAimDistance)) {
        plan.aim = nearest->GetWorldPosition();
    }
    // 宿敵がいて近ければ、宿敵を撃つ。
    if (run_.rival.IsActive()) {
        const myEngine::Vector3 rival = run_.world.resources.enemy_->GetWorldPosition();
        if (std::hypot(rival.x - self.x, rival.y - self.y) < kAimDistance) {
            plan.aim = rival;
        }
    }
    const myEngine::Vector3 goal = ChooseGoal(self);
    const myEngine::Vector2 toGoal{goal.x - self.x, goal.y - self.y};
    plan.goalDistance = std::hypot(toGoal.x, toGoal.y);
    if (plan.goalDistance > 0.5f) {
        plan.move = {toGoal.x / plan.goalDistance, toGoal.y / plan.goalDistance};
    }
    return plan;
}

void SurvivorSectorTest::CheckHealthRules()
{
    if (!healthCheck_.is_null() || time_ < kHealthCheckSeconds) {
        return;
    }
    // 同じ相手から2回・別の相手から2回当てて、削られた量を見る。傷の分だけ HP が戻らないかも見る。
    constexpr std::array<std::pair<uint64_t, uint32_t>, 4> kHits{{{0xA1, 1000}, {0xA1, 5}, {0xA2, 1000}, {0xA3, 5}}};
    auto& player = *run_.world.resources.player_;
    run_.hero.ApplyHealthRules();
    const int maxHp = player.GetMaxHp();
    player.GetVitality().Heal(maxHp);
    player.GetVitality().SetDebugNoDamage(false);
    nlohmann::json taken = nlohmann::json::array();
    for (const auto& [source, damage] : kHits) {
        const int before = player.GetHp();
        player.TakeDamage({.amount = damage, .source = source});
        taken.push_back(before - player.GetHp());
    }
    player.GetVitality().SetDebugNoDamage(true);
    const int wound = player.GetVitality().GetWound();
    player.GetVitality().Heal(maxHp);
    healthCheck_ = {{"maxHp", maxHp}, {"taken", taken}, {"wound", wound}, {"hpAfterHeal", player.GetHp()}};
}

void SurvivorSectorTest::CheckInventory(float dt)
{
    if (inventoryStep_ == InventoryStep::Waiting && run_.state.elapsed >= kInventorySeconds) {
        run_.inventory.Open();
        inventoryElapsed_ = run_.state.elapsed;
        inventoryStep_ = InventoryStep::Opened;
    }
    if (!run_.inventory.IsOpen()) {
        return;
    }
    inventoryTimer_ += dt;
    if (inventoryStep_ == InventoryStep::Opened && inventoryTimer_ >= kInventoryShot && shots_.TakeOnce("inventory")) {
        inventoryStep_ = InventoryStep::Captured;
    }
    if (inventoryStep_ == InventoryStep::Captured && inventoryTimer_ >= kInventoryClose) {
        inventoryFrozen_ = run_.state.elapsed == inventoryElapsed_;
        run_.inventory.Close();
        inventoryStep_ = InventoryStep::Closed;
    }
}

void SurvivorSectorTest::ApplyPlannedDamage()
{
    auto& player = *run_.world.resources.player_;
    if (!player.IsDead() && run_.state.elapsed >= (std::min)(deathAt_, drainAt_)) {
        player.GetVitality().SetDebugNoDamage(false);
        if (run_.state.elapsed >= drainAt_) {
            player.TakeDamage({.amount = 10, .invincibleSeconds = 0.0f});
        }
    }
    if (player.IsDead() && run_.world.combatFlow->IsResultShown() && clearedTime_ < 0.0f) {
        clearedTime_ = time_;
    }
}

void SurvivorSectorTest::FinishIfDone()
{
    if (run_.state.cleared && !run_.shop.IsOpen() && clearedTime_ < 0.0f) {
        clearedTime_ = time_;
    }
    const auto& waves = run_.config.waves;
    const float fullRunSeconds = waves.seconds * static_cast<float>(waves.count) + waves.bossDelay + kFullRunExtra;
    const bool timedOut = time_ > kTimeoutSeconds + (run_.options.fullRun ? fullRunSeconds : kShortRunExtra);
    if (!timedOut && (clearedTime_ < 0.0f || time_ - clearedTime_ <= kAfterClearSeconds)) {
        return;
    }
    if (!captureQueued_) {
        shots_.Take(run_.state.cleared ? "cleared" : "timeout");
        captureQueued_ = true;
        return;
    }
    if (!shots_.CanTake()) {
        return;
    }
    nlohmann::json root = BuildSectorReport(run_);
    stats_.AddTo(root);
    const myEngine::Vector3& warper = scenes_.GetWarperOffset();
    root["warperOffset"] = {warper.x, warper.y, warper.z};
    root["waves"]["healthCheck"] = healthCheck_;
    root["heroSave"]["unlockOk"] = screens_.IsUnlockOk();
    root["inventoryFrozen"] = inventoryFrozen_;
    WriteTestFile("autotest.json", root.dump());
    Finish();
}

} // namespace gameplay
