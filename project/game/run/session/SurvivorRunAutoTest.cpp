#include "game/run/session/SurvivorRunController.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include "RuntimeProfiler.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>

// 育つ戦車の試作の自動確認（四隅・200体の fps・見た目の写真）。区画を通す確認は SurvivorRunSectorTest.cpp。MYENGINE_SURVIVOR_AUTOTEST で動き、結果を書いて終了する。

namespace gameplay {

using namespace survivorrun;

namespace {
struct AutoTestWaypoint {
    const char* name;
    myEngine::Vector3 target;
};

// 中央から四隅を回って中央へ戻る。柱の並ぶ線（x=16〜18・30・58・70〜72、y=8・28〜30・50）を避けた経路にする。
const std::array<AutoTestWaypoint, 5> kTourWaypoints{
    {{"northeast", {82, 54, 0}}, {"southeast", {82, 4, 0}}, {"southwest", {6, 4, 0}}, {"northwest", {6, 54, 0}}, {"center", {44, 28, 0}}}};
// 入力を止めても少し滑るので、着いたかどうかはこの距離で見る。
constexpr float kAutoTestReachDistance = 4.0f;
} // namespace

float SurvivorRunController::MeasureAimRoundTripError() const
{
    const myEngine::Vector3 target = world_.resources.player_->GetWorldPosition() + myEngine::Vector3{5.0f, 3.0f, 0.0f};
    const myEngine::Vector2 screen = world_.gameplayHud->WorldToScreen(target);
    const myEngine::Vector3 back =
        myEngine::ScreenToWorldOnZ0(screen, world_.resources.camera->GetViewMatrix(), world_.resources.camera->GetProjectionMatrix(),
                                    myEngine::WinApp::kClientWidth, myEngine::WinApp::kClientHeight);
    return myEngine::Length(myEngine::Vector3{back.x - target.x, back.y - target.y, 0.0f});
}

bool SurvivorRunController::CanCapture() const
{
    return world_.runCapture->IsIdle();
}

void SurvivorRunController::RequestCapture(const std::string& name)
{
    if (CanCapture()) {
        world_.runCapture->RequestFile(std::string(kAutoTestDirectory) + "/" + name + ".png");
    }
}

bool SurvivorRunController::UpdateLookDemo()
{
    // 出撃して4秒から、自機を止めて下を向かせ、順に並べて撮る：0 止まった敵、2 動く敵、4 動く塊、6 命中の瞬間、
    // 8 走る自機、10 乱戦（副武器7つと、倒せる敵）、12 乱戦の Q、14 弾帯、16 撃破（3種類）、18 撃破（12体まとめて）、20 160体（5秒間のコマ数を look_fps.json に書く）。
    // 撮ったときの敵の画面の位置（1920×1080）を look_(名前).json に書く。
    if (elapsed_ < 4.0f || IsPaused()) {
        return false;
    }
    auto& player = *world_.resources.player_;
    const myEngine::Vector3 self = player.GetWorldPosition();
    struct Demo {
        const char* shape;
        float x, y, scale;
    };
    auto place = [&](const std::vector<Demo>& demos, bool chase) {
        world_.resources.enemyManager_->ClearRunActors();
        world_.resources.bulletManager_->ClearAll();
        for (const Demo& demo : demos) {
            if (!SpawnShape(demo.shape, self + myEngine::Vector3{demo.x, demo.y, 0.0f}, false)) {
                continue;
            }
            ExpEnemy* enemy = world_.resources.enemyManager_->GetEnemyPtrs().back();
            const size_t kind = std::string(demo.shape) == "Square" ? 0 : std::string(demo.shape) == "Triangle" ? 1 : 2;
            enemy->SetPlayerChase(chase ? config_.shapeChase[kind].first : 0.0f, chase ? config_.shapeChase[kind].second : 0.0f);
            enemy->SetHp(100000);
            enemy->SetSizeScale(demo.scale);
        }
        test_.lookDemoAt = elapsed_;
        ++test_.lookDemoState;
    };
    auto shoot = [&](const char* name) {
        std::ofstream out(std::string(kAutoTestDirectory) + "/look_" + name + ".json");
        out << "[";
        bool first = true;
        for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead() || enemy->GetHp() < 50000) {
                continue;
            }
            const myEngine::Vector2 at = world_.gameplayHud->WorldToScreen(enemy->GetWorldPosition());
            out << (first ? "" : ",") << "{\"x\":" << at.x * 1.5f << ",\"y\":" << at.y * 1.5f << ",\"type\":" << static_cast<int>(enemy->GetType())
                << ",\"scale\":" << enemy->GetSizeScale() << "}";
            first = false;
        }
        out << "]\n";
        RequestCapture(std::string("look_") + name);
        ++test_.lookDemoState;
    };
    myEngine::Vector3 aim = self + myEngine::Vector3{0.0f, -20.0f, 0.0f};
    myEngine::Vector2 move{0.0f, 0.0f};
    const bool ready = CanCapture();
    const float wait = elapsed_ - test_.lookDemoAt;
    const std::vector<Demo> row{{"Square", -9.0f, 5.5f, 1.0f}, {"Triangle", -3.5f, 6.0f, 1.0f}, {"Pentagon", 2.0f, 5.8f, 1.0f}, {"Square", 8.5f, 5.0f, 1.7f}};
    std::vector<Demo> crowd;
    for (int i = 0; i < 45; ++i) {
        crowd.push_back({i % 3 == 0 ? "Square" : i % 3 == 1 ? "Triangle" : "Pentagon", 9.0f + static_cast<float>(i % 7) * 1.6f,
                         1.0f + static_cast<float>(i / 7) * 1.5f, 1.0f});
    }
    switch (test_.lookDemoState) {
    case 0:
        if (ready) {
            place(row, false);
        }
        break;
    case 1:
        if (wait >= 1.0f) {
            shoot("static");
        }
        break;
    case 2:
        if (ready) {
            place({{"Square", -13.0f, 7.0f, 1.0f}, {"Triangle", -6.0f, 9.0f, 1.0f}, {"Pentagon", 5.0f, 9.0f, 1.0f}, {"Square", 14.0f, 6.0f, 1.7f}}, true);
        }
        break;
    case 3:
        if (wait >= 1.0f) {
            shoot("move");
        }
        break;
    case 4:
        if (ready) {
            place(crowd, true);
        }
        break;
    case 5:
        if (wait >= 1.2f) {
            shoot("crowd");
        }
        break;
    case 6:
        if (ready) {
            place({{"Square", 7.0f, 0.0f, 1.0f}, {"Triangle", -9.0f, 5.5f, 1.0f}, {"Pentagon", 2.0f, 5.8f, 1.0f}}, false);
        }
        break;
    case 7: {
        // 右の四角を撃ち、当たった直後（0.05秒）を撮る。
        aim = self + myEngine::Vector3{7.0f, 0.0f, 0.0f};
        int lowest = 100000;
        for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (enemy && !enemy->IsDead() && enemy->GetHp() > 50000) {
                lowest = (std::min)(lowest, enemy->GetHp());
            }
        }
        if (lowest == 100000) {
            test_.lookDemoHitAt = elapsed_;
        }
        if ((lowest < 100000 && elapsed_ >= test_.lookDemoHitAt + 0.05f) || wait > 6.0f) {
            shoot("hit");
        }
        break;
    }
    case 8:
        // 走る自機：右上へ走りながら左上を狙う（車体と砲塔の向きの違いを見る）。
        if (ready) {
            place(row, false);
        }
        break;
    case 9:
        aim = self + myEngine::Vector3{-8.0f, 6.0f, 0.0f};
        move = {0.9f, 0.45f};
        if (wait >= 0.7f) {
            shoot("drive");
        }
        break;
    case 10:
        if (ready) {
            std::vector<Demo> ring;
            for (int i = 0; i < 40; ++i) {
                const float angle = static_cast<float>(i) * 2.399f;
                const float radius = 4.0f + static_cast<float>(i) * 0.2f;
                ring.push_back({i % 3 == 0 ? "Square" : i % 3 == 1 ? "Triangle" : "Pentagon", std::cos(angle) * radius * 1.4f,
                                std::sin(angle) * radius * 0.8f, i == 20 ? 1.7f : 1.0f});
            }
            place(ring, true);
            // 乱戦では倒せる HP にし、副武器を全部3段で動かす。
            for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
                enemy->SetHp(24);
            }
            SetAllSubWeaponTiers(3);
        }
        break;
    case 11:
        aim = self + myEngine::Vector3{8.0f, 4.0f, 0.0f};
        if (wait >= 1.4f) {
            shoot("brawl");
        }
        break;
    case 12:
        aim = self + myEngine::Vector3{8.0f, 4.0f, 0.0f};
        if (ready) {
            SetUltimateRatio(1.0f);
            test_.ultimatePress = true;
            test_.lookDemoAt = elapsed_;
            ++test_.lookDemoState;
        }
        break;
    case 13:
        aim = self + myEngine::Vector3{8.0f, 4.0f, 0.0f};
        // 弾がいちばん多く飛んでいる頃（6発以上）を撮る。
        if ((wait >= 0.25f && world_.resources.bulletManager_->GetBulletCounts().player >= 6) || wait >= 0.9f) {
            shoot("barrage");
        }
        break;
    case 14:
        // 弾が増えた状態：弾帯を最大にし、離れた敵へ続けて撃つ。
        if (ready && wait >= 2.5f) {
            place({{"Square", 19.0f, 5.0f, 1.0f}, {"Triangle", 19.5f, -1.0f, 1.0f}, {"Pentagon", 18.0f, 9.0f, 1.0f}}, false);
            SetAllSubWeaponTiers(0);
            heroSkillTiers_[static_cast<size_t>(survivor::HeroSkill::AmmoBelt)] = 5;
        }
        aim = self + myEngine::Vector3{19.0f, 5.0f, 0.0f};
        break;
    case 15: {
        aim = self + myEngine::Vector3{19.0f, 5.0f, 0.0f};
        // 3発以上が飛んでいる瞬間を撮る（来なければ6秒で撮る）。
        const auto shots = world_.resources.bulletManager_->GetBulletCounts().player;
        if ((wait >= 0.8f && shots >= 3) || wait > 6.0f) {
            shoot("belt");
        }
        break;
    }
    case 16:
    case 18:
        // 撃破：離れた所に並べ、次の段で一度に倒す（16 は3種類を1体ずつ、18 は12体まとめて）。
        if (ready) {
            heroSkillTiers_[static_cast<size_t>(survivor::HeroSkill::AmmoBelt)] = 0;
            std::vector<Demo> targets;
            if (test_.lookDemoState == 16) {
                targets = {{"Square", -10.0f, 5.5f, 1.0f}, {"Triangle", 0.0f, 7.0f, 1.0f}, {"Pentagon", 10.0f, 5.5f, 1.0f}};
            } else {
                for (int i = 0; i < 12; ++i) {
                    targets.push_back({i % 3 == 0 ? "Square" : i % 3 == 1 ? "Triangle" : "Pentagon", -9.0f + static_cast<float>(i % 4) * 6.0f,
                                       4.0f + static_cast<float>(i / 4) * 3.0f, 1.0f});
                }
            }
            place(targets, false);
            test_.lookDemoKillAt = -1.0f;
            test_.lookDemoShot = 0;
        }
        break;
    case 17:
    case 19: {
        // 並べて0.5秒後に倒し、0.05・0.2・0.4・0.5・0.6秒を続けて撮る。
        if (test_.lookDemoKillAt < 0.0f) {
            if (wait >= 0.5f) {
                test_.lookDemoKillAt = elapsed_;
                for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
                    if (enemy && !enemy->IsDead() && enemy->GetHp() > 50000) {
                        enemy->SetHp(1);
                        enemy->TakeDirectionalDamage(1, self);
                    }
                }
            }
            break;
        }
        constexpr std::array<float, 5> kShots{0.05f, 0.2f, 0.4f, 0.5f, 0.6f};
        constexpr std::array<const char*, 5> kNames{"05", "20", "40", "50", "60"};
        if (test_.lookDemoShot < static_cast<int>(kShots.size())) {
            const size_t index = static_cast<size_t>(test_.lookDemoShot);
            if (elapsed_ - test_.lookDemoKillAt >= kShots[index] && ready) {
                RequestCapture(std::string(test_.lookDemoState == 17 ? "look_kill_" : "look_killmany_") + kNames[index]);
                ++test_.lookDemoShot;
            }
        } else if (ready) {
            ++test_.lookDemoState;
        }
        break;
    }
    case 20:
        if (ready) {
            std::vector<Demo> mass;
            for (int i = 0; i < 160; ++i) {
                mass.push_back({i % 3 == 0 ? "Square" : i % 3 == 1 ? "Triangle" : "Pentagon", -19.5f + static_cast<float>(i % 16) * 2.6f,
                                -10.4f + static_cast<float>(i / 16) * 2.3f, 1.0f});
            }
            place(mass, true);
            heroSkillTiers_[static_cast<size_t>(survivor::HeroSkill::AmmoBelt)] = 0;
        }
        break;
    case 21:
        // 並べて2秒たってから5秒間、描いたコマ数を実際の時間で割る。
        if (wait >= 2.0f && test_.lookDemoFrames == 0) {
            test_.lookDemoFrames = test_.drawnFrames;
            // 入力の無い自機が敵に押されても、車体が回らないことを確かめる（始めの向き）。
            test_.lookDemoHull = neonLook_.PlayerHullAngle();
            test_.lookDemoSelf = self;
            test_.lookDemoClock = std::chrono::steady_clock::now();
            // 5秒の間の内訳（CPU・GPU の区間ごとの時間）も書き出す（計測が使えるビルドだけ）。
            myEngine::RuntimeProfiler::Get().StartCapture(std::string(kAutoTestDirectory) + "/look_profile.csv", 60, 5);
        } else if (test_.lookDemoFrames != 0) {
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - test_.lookDemoClock).count();
            if (seconds >= 5.0) {
                std::ofstream(std::string(kAutoTestDirectory) + "/look_fps.json")
                    << "{\"fps\":" << static_cast<double>(test_.drawnFrames - test_.lookDemoFrames) / seconds
                    << ",\"alive\":" << CountAlive().total
                    << ",\"hullTurn\":" << std::fabs(std::remainder(neonLook_.PlayerHullAngle() - test_.lookDemoHull, myEngine::kTwoPi))
                    << ",\"pushed\":" << myEngine::Length(self - test_.lookDemoSelf) << "}\n";
                shoot("mass");
            }
        }
        break;
    default:
        break;
    }
    player.SetDemoInput(true, move, aim, false, false);
    return true;
}

void SurvivorRunController::UpdateTourAutoTest(float dt)
{
    // 各地点へまっすぐ進み、着いたら（または10秒で）止まってカメラが落ち着くのを待ち、画面を保存する。
    auto& player = *world_.resources.player_;
    test_.time += dt;
    test_.legTime += dt;
    const myEngine::Vector3 position = player.GetWorldPosition();
    const myEngine::Vector3 aim = position + myEngine::Vector3{6.0f, 0.0f, 0.0f};

    if (test_.captureQueued) {
        // 保存の要求は描画で写され、次の更新の初めに書き出されて空に戻る。
        if (!CanCapture()) {
            return;
        }
        test_.captureQueued = false;
        test_.settling = false;
        test_.legTime = 0.0f;
        ++test_.waypoint;
    }

    if (test_.waypoint >= kTourWaypoints.size()) {
        float minX = 0, minY = 0, maxX = 0, maxY = 0;
        arenacamera::ArenaBounds(world_.resources.stage_->GetBlocks(), minX, minY, maxX, maxY);
        std::ofstream(std::string(kAutoTestDirectory) + "/autotest.json")
            << "{\"completed\":true,\"arena\":[" << minX << "," << minY << "," << maxX << "," << maxY << "],\"halfView\":["
            << arenacamera::HalfViewHeight() * arenacamera::kAspect << "," << arenacamera::HalfViewHeight() << "],\"waypoints\":["
            << test_.log.str() << "],\"enemies\":" << world_.resources.enemyManager_->GetEnemyCount()
            << ",\"rivalActive\":" << (world_.gameplayQueries->IsRunRivalActive() ? "true" : "false")
            << ",\"menuOpen\":" << (IsPaused() ? "true" : "false")
            << ",\"playerDead\":" << (player.IsDead() ? "true" : "false") << ",\"seconds\":" << test_.time << "}\n";
        test_.mode = AutoTest::None;
        PostQuitMessage(0);
        return;
    }

    const AutoTestWaypoint& waypoint = kTourWaypoints[test_.waypoint];
    const myEngine::Vector3 offset{waypoint.target.x - position.x, waypoint.target.y - position.y, 0.0f};
    const float distance = myEngine::Length(offset);
    if (!test_.settling && (distance < 1.5f || test_.legTime > 10.0f)) {
        test_.settling = true;
        test_.legTime = 0.0f;
    }
    if (!test_.settling) {
        player.SetDemoInput(true, {offset.x / distance, offset.y / distance}, aim, false, false);
        return;
    }
    // 止まっている間は撃ち、主砲のまわりの熱の輪が画面に写るようにする。
    player.SetDemoInput(true, {0.0f, 0.0f}, aim, true, false);
    if (test_.legTime < 1.2f) {
        return;
    }
    const myEngine::Vector3 camera = world_.resources.camera->GetTranslate();
    if (test_.waypoint > 0) {
        test_.log << ",";
    }
    test_.log << "{\"name\":\"" << waypoint.name << "\",\"target\":[" << waypoint.target.x << "," << waypoint.target.y
                 << "],\"player\":[" << position.x << "," << position.y << "],\"camera\":[" << camera.x << "," << camera.y
                 << "],\"reached\":" << (distance < kAutoTestReachDistance ? "true" : "false")
                 << ",\"aimError\":" << MeasureAimRoundTripError() << ",\"heat\":" << player.GetHeat().GetHeat() << "}";
    RequestCapture(waypoint.name);
    test_.captureQueued = true;
}

void SurvivorRunController::UpdatePerfAutoTest(float dt)
{
    // 0〜15秒：敵を200体まで湧かせる（自機は中央で止まり、撃たない）。
    // 15〜35秒：散らばった場面を測る（敵はほぼ画面の外）。35秒から：画面の外の図形を2秒ごとに画面の中へ移し、
    // 自機は撃ち始める。45〜65秒：画面が敵で埋まった場面を測る。
    constexpr float kSpreadFrom = 15.0f, kSpreadTo = 35.0f, kCrowdFrom = 45.0f, kCrowdTo = 65.0f;
    auto& player = *world_.resources.player_;
    test_.time += dt;
    const myEngine::Vector3 position = player.GetWorldPosition();
    myEngine::Vector3 aim = position + myEngine::Vector3{6.0f, 0.0f, 0.0f};
    if (const ExpEnemy* nearest = world_.resources.enemyManager_->FindNearestEnemy(position, 30.0f)) {
        aim = nearest->GetWorldPosition();
    }
    player.SetDemoInput(true, {0.0f, 0.0f}, aim, test_.perfCrowded, false);
    if (test_.time >= kSpreadTo && (!test_.perfCrowded || std::fmod(test_.time - kSpreadTo, 2.0f) < dt)) {
        test_.perfCrowded = true;
        const myEngine::Vector3 camera = world_.resources.camera->GetTranslate();
        const float halfHeight = arenacamera::HalfViewHeight() - 1.5f;
        const float halfWidth = arenacamera::HalfViewHeight() * arenacamera::kAspect - 1.5f;
        std::uniform_real_distribution<float> x(camera.x - halfWidth, camera.x + halfWidth), y(camera.y - halfHeight, camera.y + halfHeight);
        for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead() || enemy->IsCombatRole() || enemy->GetType() == ExpEnemyType::Shooter) {
                continue;
            }
            const myEngine::Vector3 at = enemy->GetWorldPosition();
            if (std::abs(at.x - camera.x) <= halfWidth && std::abs(at.y - camera.y) <= halfHeight) {
                continue;
            }
            for (int attempt = 0; attempt < 8; ++attempt) {
                const myEngine::Vector3 target{x(random_), y(random_), at.z};
                const float dx = target.x - position.x, dy = target.y - position.y;
                if (dx * dx + dy * dy > 16.0f && !world_.resources.stage_->IsCollisionWithAnyBlock(target, 1.2f)) {
                    enemy->SetWorldPosition(target);
                    break;
                }
            }
        }
    }
    if (test_.time >= 30.0f && test_.nextCapture == 0 && CanCapture()) {
        RequestCapture("perf_spread");
        ++test_.nextCapture;
    }
    if (test_.time >= 60.0f && test_.nextCapture == 1 && CanCapture()) {
        RequestCapture("perf_crowd");
        ++test_.nextCapture;
    }

    // 1秒ごとに、その1秒の fps・敵の数・画面の中の敵の数を記録する。
    if (test_.time >= test_.perfNextSample) {
        test_.perfNextSample += 1.0f;
        const auto now = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(now - test_.sampleStart).count();
        const double fps = seconds > 0.0 ? static_cast<double>(test_.drawnFrames - test_.sampleFrames) / seconds : 0.0;
        test_.sampleStart = now;
        test_.sampleFrames = test_.drawnFrames;
        const myEngine::Vector3 camera = world_.resources.camera->GetTranslate();
        const float halfHeight = arenacamera::HalfViewHeight();
        const float halfWidth = halfHeight * arenacamera::kAspect;
        int alive = 0, onScreen = 0;
        for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead()) {
                continue;
            }
            ++alive;
            const myEngine::Vector3 at = enemy->GetWorldPosition();
            if (std::abs(at.x - camera.x) <= halfWidth && std::abs(at.y - camera.y) <= halfHeight) {
                ++onScreen;
            }
        }
        const float t = test_.time - 1.0f;
        const int phase = t >= kSpreadFrom && t < kSpreadTo ? 0 : t >= kCrowdFrom && t < kCrowdTo ? 1 : -1;
        if (phase >= 0) {
            SurvivorAutoTestState::PerfPhase& sum = test_.perfPhases[static_cast<size_t>(phase)];
            ++sum.samples;
            sum.fpsSum += fps;
            sum.fpsMin = (std::min)(sum.fpsMin, fps);
            sum.aliveSum += alive;
            sum.onScreenSum += onScreen;
        }
        test_.perfLog << (test_.perfLog.tellp() > 0 ? "," : "") << "{\"t\":" << static_cast<int>(t) << ",\"fps\":" << std::fixed << std::setprecision(1)
                 << fps << std::defaultfloat << ",\"alive\":" << alive << ",\"onScreen\":" << onScreen
                 << ",\"bullets\":" << world_.resources.bulletManager_->GetBulletCount() << "}";
    }

    if (test_.time < kCrowdTo + 0.5f || !CanCapture()) {
        return;
    }
    auto phaseJson = [](const char* name, const SurvivorAutoTestState::PerfPhase& sum) {
        std::ostringstream text;
        const double n = (std::max)(1, sum.samples);
        text << "{\"name\":\"" << name << "\",\"samples\":" << sum.samples << ",\"fpsAvg\":" << std::fixed << std::setprecision(1)
             << sum.fpsSum / n << ",\"fpsMin\":" << (sum.samples > 0 ? sum.fpsMin : 0.0) << ",\"aliveAvg\":" << sum.aliveSum / n
             << ",\"onScreenAvg\":" << sum.onScreenSum / n << "}";
        return text.str();
    };
    std::ofstream(std::string(kAutoTestDirectory) + "/perf.json")
        << "{\"completed\":true,\"phases\":[" << phaseJson("spread", test_.perfPhases[0]) << "," << phaseJson("crowd", test_.perfPhases[1])
        << "],\"separationMsAvg\":" << separation_.GetStats().AverageMilliseconds()
        << ",\"samples\":[" << test_.perfLog.str() << "]}\n";
    test_.mode = AutoTest::None;
    PostQuitMessage(0);
}

} // namespace gameplay
