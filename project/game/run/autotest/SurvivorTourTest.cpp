#include "game/run/autotest/SurvivorTourTest.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include "game/session/GameplaySystems.h"
#include <array>

namespace gameplay {

namespace {
struct Waypoint {
    const char* name;
    myEngine::Vector3 target;
};

// 中央から四隅を回って中央へ戻る。柱の並ぶ線（x=16〜18・30・58・70〜72、y=8・28〜30・50）を避けた経路にする。
const std::array<Waypoint, 5> kWaypoints{
    {{"northeast", {82, 54, 0}}, {"southeast", {82, 4, 0}}, {"southwest", {6, 4, 0}}, {"northwest", {6, 54, 0}}, {"center", {44, 28, 0}}}};
// 入力を止めても少し滑るので、着いたかどうかはこの距離で見る。
constexpr float kReachDistance = 4.0f;
constexpr float kStopDistance = 1.5f;
constexpr float kLegSeconds = 10.0f;
constexpr float kSettleSeconds = 1.2f;
} // namespace

float SurvivorTourTest::MeasureAimRoundTripError() const
{
    const auto& resources = run_.world.resources;
    const myEngine::Vector3 target = resources.player_->GetWorldPosition() + myEngine::Vector3{5.0f, 3.0f, 0.0f};
    const myEngine::Vector2 screen = run_.world.gameplayHud->WorldToScreen(target);
    const myEngine::Vector3 back =
        myEngine::ScreenToWorldOnZ0(screen, resources.camera->GetViewMatrix(), resources.camera->GetProjectionMatrix(),
                                    myEngine::WinApp::kClientWidth, myEngine::WinApp::kClientHeight);
    return myEngine::Length(myEngine::Vector3{back.x - target.x, back.y - target.y, 0.0f});
}

void SurvivorTourTest::WriteResult()
{
    float minX = 0, minY = 0, maxX = 0, maxY = 0;
    arenacamera::ArenaBounds(run_.world.resources.stage_->GetBlocks(), minX, minY, maxX, maxY);
    const nlohmann::json root{{"completed", true},
                              {"arena", {minX, minY, maxX, maxY}},
                              {"halfView", {arenacamera::HalfViewHeight() * arenacamera::kAspect, arenacamera::HalfViewHeight()}},
                              {"waypoints", log_},
                              {"enemies", run_.world.resources.enemyManager_->GetEnemyCount()},
                              {"rivalActive", run_.world.gameplayQueries->IsRunRivalActive()},
                              {"menuOpen", run_.isPaused()},
                              {"playerDead", run_.world.resources.player_->IsDead()},
                              {"seconds", time_}};
    WriteTestFile("autotest.json", root.dump());
}

void SurvivorTourTest::Update(float dt)
{
    // 各地点へまっすぐ進み、着いたら（または10秒で）止まってカメラが落ち着くのを待ち、画面を保存する。
    auto& player = *run_.world.resources.player_;
    time_ += dt;
    legTime_ += dt;
    const myEngine::Vector3 position = player.GetWorldPosition();
    const myEngine::Vector3 aim = position + myEngine::Vector3{6.0f, 0.0f, 0.0f};
    if (captureQueued_) {
        // 保存の要求は描画で写され、次の更新の初めに書き出されて空に戻る。
        if (!shots_.CanTake()) {
            return;
        }
        captureQueued_ = false;
        settling_ = false;
        legTime_ = 0.0f;
        ++waypoint_;
    }
    if (waypoint_ >= kWaypoints.size()) {
        WriteResult();
        Finish();
        return;
    }
    const Waypoint& waypoint = kWaypoints[waypoint_];
    const myEngine::Vector3 offset{waypoint.target.x - position.x, waypoint.target.y - position.y, 0.0f};
    const float distance = myEngine::Length(offset);
    if (!settling_ && (distance < kStopDistance || legTime_ > kLegSeconds)) {
        settling_ = true;
        legTime_ = 0.0f;
    }
    if (!settling_) {
        player.GetControls().SetDemoInput(true, {offset.x / distance, offset.y / distance}, aim, false, false);
        return;
    }
    // 止まっている間は撃ち、主砲のまわりの熱の輪が画面に写るようにする。
    player.GetControls().SetDemoInput(true, {0.0f, 0.0f}, aim, true, false);
    if (legTime_ < kSettleSeconds) {
        return;
    }
    const myEngine::Vector3 camera = run_.world.resources.camera->GetTranslate();
    log_.push_back({{"name", waypoint.name},
                    {"target", {waypoint.target.x, waypoint.target.y}},
                    {"player", {position.x, position.y}},
                    {"camera", {camera.x, camera.y}},
                    {"reached", distance < kReachDistance},
                    {"aimError", MeasureAimRoundTripError()},
                    {"heat", player.GetWeapons().GetHeat().GetHeat()}});
    shots_.Take(waypoint.name);
    captureQueued_ = true;
}

} // namespace gameplay
