#include "game/run/autotest/SurvivorLookDemo.h"
#include "RuntimeProfiler.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorNeonLook.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <nlohmann/json.hpp>

namespace gameplay {

namespace {
constexpr size_t kSquare = 0, kTriangle = 1, kPentagon = 2;
constexpr float kStartSeconds = 4.0f;
/// @brief 並べた敵の HP（撮っている間は倒れない）と、並べた敵かを見分ける HP。
constexpr int kTargetHp = 100000;
constexpr int kTargetMinHp = 50000;
constexpr int kBrawlHp = 24;
/// @brief 画面の座標（1280×720）を、写真の座標（1920×1080）にする倍率。
constexpr float kShotScale = 1.5f;
// 撃破を撮る、倒してからの秒と、写真の名前。
constexpr std::array<std::pair<float, const char*>, 5> kKillShots{{{0.05f, "05"}, {0.2f, "20"}, {0.4f, "40"}, {0.5f, "50"}, {0.6f, "60"}}};
constexpr double kMassSeconds = 5.0;

bool IsTarget(const ExpEnemy* enemy)
{
    return enemy && !enemy->IsDead() && enemy->GetHp() >= kTargetMinHp;
}
} // namespace

SurvivorLookDemo::SurvivorLookDemo(SurvivorRunParts& run, SurvivorTestShots& shots) : run_(run), shots_(shots)
{
    const auto after = [](float seconds) {
        return [seconds](float wait) {
            return wait >= seconds;
        };
    };
    const myEngine::Vector3 down{0.0f, -20.0f, 0.0f}, right{8.0f, 4.0f, 0.0f};
    const myEngine::Vector2 stop{};
    const auto& bullets = run_.world.resources.bulletManager_;
    scenes_ = {// 止まった敵・動く敵・動く塊・命中の瞬間・走る自機（車体と砲塔の向きの違いを見る）。
               {"static", down, stop, 0.0f,
                [this] {
                    PlaceRow();
                },
                after(1.0f)},
               {"move", down, stop, 0.0f,
                [this] {
                    Place({{kSquare, -13.0f, 7.0f}, {kTriangle, -6.0f, 9.0f}, {kPentagon, 5.0f, 9.0f}, {kSquare, 14.0f, 6.0f, 1.7f}}, true);
                },
                after(1.0f)},
               {"crowd", down, stop, 0.0f,
                [this] {
                    PlaceCrowd();
                },
                after(1.2f)},
               {"hit",
                {7.0f, 0.0f, 0.0f},
                stop,
                0.0f,
                [this] {
                    Place({{kSquare, 7.0f, 0.0f}, {kTriangle, -9.0f, 5.5f}, {kPentagon, 2.0f, 5.8f}}, false);
                },
                [this](float wait) {
                    return IsHit(wait);
                }},
               {"drive",
                {-8.0f, 6.0f, 0.0f},
                {0.9f, 0.45f},
                0.0f,
                [this] {
                    PlaceRow();
                },
                after(0.7f)},
               // 乱戦（副武器を全部動かす）と、乱戦の Q（弾がいちばん多く飛んでいる頃）。
               {"brawl", right, stop, 0.0f,
                [this] {
                    PlaceBrawl();
                },
                after(1.4f)},
               {"barrage", right, stop, 0.0f,
                [this] {
                    PressUltimate();
                },
                [&bullets](float wait) {
                    return (wait >= 0.25f && bullets->GetBulletCounts().player >= 6) || wait >= 0.9f;
                }},
               // 弾が増えた状態：3発以上が飛んでいる瞬間（来なければ6秒で撮る）。
               {"belt",
                {19.0f, 5.0f, 0.0f},
                stop,
                2.5f,
                [this] {
                    PlaceForBelt();
                },
                [&bullets](float wait) {
                    return (wait >= 0.8f && bullets->GetBulletCounts().player >= 3) || wait > 6.0f;
                }},
               // 撃破：3種類を1体ずつと、12体まとめて。
               {"", down, stop, 0.0f,
                [this] {
                    PlaceKillTargets(false);
                },
                [this](float wait) {
                    return CaptureKill(wait, "look_kill_");
                }},
               {"", down, stop, 0.0f,
                [this] {
                    PlaceKillTargets(true);
                },
                [this](float wait) {
                    return CaptureKill(wait, "look_killmany_");
                }},
               {"mass", down, stop, 0.0f,
                [this] {
                    PlaceMass();
                },
                [this](float wait) {
                    return MeasureMass(wait);
                }}};
}

bool SurvivorLookDemo::IsRequested()
{
    return GetEnvironmentVariableA("MYENGINE_SURVIVOR_LOOKDEMO", nullptr, 0) > 0;
}

void SurvivorLookDemo::Place(const std::vector<Target>& targets, bool chase)
{
    auto& resources = run_.world.resources;
    const myEngine::Vector3 self = resources.player_->GetWorldPosition();
    resources.enemyManager_->ClearRunActors();
    resources.bulletManager_->ClearAll();
    for (const Target& target : targets) {
        if (!run_.spawner.SpawnShape(survivorrun::kShapePrefabs[target.shape], self + myEngine::Vector3{target.x, target.y, 0.0f}, false)) {
            continue;
        }
        const auto& [acceleration, speed] = run_.config.shapeChase[target.shape];
        ExpEnemy* enemy = resources.enemyManager_->GetEnemyPtrs().back();
        enemy->GetChase().Set(chase ? acceleration : 0.0f, chase ? speed : 0.0f);
        enemy->SetHp(kTargetHp);
        enemy->SetSizeScale(target.scale);
    }
}

void SurvivorLookDemo::PlaceRow()
{
    Place({{kSquare, -9.0f, 5.5f}, {kTriangle, -3.5f, 6.0f}, {kPentagon, 2.0f, 5.8f}, {kSquare, 8.5f, 5.0f, 1.7f}}, false);
}

void SurvivorLookDemo::PlaceCrowd()
{
    std::vector<Target> crowd;
    for (int i = 0; i < 45; ++i) {
        crowd.push_back({static_cast<size_t>(i % 3), 9.0f + static_cast<float>(i % 7) * 1.6f, 1.0f + static_cast<float>(i / 7) * 1.5f});
    }
    Place(crowd, true);
}

void SurvivorLookDemo::PlaceBrawl()
{
    std::vector<Target> ring;
    for (int i = 0; i < 40; ++i) {
        const float angle = static_cast<float>(i) * 2.399f;
        const float radius = 4.0f + static_cast<float>(i) * 0.2f;
        ring.push_back(
            {static_cast<size_t>(i % 3), std::cos(angle) * radius * 1.4f, std::sin(angle) * radius * 0.8f, i == 20 ? 1.7f : 1.0f});
    }
    Place(ring, true);
    // 乱戦では倒せる HP にし、副武器を全部3段で動かす。
    for (ExpEnemy* enemy : run_.world.resources.enemyManager_->GetEnemyPtrs()) {
        enemy->SetHp(kBrawlHp);
    }
    run_.hero.SetAllSubWeaponTiers(3);
}

void SurvivorLookDemo::PressUltimate()
{
    run_.hero.SetUltimateRatio(1.0f);
    run_.options.ultimatePress = true;
}

void SurvivorLookDemo::PlaceForBelt()
{
    // 弾帯を最大にし、離れた敵へ続けて撃つ。
    Place({{kSquare, 19.0f, 5.0f}, {kTriangle, 19.5f, -1.0f}, {kPentagon, 18.0f, 9.0f}}, false);
    run_.hero.SetAllSubWeaponTiers(0);
    run_.hero.Build().SetSkillTier(survivor::HeroSkill::AmmoBelt, 5);
}

void SurvivorLookDemo::PlaceKillTargets(bool many)
{
    run_.hero.Build().SetSkillTier(survivor::HeroSkill::AmmoBelt, 0);
    std::vector<Target> targets{{kSquare, -10.0f, 5.5f}, {kTriangle, 0.0f, 7.0f}, {kPentagon, 10.0f, 5.5f}};
    if (many) {
        targets.clear();
        for (int i = 0; i < 12; ++i) {
            targets.push_back(
                {static_cast<size_t>(i % 3), -9.0f + static_cast<float>(i % 4) * 6.0f, 4.0f + static_cast<float>(i / 4) * 3.0f});
        }
    }
    Place(targets, false);
    killAt_ = -1.0f;
    killShot_ = 0;
}

void SurvivorLookDemo::PlaceMass()
{
    std::vector<Target> mass;
    for (int i = 0; i < 160; ++i) {
        mass.push_back(
            {static_cast<size_t>(i % 3), -19.5f + static_cast<float>(i % 16) * 2.6f, -10.4f + static_cast<float>(i / 16) * 2.3f});
    }
    Place(mass, true);
    run_.hero.Build().SetSkillTier(survivor::HeroSkill::AmmoBelt, 0);
}

bool SurvivorLookDemo::IsHit(float wait)
{
    // 当たった直後（0.05秒）を撮る。
    int lowest = kTargetHp;
    for (const ExpEnemy* enemy : run_.world.resources.enemyManager_->GetEnemyPtrs()) {
        if (IsTarget(enemy)) {
            lowest = (std::min)(lowest, enemy->GetHp());
        }
    }
    if (lowest == kTargetHp) {
        hitAt_ = run_.state.elapsed;
    }
    return (lowest < kTargetHp && run_.state.elapsed >= hitAt_ + 0.05f) || wait > 6.0f;
}

bool SurvivorLookDemo::CaptureKill(float wait, const std::string& prefix)
{
    if (killAt_ < 0.0f) {
        if (wait >= 0.5f) {
            killAt_ = run_.state.elapsed;
            const myEngine::Vector3 self = run_.world.resources.player_->GetWorldPosition();
            for (ExpEnemy* enemy : run_.world.resources.enemyManager_->GetEnemyPtrs()) {
                if (IsTarget(enemy)) {
                    enemy->SetHp(1);
                    enemy->TakeDirectionalDamage(1, self);
                }
            }
        }
        return false;
    }
    if (!shots_.CanTake()) {
        return false;
    }
    if (killShot_ >= kKillShots.size()) {
        return true;
    }
    if (run_.state.elapsed - killAt_ >= kKillShots[killShot_].first) {
        shots_.Take(prefix + kKillShots[killShot_].second);
        ++killShot_;
    }
    return false;
}

bool SurvivorLookDemo::MeasureMass(float wait)
{
    const myEngine::Vector3 self = run_.world.resources.player_->GetWorldPosition();
    const float hull = run_.look.PlayerHullAngle();
    if (massFrames_ == 0) {
        if (wait >= 2.0f) {
            massFrames_ = run_.options.drawnFrames;
            // 入力の無い自機が敵に押されても、車体が回らないことを確かめる（始めの向き）。
            massHull_ = hull;
            massSelf_ = self;
            massClock_ = std::chrono::steady_clock::now();
            // 5秒の間の内訳（CPU・GPU の区間ごとの時間）も書き出す（計測が使えるビルドだけ）。
            myEngine::RuntimeProfiler::Get().StartCapture(std::string(survivorrun::kAutoTestDirectory) + "/look_profile.csv", 60, 5);
        }
        return false;
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - massClock_).count();
    if (seconds < kMassSeconds) {
        return false;
    }
    const nlohmann::json root{{"fps", static_cast<double>(run_.options.drawnFrames - massFrames_) / seconds},
                              {"alive", run_.spawner.CountAlive().total},
                              {"hullTurn", std::fabs(std::remainder(hull - massHull_, myEngine::kTwoPi))},
                              {"pushed", myEngine::Length(self - massSelf_)}};
    WriteTestFile("look_fps.json", root.dump());
    return true;
}

void SurvivorLookDemo::Shoot(const std::string& name)
{
    nlohmann::json places = nlohmann::json::array();
    for (const ExpEnemy* enemy : run_.world.resources.enemyManager_->GetEnemyPtrs()) {
        if (IsTarget(enemy)) {
            const myEngine::Vector2 at = run_.world.gameplayHud->WorldToScreen(enemy->GetWorldPosition());
            places.push_back({{"x", at.x * kShotScale},
                              {"y", at.y * kShotScale},
                              {"type", static_cast<int>(enemy->GetType())},
                              {"scale", enemy->GetSizeScale()}});
        }
    }
    WriteTestFile("look_" + name + ".json", places.dump());
    shots_.Take("look_" + name);
}

bool SurvivorLookDemo::Update()
{
    // 出撃して4秒から、自機を止めて順に並べて撮る。
    if (scene_ >= scenes_.size() || run_.state.elapsed < kStartSeconds || run_.isPaused()) {
        return false;
    }
    auto& player = *run_.world.resources.player_;
    const Scene& scene = scenes_[scene_];
    player.GetControls().SetDemoInput(true, scene.move, player.GetWorldPosition() + scene.aim, false, false);
    const float wait = run_.state.elapsed - at_;
    if (!placed_) {
        if (shots_.CanTake() && wait >= scene.pause) {
            scene.place();
            placed_ = true;
            at_ = run_.state.elapsed;
        }
    } else if (scene.ready(wait)) {
        if (const std::string name = scene.name; !name.empty()) {
            Shoot(name);
        }
        placed_ = false;
        ++scene_;
    }
    return true;
}

} // namespace gameplay
