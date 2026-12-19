#include "game/run/autotest/SurvivorSpeedTest.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace gameplay {

using namespace survivorrun;

namespace {
// 測っている間はボスを出さず、測る敵は倒れない。
constexpr float kRivalDelay = 5999.0f;
constexpr int kTargetHp = 1000000;
constexpr float kRunLength = 40.0f;
constexpr float kAutoQuitSeconds = 20.0f;
/// @brief 自機が向きを変える、部屋の端までの距離。
constexpr float kTurnMargin = 8.0f;
/// @brief 図形の高さ（自機から）。自機と同じ高さには置かない（ぶつかって押し合うので）。
constexpr std::array<float, 3> kLanes{4.0f, -4.0f, -8.0f};
constexpr std::array<const char*, 4> kNames{"四角", "三角", "五角", "自機"};
constexpr std::array<const char*, 4> kKeys{"square", "triangle", "pentagon", "player"};

double RoundToHundredth(double value)
{
    return std::round(value * 100.0) / 100.0;
}
} // namespace

ExpEnemy* SurvivorSpeedTest::Find(uint64_t id) const
{
    const auto& enemies = run_.world.resources.enemyManager_->GetEnemyPtrs();
    const auto found = std::find_if(enemies.begin(), enemies.end(), [id](const ExpEnemy* enemy) {
        return enemy && !enemy->IsDead() && enemy->GetCollisionId() == id;
    });
    return found != enemies.end() ? *found : nullptr;
}

bool SurvivorSpeedTest::NeedsRestart() const
{
    float front = 0.0f;
    for (const uint64_t id : ids_) {
        const ExpEnemy* enemy = id != 0 ? Find(id) : nullptr;
        if (!enemy) {
            return true;
        }
        front = (std::max)(front, enemy->GetWorldPosition().x);
    }
    return front > (std::min)(kSpawnMaxX - 3.0f, startX_ + kRunLength);
}

void SurvivorSpeedTest::Restart()
{
    run_.world.resources.enemyManager_->ClearRunActors();
    const myEngine::Vector3 self = run_.world.resources.player_->GetWorldPosition();
    startX_ = (std::clamp)(self.x - 10.0f, kSpawnMinX + 2.0f, kSpawnMaxX - 20.0f);
    const float centerY = (std::clamp)(self.y, kSpawnMinY + 6.0f, kSpawnMaxY - 6.0f);
    for (size_t i = 0; i < kShapes; ++i) {
        const myEngine::Vector3 position{startX_, centerY + kLanes[i], 0.0f};
        ids_[i] = 0;
        if (!run_.spawner.SpawnShape(kShapePrefabs[i], position, false)) {
            continue;
        }
        ExpEnemy* enemy = run_.world.resources.enemyManager_->GetEnemyPtrs().back();
        enemy->SetHp(kTargetHp);
        enemy->GetChase().Set(run_.config.shapeChase[i].first, run_.config.shapeChase[i].second);
        enemy->GetChase().SetFixedDirection({1.0f, 0.0f, 0.0f});
        ids_[i] = enemy->GetCollisionId();
        last_[i] = position;
    }
    ++races_;
    moved_.fill(0.0f);
    timer_ = 0.0f;
    last_.back() = self;
}

void SurvivorSpeedTest::CountMoves()
{
    for (size_t i = 0; i < kRunners; ++i) {
        const ExpEnemy* enemy = i < kShapes ? Find(ids_[i]) : nullptr;
        const myEngine::Vector3 position = i >= kShapes ? run_.world.resources.player_->GetWorldPosition()
                                           : enemy      ? enemy->GetWorldPosition()
                                                        : last_[i];
        moved_[i] += std::hypot(position.x - last_[i].x, position.y - last_[i].y);
        last_[i] = position;
    }
}

void SurvivorSpeedTest::Report()
{
    std::ostringstream text;
    text << std::fixed << std::setprecision(1);
    nlohmann::json line{{"t", RoundToHundredth(clock_)}, {"race", races_}};
    for (size_t i = 0; i < kRunners; ++i) {
        const float speed = moved_[i] / timer_;
        // 「四角 2.6/2.6」のように、1秒の速さ／設定の最高速度。
        text << (i ? "　" : "") << kNames[i] << " " << speed;
        if (i < kShapes) {
            text << "/" << run_.config.shapeChase[i].second;
        }
        line[kKeys[i]] = RoundToHundredth(speed);
    }
    // 自機の最高速度の内訳：土台の速さ（毎秒）× 移動の倍率。コントローラーを使っているか（G）。
    const auto& player = *run_.world.resources.player_;
    const float base = player.GetStats().moveSpeed * myEngine::kFixedStepsPerSecond;
    const float scale = player.GetSurvivorMoveScale();
    const bool pad = run_.world.resources.input_->IsGamepadActive();
    text << "（" << base << "×" << std::setprecision(2) << scale << (pad ? " G" : "") << "）";
    line.update({{"playerBase", RoundToHundredth(base)}, {"playerScale", RoundToHundredth(scale)}, {"gamepad", pad}});
    log_.push_back(line);
    run_.world.gameplayHud->ShowCallout(text.str(), 1.2f);
    WriteTestFile("speed_test.json", log_.dump());
}

void SurvivorSpeedTest::Update(float dt)
{
    run_.config.exitOpenSeconds = run_.state.elapsed + kRivalDelay;
    clock_ += dt;
    if (NeedsRestart()) {
        Restart();
        return;
    }
    CountMoves();
    timer_ += dt;
    if (timer_ < 1.0f) {
        return;
    }
    Report();
    moved_.fill(0.0f);
    timer_ = 0.0f;
    if (!run_.options.speedTestAutoQuit) {
        return;
    }
    if (races_ == 1 && clock_ >= 6.0f && clock_ < 7.1f) {
        shots_.Take("speed_test");
    }
    if (clock_ >= kAutoQuitSeconds) {
        PostQuitMessage(0);
    }
}

void SurvivorSpeedTest::DrivePlayer()
{
    auto& player = *run_.world.resources.player_;
    const myEngine::Vector3 self = player.GetWorldPosition();
    if (self.x > kSpawnMaxX - kTurnMargin) {
        runningLeft_ = true;
    } else if (self.x < kSpawnMinX + kTurnMargin) {
        runningLeft_ = false;
    }
    player.GetControls().SetDemoInput(true, {runningLeft_ ? -1.0f : 1.0f, 0.0f}, self + myEngine::Vector3{6.0f, 0.0f, 0.0f}, false, false);
}

} // namespace gameplay
