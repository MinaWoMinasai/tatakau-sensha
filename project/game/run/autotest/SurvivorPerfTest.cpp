#include "game/run/autotest/SurvivorPerfTest.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include "game/run/session/EnemySeparation.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

namespace gameplay {

namespace {
// 0〜15秒：敵を200体まで湧かせる（自機は中央で止まり、撃たない）。15〜35秒：散らばった場面を測る（敵はほぼ画面の外）。
// 35秒から：画面の外の図形を2秒ごとに画面の中へ移し、自機は撃ち始める。45〜65秒：画面が敵で埋まった場面を測る。
struct PhaseSpan {
    const char* name;
    float from, to;
};

constexpr std::array<PhaseSpan, 2> kPhases{{{"spread", 15.0f, 35.0f}, {"crowd", 45.0f, 65.0f}}};
constexpr float kCrowdSeconds = 2.0f;
// 画面を保存する時刻と名前。
constexpr std::array<std::pair<float, const char*>, 2> kCaptures{{{30.0f, "perf_spread"}, {60.0f, "perf_crowd"}}};
constexpr float kScreenMargin = 1.5f;
constexpr float kMinSelfDistance = 4.0f;
constexpr int kPlaceAttempts = 8;

double RoundToTenth(double value)
{
    return std::round(value * 10.0) / 10.0;
}

/// @brief 縦横 margin だけ内側の画面の中か。
bool IsOnScreen(const myEngine::Vector3& at, const myEngine::Vector3& camera, float margin)
{
    const float halfHeight = arenacamera::HalfViewHeight();
    return std::abs(at.x - camera.x) <= halfHeight * arenacamera::kAspect - margin && std::abs(at.y - camera.y) <= halfHeight - margin;
}
} // namespace

SurvivorPerfTest::SurvivorPerfTest(SurvivorRunParts& run) : SurvivorAutoTest(run), fps_(run.options.drawnFrames)
{
    // 図形を200体に保ち、敵戦車8体と大五角3体を最初から出す。足し続ける湧き方では生存数の目標を使わないので、ここでは止める。
    survivor::SpawnConfig& config = run_.config;
    config.growth.enabled = false;
    config.shapeTargetAlive = {{0.0f, 200.0f}};
    config.shapeOvertimePerMinute = 0.0f;
    config.maxSpawnsPerSecond = 100.0f;
    config.swarmCount = 0;
    config.tanks = {0.0f, 1.0f, 8};
    config.bigPentagon = {0.0f, 4.0f, 3};
}

void SurvivorPerfTest::CrowdEnemies()
{
    const auto& resources = run_.world.resources;
    const myEngine::Vector3 self = resources.player_->GetWorldPosition();
    const myEngine::Vector3 camera = resources.camera->GetTranslate();
    const float halfHeight = arenacamera::HalfViewHeight() - kScreenMargin;
    const float halfWidth = arenacamera::HalfViewHeight() * arenacamera::kAspect - kScreenMargin;
    std::uniform_real_distribution<float> x(camera.x - halfWidth, camera.x + halfWidth), y(camera.y - halfHeight, camera.y + halfHeight);
    for (ExpEnemy* enemy : resources.enemyManager_->GetEnemyPtrs()) {
        if (!enemy || enemy->IsDead() || enemy->IsCombatRole() || enemy->GetType() == ExpEnemyType::Shooter ||
            IsOnScreen(enemy->GetWorldPosition(), camera, kScreenMargin)) {
            continue;
        }
        for (int attempt = 0; attempt < kPlaceAttempts; ++attempt) {
            const myEngine::Vector3 target{x(run_.random), y(run_.random), enemy->GetWorldPosition().z};
            if (std::hypot(target.x - self.x, target.y - self.y) > kMinSelfDistance &&
                !resources.stage_->IsCollisionWithAnyBlock(target, 1.2f)) {
                enemy->SetWorldPosition(target);
                break;
            }
        }
    }
}

void SurvivorPerfTest::Sample()
{
    const double fps = fps_.Take();
    const myEngine::Vector3 camera = run_.world.resources.camera->GetTranslate();
    int alive = 0, onScreen = 0;
    for (const ExpEnemy* enemy : run_.world.resources.enemyManager_->GetEnemyPtrs()) {
        if (enemy && !enemy->IsDead()) {
            ++alive;
            onScreen += IsOnScreen(enemy->GetWorldPosition(), camera, 0.0f) ? 1 : 0;
        }
    }
    const float at = time_ - 1.0f;
    for (size_t i = 0; i < kPhases.size(); ++i) {
        if (at >= kPhases[i].from && at < kPhases[i].to) {
            Phase& phase = phases_[i];
            ++phase.samples;
            phase.fpsSum += fps;
            phase.fpsMin = (std::min)(phase.fpsMin, fps);
            phase.aliveSum += alive;
            phase.onScreenSum += onScreen;
        }
    }
    log_.push_back({{"t", static_cast<int>(at)},
                    {"fps", RoundToTenth(fps)},
                    {"alive", alive},
                    {"onScreen", onScreen},
                    {"bullets", run_.world.resources.bulletManager_->GetBulletCount()}});
}

void SurvivorPerfTest::CaptureScenes()
{
    if (captured_ < kCaptures.size() && time_ >= kCaptures[captured_].first && shots_.CanTake()) {
        shots_.Take(kCaptures[captured_].second);
        ++captured_;
    }
}

void SurvivorPerfTest::WriteResult()
{
    nlohmann::json phases = nlohmann::json::array();
    for (size_t i = 0; i < kPhases.size(); ++i) {
        const Phase& phase = phases_[i];
        const double count = (std::max)(1, phase.samples);
        phases.push_back({{"name", kPhases[i].name},
                          {"samples", phase.samples},
                          {"fpsAvg", RoundToTenth(phase.fpsSum / count)},
                          {"fpsMin", RoundToTenth(phase.samples > 0 ? phase.fpsMin : 0.0)},
                          {"aliveAvg", RoundToTenth(phase.aliveSum / count)},
                          {"onScreenAvg", RoundToTenth(phase.onScreenSum / count)}});
    }
    const nlohmann::json root{
        {"completed", true}, {"phases", phases}, {"separationMsAvg", run_.separation.GetStats().AverageMilliseconds()}, {"samples", log_}};
    WriteTestFile("perf.json", root.dump());
}

void SurvivorPerfTest::Update(float dt)
{
    auto& player = *run_.world.resources.player_;
    time_ += dt;
    const myEngine::Vector3 position = player.GetWorldPosition();
    const ExpEnemy* nearest = run_.world.resources.enemyManager_->FindNearestEnemy(position, 30.0f);
    player.SetDemoInput(true, {0.0f, 0.0f}, nearest ? nearest->GetWorldPosition() : position + myEngine::Vector3{6.0f, 0.0f, 0.0f},
                        crowded_, false);
    const float crowdFrom = kPhases[0].to;
    if (time_ >= crowdFrom && (!crowded_ || std::fmod(time_ - crowdFrom, kCrowdSeconds) < dt)) {
        crowded_ = true;
        CrowdEnemies();
    }
    CaptureScenes();
    if (time_ >= nextSample_) {
        nextSample_ += 1.0f;
        Sample();
    }
    if (time_ >= kPhases.back().to + 0.5f && shots_.CanTake()) {
        WriteResult();
        Finish();
    }
}

} // namespace gameplay
