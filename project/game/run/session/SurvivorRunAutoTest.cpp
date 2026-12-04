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

// 育つ戦車の試作の自動確認（区画・四隅・200体の fps）。MYENGINE_SURVIVOR_AUTOTEST で動き、結果を書いて終了する。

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
// 区画の自動確認で画面を保存する時刻（秒）。
constexpr std::array<float, 3> kSectorCaptureSeconds{30.0f, 125.0f, 183.0f};
// 区画の自動確認が出口へ向かい始める時刻（秒）。
constexpr float kSectorAutoTestExitSeconds = 240.0f;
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

void SurvivorRunController::RequestCapture(const std::string& name)
{
    if (world_.run.tankRunCapturePath_.empty()) {
        world_.run.tankRunCapturePath_ = std::string(kAutoTestDirectory) + "/" + name + ".png";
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
        autoLookDemoAt_ = elapsed_;
        ++autoLookDemoState_;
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
        ++autoLookDemoState_;
    };
    myEngine::Vector3 aim = self + myEngine::Vector3{0.0f, -20.0f, 0.0f};
    myEngine::Vector2 move{0.0f, 0.0f};
    const bool ready = world_.run.tankRunCapturePath_.empty();
    const float wait = elapsed_ - autoLookDemoAt_;
    const std::vector<Demo> row{{"Square", -9.0f, 5.5f, 1.0f}, {"Triangle", -3.5f, 6.0f, 1.0f}, {"Pentagon", 2.0f, 5.8f, 1.0f}, {"Square", 8.5f, 5.0f, 1.7f}};
    std::vector<Demo> crowd;
    for (int i = 0; i < 45; ++i) {
        crowd.push_back({i % 3 == 0 ? "Square" : i % 3 == 1 ? "Triangle" : "Pentagon", 9.0f + static_cast<float>(i % 7) * 1.6f,
                         1.0f + static_cast<float>(i / 7) * 1.5f, 1.0f});
    }
    switch (autoLookDemoState_) {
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
            autoLookDemoHitAt_ = elapsed_;
        }
        if ((lowest < 100000 && elapsed_ >= autoLookDemoHitAt_ + 0.05f) || wait > 6.0f) {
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
            subWeaponTiers_.fill(3);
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
            ultimateCharge_ = Hero().ultimateCharge;
            autoUltimatePress_ = true;
            autoLookDemoAt_ = elapsed_;
            ++autoLookDemoState_;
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
            subWeaponTiers_.fill(0);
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
            if (autoLookDemoState_ == 16) {
                targets = {{"Square", -10.0f, 5.5f, 1.0f}, {"Triangle", 0.0f, 7.0f, 1.0f}, {"Pentagon", 10.0f, 5.5f, 1.0f}};
            } else {
                for (int i = 0; i < 12; ++i) {
                    targets.push_back({i % 3 == 0 ? "Square" : i % 3 == 1 ? "Triangle" : "Pentagon", -9.0f + static_cast<float>(i % 4) * 6.0f,
                                       4.0f + static_cast<float>(i / 4) * 3.0f, 1.0f});
                }
            }
            place(targets, false);
            autoLookDemoKillAt_ = -1.0f;
            autoLookDemoShot_ = 0;
        }
        break;
    case 17:
    case 19: {
        // 並べて0.5秒後に倒し、0.05・0.2・0.4・0.5・0.6秒を続けて撮る。
        if (autoLookDemoKillAt_ < 0.0f) {
            if (wait >= 0.5f) {
                autoLookDemoKillAt_ = elapsed_;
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
        if (autoLookDemoShot_ < static_cast<int>(kShots.size())) {
            const size_t index = static_cast<size_t>(autoLookDemoShot_);
            if (elapsed_ - autoLookDemoKillAt_ >= kShots[index] && ready) {
                RequestCapture(std::string(autoLookDemoState_ == 17 ? "look_kill_" : "look_killmany_") + kNames[index]);
                ++autoLookDemoShot_;
            }
        } else if (ready) {
            ++autoLookDemoState_;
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
        if (wait >= 2.0f && autoLookDemoFrames_ == 0) {
            autoLookDemoFrames_ = drawnFrames_;
            // 入力の無い自機が敵に押されても、車体が回らないことを確かめる（始めの向き）。
            autoLookDemoHull_ = tankHullAngle_;
            autoLookDemoSelf_ = self;
            autoLookDemoClock_ = std::chrono::steady_clock::now();
            // 5秒の間の内訳（CPU・GPU の区間ごとの時間）も書き出す（計測が使えるビルドだけ）。
            myEngine::RuntimeProfiler::Get().StartCapture(std::string(kAutoTestDirectory) + "/look_profile.csv", 60, 5);
        } else if (autoLookDemoFrames_ != 0) {
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - autoLookDemoClock_).count();
            if (seconds >= 5.0) {
                std::ofstream(std::string(kAutoTestDirectory) + "/look_fps.json")
                    << "{\"fps\":" << static_cast<double>(drawnFrames_ - autoLookDemoFrames_) / seconds << ",\"alive\":" << CountAlive().total
                    << ",\"hullTurn\":" << std::fabs(std::remainder(tankHullAngle_ - autoLookDemoHull_, 6.2831853f))
                    << ",\"pushed\":" << myEngine::Length(self - autoLookDemoSelf_) << "}\n";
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

void SurvivorRunController::UpdateSectorAutoTest(float dt)
{
    // 部屋の中央の周りを回りながら近い敵を撃ち続け、近くの欠片は拾いに行く。4:00 を過ぎたら出口へ向かう
    // （レベルの曲線を4分で確かめるため、出口が開いてもすぐには入らない）。自機は無敵。
    auto& player = *world_.resources.player_;
    // 速さの確認では、出撃した後のボットは何もしない（止まったまま）。
    if (speedTest_ && !baseScreenOpen_ && hero_ >= 0) {
        // 自機は右へ全力で走る（最高速度を測る）。右の端に近づいたら左へ戻る。
        const float x = player.GetWorldPosition().x;
        if (x > kSpawnMaxX - 8.0f) {
            autoSpeedTestLeft_ = true;
        } else if (x < kSpawnMinX + 8.0f) {
            autoSpeedTestLeft_ = false;
        }
        player.SetDemoInput(true, {autoSpeedTestLeft_ ? -1.0f : 1.0f, 0.0f}, player.GetWorldPosition() + myEngine::Vector3{6.0f, 0.0f, 0.0f}, false, false);
        return;
    }
    // 戦闘中のレベルアップの3択（計画書 p7 の E3）：1つ目を選ぶ。最初の1回は画面を保存してから。
    if (heroLevelUpOpen_) {
        if (!world_.run.tankRunCapturePath_.empty()) {
            return;
        }
        // 新しい強化の画面（計画書 p9 の L1）：入力を受けない間と、プレビューが動き出すまで少し待つ（最初の数回は長め）。
        if (LevelUpScreenOn() && !levelUpScreen_.IsClosing() && levelUpScreen_.GetAge() < (heroLevelUpLog_.size() < 3 ? 2.0f : 0.4f)) {
            return;
        }
        if (heroLevelUpLog_.empty() && !autoLevelUpCaptured_) {
            autoLevelUpCaptured_ = true;
            RequestCapture("hero_levelup");
            return;
        }
        // 新しい強化の画面（計画書 p9 の L1）：始めの4回は、選ぶ札を替えて画面を保存する。
        // MYENGINE_SURVIVOR_PREVIEWS=1 なら、最初の画面で全部のプレビューを1つずつ保存する。
        if (LevelUpScreenOn() && !levelUpScreen_.IsClosing()) {
            if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_PREVIEWS", nullptr, 0) > 0 &&
                autoPreviewNext_ < SurvivorLevelUpScreen::IconNames().size()) {
                const std::string& key = SurvivorLevelUpScreen::IconNames()[autoPreviewNext_++];
                levelUpScreen_.ShowPreview(key, 5, autoPreviewNext_ % 2 == 0, 3.2f);
                RequestCapture("preview_" + key);
                return;
            }
            if (autoLevelUpShots_ <= heroLevelUpLog_.size() && heroLevelUpLog_.size() >= 1 && heroLevelUpLog_.size() <= 4) {
                autoLevelUpShots_ = heroLevelUpLog_.size() + 1;
                levelUpScreen_.Select(heroLevelUpLog_.size() % 3);
                levelUpScreen_.ShowPreview(OfferCard(heroLevelUpOffers_[levelUpScreen_.GetSelected()]).icon, 3, false, 2.0f);
                RequestCapture("hero_levelup_" + std::to_string(heroLevelUpLog_.size() + 1));
                return;
            }
        }
        // 主武器の強化（E5 の拡散連射は7段）、次に副武器（E4）を確かめるため、並んでいればその順に選ぶ。
        // MYENGINE_SURVIVOR_PICK=perk なら、パークを先に選ぶ（パークの段と埋め草を確かめる。計画書 p8 の F1）。
        wchar_t pickMode[8]{};
        const bool pickSet = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_PICK", pickMode, 8) > 0;
        const bool perkFirst = pickSet && std::wstring(pickMode) == L"perk";
        // MYENGINE_SURVIVOR_PICK=skill なら、専用スキルを先に選ぶ（計画書 p8 の F2）。
        const bool skillFirst = pickSet && std::wstring(pickMode) == L"skill";
        // MYENGINE_SURVIVOR_PICK=newsub なら、F3 で足した副武器（迫撃砲・随伴機・火炎放射・衝撃の輪）を先に選ぶ。
        const bool newSubFirst = pickSet && std::wstring(pickMode) == L"newsub";
        // MYENGINE_SURVIVOR_PICK=newperk なら、F4 で足したパーク（会心・大きさ・経験値・反応装甲・予備の動力）を先に選ぶ。
        const bool newPerkFirst = pickSet && std::wstring(pickMode) == L"newperk";
        size_t pick = 0;
        int best = 0;
        for (size_t i = 0; i < heroLevelUpOffers_.size(); ++i) {
            const ShopOffer& offer = heroLevelUpOffers_[i];
            const bool perk = !offer.upgrade && !offer.sub && !offer.skill && offer.filler == Filler::None;
            const bool newSub = offer.sub && offer.index >= static_cast<int>(survivor::SubWeapon::Mortar);
            const bool newPerk = perk && offer.index >= static_cast<int>(survivor::PerkId::Crit);
            const int score = (perkFirst && perk) || (skillFirst && offer.skill) || (newSubFirst && newSub) || (newPerkFirst && newPerk) ? 3
                              : offer.upgrade && offer.index == 0                                          ? 2
                              : offer.sub                                                                  ? 1
                                                                                                           : 0;
            if (score > best) {
                best = score;
                pick = i;
            }
        }
        // 新しい強化の画面では、決めてから閉じる演出（計画書 p9 の L2）を通す。途中の画面を1回保存する。
        if (LevelUpScreenOn()) {
            if (!levelUpScreen_.IsClosing()) {
                levelUpScreen_.Pick(pick);
            } else if (LevelUpEffectOn() && !autoLevelUpCloseCaptured_ && heroLevelUpLog_.size() >= 1 && levelUpScreen_.GetClosing() >= 0.12f) {
                autoLevelUpCloseCaptured_ = true;
                RequestCapture("hero_levelup_close");
            }
            return;
        }
        ChooseHeroLevelUp(pick);
        if (heroLevelUpOpen_) {
            RefreshHeroLevelUp();
        }
        return;
    }
    // レベルアップの瞬間の輪（計画書 p9 の L2）を1回保存する。
    if (levelUpDelay_ > 0.0f && levelUpBurstAge_ >= 0.12f && !autoLevelUpBurstCaptured_ && world_.run.tankRunCapturePath_.empty()) {
        autoLevelUpBurstCaptured_ = true;
        RequestCapture("hero_levelup_burst");
    }
    // 時間割の出来事（E6）：起きた1.5秒後に画面を保存する（timeline_1.png から順に）。
    if (timelineEvents_ > autoTimelineSeen_) {
        autoTimelineSeen_ = timelineEvents_;
        autoTimelineCaptureAt_ = elapsed_ + 1.5f;
    }
    if (autoTimelineCaptureAt_ >= 0.0f && elapsed_ >= autoTimelineCaptureAt_ && world_.run.tankRunCapturePath_.empty()) {
        autoTimelineCaptureAt_ = -1.0f;
        RequestCapture("timeline_" + std::to_string(autoTimelineSeen_));
        return;
    }
    // MYENGINE_SURVIVOR_HEALDEMO=1：出撃して5秒で、自機の左上に小さいスパナ、右上に中ボスのスパナを置く（まだ敵の少ない所で見た目を確かめる）。
    if (!autoHealDemoDone_ && !baseScreenOpen_ && elapsed_ >= 5.0f) {
        autoHealDemoDone_ = true;
        if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_HEALDEMO", nullptr, 0) > 0) {
            const myEngine::Vector3 self = world_.resources.player_->GetWorldPosition();
            healPickups_.push_back({self + myEngine::Vector3{-7.0f, 4.0f, 0.0f}, 0.0f, false});
            healPickups_.push_back({self + myEngine::Vector3{7.0f, 4.0f, 0.0f}, 0.0f, true});
        }
    }
    // MYENGINE_SURVIVOR_LOOKDEMO=1：見た目を測るための写真（計画書 p10 の13章）。
    if (autoLookDemoState_ < 22 && !baseScreenOpen_ && GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_LOOKDEMO", nullptr, 0) > 0 && UpdateLookDemo()) {
        return;
    }
    // 自機の上の数字（計画書 p9 の H3）：被弾・回復・立ち直りが初めて出たら、少し後に一度ずつ画面を保存する。
    if (HurtNumbers() && world_.run.tankRunCapturePath_.empty()) {
        auto shown = [&](SurvivorPlayerNumbers::Kind kind, bool& captured, const char* name) {
            const float age = playerNumbers_.GetNewestAge(kind);
            if (captured || age < 0.06f || age > 0.25f) {
                return false;
            }
            captured = true;
            RequestCapture(name);
            return true;
        };
        if (shown(SurvivorPlayerNumbers::Kind::Hurt, autoHurtCaptured_, "number_hurt") ||
            shown(SurvivorPlayerNumbers::Kind::Heal, autoHealNumberCaptured_, "number_heal") ||
            shown(SurvivorPlayerNumbers::Kind::Revive, autoReviveCaptured_, "number_revive")) {
            return;
        }
    }
    // スパナ（計画書 p8 の F5）が初めて落ちたら、少し後に一度だけ画面を保存する。
    if (!autoHealPickupCaptured_ && !healPickups_.empty() && healPickups_.front().age >= 0.6f && world_.run.tankRunCapturePath_.empty()) {
        autoHealPickupCaptured_ = true;
        RequestCapture("heal_pickup");
        return;
    }
    // 副武器が2つ以上動き出したら、一度だけ画面を保存する（出撃して15秒たってから。MYENGINE_SURVIVOR_SUBS で始めから持つときも、拠点の画面を撮らない）。
    if (!autoSubWeaponCaptured_ && !baseScreenOpen_ && elapsed_ >= 15.0f && world_.run.tankRunCapturePath_.empty() &&
        std::count_if(subWeaponTiers_.begin(), subWeaponTiers_.end(), [](int tier) { return tier > 0; }) >= 2) {
        autoSubWeaponCaptured_ = true;
        RequestCapture("hero_subweapons");
        return;
    }
    // 拠点の画面：画面を保存し、4つ目の武器を3つ目の枠へ入れてから元に戻し（入れ替えの確認）、作る・進化を1回ずつ試して
    // 派生の木の画面を保存し、出撃する。区画の時間は進めない。
    if (baseScreenOpen_) {
        if (!world_.run.tankRunCapturePath_.empty()) {
            return;
        }
        // 機体の遊び方の拠点（K6）：画面を保存し、解放ポイントを足して最初の候補の機体を解放してみてから、
        // 決めた機体（設定の start か MYENGINE_SURVIVOR_HERO）を選び直して画面を保存し、出撃する。
        auto click = [this](const SurvivorItemScreen::Hit& hit) {
            const myEngine::Vector2 at = itemScreen_.CenterOf(hit);
            DriveScreenPointer(at, false, false, 0);
            DriveScreenPointer(at, true, false, 0);
            DriveScreenPointer(at, false, false, 0);
        };
        const std::string start = config_.heroes.start;
        if (autoHeroBaseState_ == 0) {
            RequestCapture("hero_select");
            autoHeroBaseState_ = 1;
        } else if (autoHeroBaseState_ == 1) {
            const std::vector<int> candidates = survivor::HeroUnlockCandidates(heroSave_, config_.heroes.heroes);
            if (!candidates.empty()) {
                const survivor::HeroDefinition& target = config_.heroes.heroes[static_cast<size_t>(candidates.front())];
                heroSave_.points = (std::max)(heroSave_.points, target.unlockCost);
                const std::vector<int> order = HeroCardOrder();
                const auto card = std::find(order.begin(), order.end(), candidates.front());
                if (card != order.end()) {
                    click({SurvivorItemScreen::Zone::Card, static_cast<int>(card - order.begin())});
                    click({SurvivorItemScreen::Zone::Button, 1});
                }
                autoUnlockOk_ = survivor::IsHeroUnlocked(heroSave_, target) && heroSave_.points == 0;
            }
            // 決めた機体を選び直す（解放で選び替わったので）。
            const std::vector<int> order = HeroCardOrder();
            const int wanted = survivor::FindHero(config_.heroes.heroes, start);
            const auto card = std::find(order.begin(), order.end(), wanted);
            if (card != order.end()) {
                click({SurvivorItemScreen::Zone::Card, static_cast<int>(card - order.begin())});
            }
            RequestCapture("hero_select_after");
            autoHeroBaseState_ = 2;
        } else {
            click({SurvivorItemScreen::Zone::Button, 0});
        }
        return;
    }
    // 休憩部屋：画面を保存し、袋のチップ枠のある武器を3つ目の枠へ付け替え、チップを付けて外して付け直し、
    // チップを1つ売り、四角の素材を全部売り、袋の武器を1つ捨ててから、もう一度画面を保存して帰る。
    if (restRoomOpen_) {
        if (!world_.run.tankRunCapturePath_.empty()) {
            return;
        }
        if (autoRestState_ == 0) {
            RequestCapture("wave_break");
            autoRestState_ = 1;
        } else if ((autoRestState_ == 1 || autoRestState_ == 4)) {
            // 機体の遊び方の波の間（ショップ）：修理を押せれば押し（体力の決まりの確認で傷が付いている）、
            // 買える物を安い順に買い、残りが多ければ3回まで引き直してまた買う。画面を保存する（波の間ごとに毎回）。
            auto click = [this](const SurvivorItemScreen::Hit& hit) {
                const myEngine::Vector2 at = itemScreen_.CenterOf(hit);
                DriveScreenPointer(at, false, false, 0);
                DriveScreenPointer(at, true, false, 0);
                DriveScreenPointer(at, false, false, 0);
            };
            click({SurvivorItemScreen::Zone::Button, 2});
            auto buyAll = [&] {
                for (int guard = 0; guard < 12; ++guard) {
                    int cheapest = -1;
                    for (size_t i = 0; i < shopOffers_.size(); ++i) {
                        const int price = OfferPrice(shopOffers_[i]);
                        if (price <= bag_.money && (cheapest < 0 || price < OfferPrice(shopOffers_[static_cast<size_t>(cheapest)]))) {
                            cheapest = static_cast<int>(i);
                        }
                    }
                    if (cheapest < 0) {
                        return;
                    }
                    click({SurvivorItemScreen::Zone::Grid, cheapest});
                }
            };
            buyAll();
            for (int reroll = 0; reroll < 3 && bag_.money >= RerollPrice() + 150; ++reroll) {
                click({SurvivorItemScreen::Zone::Button, 3});
                buyAll();
            }
            RequestCapture("wave_break_after");
            autoRestState_ = 2;
        } else if (autoRestState_ == 2 || autoRestState_ == 4) {
            // 3ステージを通す確認では、ボスステージまで「次へ進む」、ボスを倒した後の休憩部屋で帰る。ボタンを押して進む。
            const bool next = autoFullRun_ && !IsBossStage();
            const myEngine::Vector2 button = itemScreen_.CenterOf({SurvivorItemScreen::Zone::Button, next ? 1 : 0});
            autoRestState_ = next ? 4 : 3;
            DriveScreenPointer(button, false, false, 0);
            DriveScreenPointer(button, true, false, 0);
            DriveScreenPointer(button, false, false, 0);
        }
        return;
    }
    autoTestTime_ += dt;
    const myEngine::Vector3 position = player.GetWorldPosition();
    myEngine::Vector3 aim = position + myEngine::Vector3{6.0f, 0.0f, 0.0f};
    if (const ExpEnemy* nearest = world_.resources.enemyManager_->FindNearestEnemy(position, 30.0f)) {
        aim = nearest->GetWorldPosition();
    }
    // 宿敵がいて近ければ、宿敵を撃つ。
    if (IsRivalActive()) {
        const myEngine::Vector3 rival = world_.resources.enemy_->GetWorldPosition();
        if (myEngine::Length(myEngine::Vector3{rival.x - position.x, rival.y - position.y, 0.0f}) < 30.0f) {
            aim = rival;
        }
    }
    myEngine::Vector3 goal{};
    myEngine::Vector3 shard{};
    if (IsRivalActive()) {
        // 宿敵がいる間は、宿敵から8ほど離れた位置へ寄る。
        const myEngine::Vector3 rival = world_.resources.enemy_->GetWorldPosition();
        myEngine::Vector3 away{position.x - rival.x, position.y - rival.y, 0.0f};
        const float distance = myEngine::Length(away);
        goal = distance > 0.1f ? rival + away * (8.0f / distance) : rival;
    } else if (FindNearestHeal(position, 14.0f, shard)) {
        // スパナ（計画書 p8 の F5）は欠片より先に拾いに行く。
        goal = shard;
    } else if (pickups_.FindNearest(position, 12.0f, shard)) {
        goal = shard;
    } else {
        const float angle = autoTestTime_ * 0.35f;
        goal = {44.0f + std::cos(angle) * 18.0f, 28.0f + std::sin(angle) * 11.0f, 0.0f};
    }
    myEngine::Vector3 move{goal.x - position.x, goal.y - position.y, 0.0f};
    const float length = myEngine::Length(move);
    move = length > 0.5f ? move / length : myEngine::Vector3{};
    // トゲ：5秒で一度、自機のすぐ横に四角を置き、すぐにトゲの判定をして壊れるかを見る
    // （同じフレームの体当たりや弾で壊れる前に確かめる）。
    if (player.HasSpikes() && autoSpikeProbe_ == 0 && autoTestTime_ >= 5.0f) {
        const myEngine::Vector3 beside = position + myEngine::Vector3{0.0f, -(player.GetRadius() + 0.5f), 0.0f};
        const int before = spikeKills_;
        if (SpawnShape("Square", beside, false)) {
            UpdateSpikes();
            autoSpikeProbe_ = spikeKills_ > before ? 2 : 3;
        } else {
            autoSpikeProbe_ = -1;
        }
    }
    // 3秒ごとに1回ダッシュする（衝撃放電・推進器の確認）。
    const bool dash = false;
    // 誘導：誘導の武器を構えている間、自機の弾の向きが飛んでいる途中で変わった回数を数える。
    if (const survivor::WeaponDefinition* weapon = ActiveWeapon(); weapon && weapon->homingPower > 0.0f) {
        for (const Bullet* bullet : world_.resources.bulletManager_->GetBulletPtrs()) {
            if (!bullet || bullet->IsDead() || bullet->GetOwner() != kPlayer || myEngine::Length(bullet->GetMove()) < 0.001f) {
                continue;
            }
            const myEngine::Vector3 direction = myEngine::Normalize(bullet->GetMove());
            const auto [entry, added] = autoHomingDirections_.try_emplace(bullet->GetCollisionId(), direction);
            if (!added && myEngine::Length(entry->second - direction) > 0.002f) {
                ++autoHomingTurns_;
            }
            entry->second = direction;
        }
    } else {
        autoHomingDirections_.clear();
    }
    // 調整パネル：ステージ1の8秒から1秒だけ開いて、画面を保存する（止めない）。
    if (stage_ == 0) {
        const bool show = elapsed_ >= 8.0f && elapsed_ < 9.0f;
        tuningPause_ = false;
        tuningOpen_ = show;
        if (show && !autoTuningCaptured_ && elapsed_ >= 8.5f && world_.run.tankRunCapturePath_.empty()) {
            RequestCapture("tuning");
            autoTuningCaptured_ = true;
        }
    }
    // 機体（計画書 p4 の K0）：Q はゲージが満タンになったら押す（次の更新で使う）。
    autoUltimatePress_ = ultimateCharge_ >= Hero().ultimateCharge;
    // 体力の決まり（H6・H7）：5秒で一度だけ無敵を外し、同じ相手から2回・別の相手から2回当てて、1回の上限・同じ相手の間隔・
    // 1秒の上限で削られるか、傷の分だけ HP が戻らないかを見る。
    if (!autoHealthChecked_ && autoTestTime_ >= 5.0f) {
        autoHealthChecked_ = true;
        ApplyHeroHealthRules();
        const int maxHp = player.GetMaxHp();
        player.HealRunPlayer(maxHp);
        player.SetDebugNoDamage(false);
        std::array<int, 4> taken{};
        const std::array<std::pair<uint64_t, uint32_t>, 4> hits{{{0xA1, 1000}, {0xA1, 5}, {0xA2, 1000}, {0xA3, 5}}};
        for (size_t i = 0; i < hits.size(); ++i) {
            const int before = player.GetHp();
            player.TakeSurvivorHit(hits[i].first, hits[i].second);
            taken[i] = before - player.GetHp();
        }
        player.SetDebugNoDamage(true);
        const int wound = player.GetSurvivorWound();
        player.HealRunPlayer(maxHp);
        autoHealthCheck_ << "{\"maxHp\":" << maxHp << ",\"taken\":[" << taken[0] << "," << taken[1] << "," << taken[2] << ","
                         << taken[3] << "],\"wound\":" << wound << ",\"hpAfterHeal\":" << player.GetHp() << "}";
    }
    // 技の画面：弾幕を、効いている途中で1回保存する。
    if (world_.run.tankRunCapturePath_.empty() && !autoBarrageCaptured_ && barrageTimer_ > 0.0f && barrageTimer_ < 3.0f) {
        RequestCapture("hero_barrage");
        autoBarrageCaptured_ = true;
    }
    // 動こうとしている間（目標が遠い）だけ、動いた距離を足す。
    if (dt > 0.0f && autoTestTime_ > 1.0f && length > 2.0f) {
        const float distance = myEngine::Length(myEngine::Vector3{position.x - autoLastPosition_.x, position.y - autoLastPosition_.y, 0.0f});
        // 部屋を移ったときの飛びは数えない。
        if (distance < dt * 100.0f) {
            autoMoveDistance_ += distance;
            autoMoveSeconds_ += dt;
            if (autoPlayerSpeeds_.size() < 100000) {
                autoPlayerSpeeds_.push_back(distance / dt);
            }
        }
    }
    autoLastPosition_ = position;
    // 図形の速さ（寄ってくる四角・三角・五角）。資源・大きな跳び（押し飛ばし）は除く。
    if (dt > 0.0f) {
        std::unordered_map<uint64_t, myEngine::Vector3> seen;
        for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead() || enemy->IsRunResource()) {
                continue;
            }
            const ExpEnemyType type = enemy->GetType();
            const int kind = type == ExpEnemyType::Square ? 0 : type == ExpEnemyType::Triangle ? 1 : type == ExpEnemyType::Pentagon ? 2 : -1;
            const myEngine::Vector3 p = enemy->GetWorldPosition();
            if (const auto last = autoEnemyLast_.find(enemy->GetCollisionId()); kind >= 0 && last != autoEnemyLast_.end()) {
                const float speed = myEngine::Length(myEngine::Vector3{p.x - last->second.x, p.y - last->second.y, 0.0f}) / dt;
                auto& list = autoShapeSpeeds_[static_cast<size_t>(kind)];
                if (speed < 60.0f && list.size() < 200000) {
                    list.push_back(speed);
                }
            }
            seen[enemy->GetCollisionId()] = p;
        }
        autoEnemyLast_ = std::move(seen);
    }
    // 新しい敵：それぞれが自機の近くにいる画面を1回ずつ保存する（ワープする敵は消えている途中、ばらばらな三角は役割なしで見分ける）。
    if (ElitesActive() && world_.run.tankRunCapturePath_.empty()) {
        for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead() || myEngine::Length(myEngine::Vector3{enemy->GetWorldPosition().x - position.x, enemy->GetWorldPosition().y - position.y, 0.0f}) > 13.0f) {
                continue;
            }
            const size_t role = static_cast<size_t>(enemy->GetSurvivorRole());
            const bool ready = role != static_cast<size_t>(ExpEnemy::SurvivorRole::Warper) || (enemy->GetWarpDissolve() > 0.3f && enemy->GetWarpDissolve() < 0.9f);
            if (role > 0 && !autoEliteCaptured_[role] && ready) {
                static constexpr std::array<const char*, 5> kNames{"", "elite_healer", "elite_warper", "elite_layer", "elite_mine"};
                RequestCapture(kNames[role]);
                autoEliteCaptured_[role] = true;
                if (role == static_cast<size_t>(ExpEnemy::SurvivorRole::Warper)) {
                    autoWarperOffset_ = {enemy->GetWorldPosition().x - position.x, enemy->GetWorldPosition().y - position.y, enemy->GetWarpDissolve()};
                }
                break;
            }
        }
    }
    player.SetDemoInput(true, myEngine::Vector2{move.x, move.y}, aim, true, dash);
    autoMaxHeat_ = (std::max)(autoMaxHeat_, player.GetHeat().GetHeat());

    // 武器の枠：15秒ごとに次の枠へ切り替え、枠ごとに使った秒・撃った回数を足す。構えて0.5秒後に砲門の数・威力と発射間隔の倍率を控え、
    // 1.5秒後にその武器の画面を保存する（枠ごとに最初の1回）。
    // 持ち物の画面：2:30 に1回開き、画面を保存して1秒後に閉じる。開いている間に区画の時計が進まないかを見る。
    if (autoInventoryState_ == 0 && elapsed_ >= 150.0f && swapTarget_ < 0) {
        OpenInventory();
        autoInventoryElapsed_ = elapsed_;
        autoInventoryTimer_ = 0.0f;
        autoInventoryState_ = 1;
    }
    if (inventoryOpen_) {
        autoInventoryTimer_ += dt;
        if (autoInventoryState_ == 1 && autoInventoryTimer_ >= 0.8f && world_.run.tankRunCapturePath_.empty()) {
            RequestCapture("inventory");
            autoInventoryState_ = 2;
        }
        if (autoInventoryState_ == 2 && autoInventoryTimer_ >= 1.6f) {
            autoInventoryFrozen_ = elapsed_ == autoInventoryElapsed_;
            CloseInventory();
            autoInventoryState_ = 3;
        }
    }
    if (!inventoryOpen_) {
        // 15秒ごとに、ホイールを1刻み回したのと同じ切り替えで次の枠へ。切り替えの途中の画面を1回保存する。
        // このフレームの射撃は、切り替えや（自動の）リロードが始まる前に済んでいるので、撃てない間かは前のフレームの終わりの状態で見る。
        const bool lockedBefore = autoWasLocked_;
        const size_t slot = static_cast<size_t>(autoTestTime_ / 15.0f) % weaponSlots_.size();
        if (slot != activeSlot_ && swapTarget_ < 0 && weaponSlots_[slot] >= 0) {
            HandleWeaponWheel(1);
            autoSwapStartedAt_ = autoTestTime_;
        }
        if (swapTarget_ >= 0 && !autoSwapCaptured_ && swapTimer_ >= swapDuration_ * 0.3f && world_.run.tankRunCapturePath_.empty()) {
            RequestCapture("weapon_swap");
            autoSwapCaptured_ = true;
        }
        // 切り替えが終わって撃てるようになった時刻から、実際にかかった秒を測る。
        if (autoSwapStartedAt_ >= 0.0f && swapTarget_ < 0) {
            autoSwapMeasured_[activeSlot_] = autoTestTime_ - autoSwapStartedAt_;
            autoSwapStartedAt_ = -1.0f;
        }
        AutoWeaponStat& stat = autoWeaponStats_[activeSlot_];
        if (stat.seconds < 0.5f && stat.seconds + dt >= 0.5f) {
            const PlayerClassConfig* active = player.GetActiveClassConfig();
            stat.barrels = active ? active->barrels.size() : 0;
            stat.damageScale = active ? active->bulletDamageScale : 0.0f;
            stat.shotDamage = static_cast<uint32_t>((std::max)(1.0f, std::round(player.GetStats().bulletDamage * stat.damageScale)));
            stat.reloadScale = active ? active->reloadScale : 0.0f;
            stat.captureAt = autoTestTime_ + 1.0f;
        }
        stat.seconds += dt;
        const uint32_t attacks = player.GetPrimaryAttackCount();
        const uint32_t rails = static_cast<uint32_t>(player.GetSpecialCombatStats().railShots);
        const uint32_t shot = (attacks >= autoWeaponAttacks_ ? attacks - autoWeaponAttacks_ : 0) +
                              (rails >= autoWeaponRailShots_ ? rails - autoWeaponRailShots_ : 0);
        stat.attacks += attacks >= autoWeaponAttacks_ ? attacks - autoWeaponAttacks_ : 0;
        stat.railShots += rails >= autoWeaponRailShots_ ? rails - autoWeaponRailShots_ : 0;
        autoWeaponAttacks_ = attacks;
        autoWeaponRailShots_ = rails;
        // 武器ごとのオーバーヒートと、榴弾砲の爆発の回数（区画を出る前の値から差を取る）。
        const int overheats = player.GetHeat().GetOverheatCount();
        const uint64_t blasts = world_.resources.bulletManager_->GetShooterStats().impactBlasts;
        stat.overheats += overheats >= autoWeaponOverheats_ ? overheats - autoWeaponOverheats_ : 0;
        stat.blasts += blasts >= autoWeaponBlasts_ ? blasts - autoWeaponBlasts_ : 0;
        autoWeaponOverheats_ = overheats;
        autoWeaponBlasts_ = blasts;
        // 撃てないはずの間（切り替え・リロード）に撃っていないか。
        if (lockedBefore) {
            autoLockedAttacks_ += shot;
            autoLockedSeconds_ += dt;
        }
        // 弾倉が空のまま（リロードも切り替えもしていない）の間を数える。予備がある限り自動でリロードが始まるので、ほぼ0になるはず。
        const survivor::WeaponDefinition* weapon = ActiveWeapon();
        if (weapon && weapon->magazine > 0 && swapTarget_ < 0 && reloadTimer_ < 0.0f && player.GetSurvivorRounds() == 0 &&
            reserves_[static_cast<size_t>(weapon->ammo)] > 0) {
            // 空になった最初のフレームの1発は、空にした1発なので数えない。
            if (autoEmptyTimer_ > 0.0f) {
                autoEmptyAttacks_ += shot;
            }
            autoEmptyTimer_ += dt;
            autoEmptySeconds_ += dt;
        } else {
            autoEmptyTimer_ = 0.0f;
        }
        autoWasLocked_ = swapTarget_ >= 0 || reloadTimer_ >= 0.0f;
        if (reloadTimer_ >= 0.0f && !autoReloadCaptured_ && reloadTimer_ <= reloadDuration_ * 0.5f &&
            world_.run.tankRunCapturePath_.empty()) {
            RequestCapture("weapon_reload");
            autoReloadCaptured_ = true;
        }
        if (!stat.captured && stat.captureAt > 0.0f && autoTestTime_ >= stat.captureAt && world_.run.tankRunCapturePath_.empty()) {
            RequestCapture("weapon_" + formKey_);
            stat.captured = true;
        }
    }
    // 長砲身：5秒ごとに0.7秒、右クリックを押してため撃ちする。
    player.SetDemoSpecialHold(player.HasRailChargeForm() && std::fmod(autoTestTime_, 5.0f) < 0.7f);

    // シールド：8秒で一度だけ無敵を外して2回当て、先にシールドが減ること、3秒は戻らず、その後に満タンへ戻ることを見る。
    // 無敵の間の被弾は TakeDamage の入口で弾かれるので、回復の待ち時間は動かない。
    constexpr std::array<float, 4> kShieldCheckSeconds{8.0f, 10.5f, 12.0f, 16.0f};
    if (autoShieldStep_ < static_cast<int>(kShieldCheckSeconds.size()) &&
        autoTestTime_ >= kShieldCheckSeconds[static_cast<size_t>(autoShieldStep_)]) {
        auto record = [&](const char* label) {
            autoShieldLog_ << (autoShieldLog_.tellp() > 0 ? "," : "") << "{\"at\":\"" << label << "\",\"t\":" << autoTestTime_
                           << ",\"shield\":" << player.GetShield() << ",\"shieldMax\":" << player.GetShieldMax()
                           << ",\"hp\":" << player.GetHp() << "}";
        };
        if (autoShieldStep_ == 0) {
            record("before");
            player.SetDebugNoDamage(false);
            player.TakeDamage(10, 0.0f);
            record("hit10");
            player.TakeDamage(40, 0.0f);
            record("hit40");
            player.SetDebugNoDamage(true);
        } else {
            record(autoShieldStep_ == 1 ? "wait2.5" : autoShieldStep_ == 2 ? "wait4" : "wait8");
        }
        ++autoShieldStep_;
    }

    // 弾の集計は区画を出るときに消えるので、毎フレーム控える。再発動は、連鎖崩壊を積んでいる間の回数も分けて控える。
    {
        const auto& stats = world_.resources.bulletManager_->GetShooterStats();
        autoChainHits_ = (std::max)(autoChainHits_, stats.chainHits);
        autoDetonations_ = (std::max)(autoDetonations_, stats.detonations);
        autoWallBounces_ = (std::max)(autoWallBounces_, world_.resources.bulletManager_->GetGrowthStats().wallBounces);
        autoPierces_ = (std::max)(autoPierces_, world_.resources.bulletManager_->GetGrowthStats().actorPierces);
        autoBurstStats_ = {(std::max)(autoBurstStats_[0], stats.burstTriggers), (std::max)(autoBurstStats_[1], stats.burstRepeats),
                           (std::max)(autoBurstStats_[2], stats.burstChildren)};
        if (survivor::LevelOf(partLevels_, survivor::PartId::ChainCollapse) > 0) {
            autoFusedSeconds_ += dt;
            autoRepeatsWhileFused_ = (std::max)(autoRepeatsWhileFused_, stats.burstRepeats);
        }
    }
    // 合体の4秒後（再発動が起きている頃）の画面を保存する。
    if (autoFusionShotAt_ > 0.0f && autoTestTime_ >= autoFusionShotAt_ && world_.run.tankRunCapturePath_.empty()) {
        RequestCapture("fusion_after");
        autoFusionShotAt_ = -1.0f;
        autoFusionLoad_[1] = survivor::LoadOf(config_.parts, partLevels_);
    }

    // 案内：それぞれの案内が出て0.8秒の画面を保存する。
    if (hintShowing_ >= 0 && hintTimer_ >= 0.8f && !autoHintCaptured_[static_cast<size_t>(hintShowing_)] &&
        world_.run.tankRunCapturePath_.empty()) {
        RequestCapture("hint_" + std::to_string(hintShowing_));
        autoHintCaptured_[static_cast<size_t>(hintShowing_)] = true;
    }
    // 演出：宿敵の登場（1.6秒）・撃破（0.9秒）・自機が倒れた演出（1.0秒）の画面を保存する。
    if (world_.run.tankRunCapturePath_.empty()) {
        if (cineMode_ == CineMode::RivalIntro && !autoIntroCaptured_ && cineTime_ >= 1.6f) {
            RequestCapture("rival_intro");
            autoIntroCaptured_ = true;
        } else if (cineMode_ == CineMode::RivalDefeat && !autoDefeatCaptured_ && cineTime_ >= 0.9f) {
            RequestCapture("rival_defeat");
            autoDefeatCaptured_ = true;
        } else if (cineMode_ == CineMode::PlayerDown && !autoDownCaptured_ && cineTime_ >= 1.0f) {
            RequestCapture("player_down");
            autoDownCaptured_ = true;
        }
    }
    // MYENGINE_SURVIVOR_DEATH=秒：その区画の時刻で無敵を外して倒れ、倒れた演出と結果画面を確かめる。
    if (autoDeathAt_ < 0.0f) {
        wchar_t death[16]{};
        autoDeathAt_ = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_DEATH", death, 16) > 0 ? static_cast<float>(_wtof(death)) : 1.0e9f;
    }
    if (!player.IsDead() && elapsed_ >= autoDeathAt_) {
        world_.presentation.debugPlayerNoDamage_ = false;
        player.SetDebugNoDamage(false);
        // 機体の遊び方では1回の被弾に上限があるので、無敵を外して敵に倒されるのを待つ（死因も本物になる）。
    }
    // MYENGINE_SURVIVOR_DRAIN=秒：その時刻から、無敵を外して毎フレーム自機を削る（予備の動力と反応装甲の確認。計画書 p8 の F4）。
    if (autoDrainAt_ < 0.0f) {
        wchar_t drain[16]{};
        autoDrainAt_ = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_DRAIN", drain, 16) > 0 ? static_cast<float>(_wtof(drain)) : 1.0e9f;
    }
    if (!player.IsDead() && elapsed_ >= autoDrainAt_) {
        world_.presentation.debugPlayerNoDamage_ = false;
        player.SetDebugNoDamage(false);
        player.TakeDamage(10, 0.0f);
    }
    if (player.IsDead() && IsResultVisible() && autoTestClearedTime_ < 0.0f) {
        autoTestClearedTime_ = autoTestTime_;
    }
    // 予告：群れと輪のそれぞれ最初の予告を、湧く0.5秒前に保存する。寄ってくる敵の数の最大も見る。
    for (const PendingWave& wave : pendingWaves_) {
        bool& captured = wave.ring ? autoRingWarningCaptured_ : autoSwarmWarningCaptured_;
        if (!captured && elapsed_ >= wave.at - 0.5f && world_.run.tankRunCapturePath_.empty()) {
            RequestCapture(wave.ring ? "ring_warning" : "swarm_warning");
            captured = true;
        }
    }
    autoMaxChasers_ = (std::max)(autoMaxChasers_, CountChasers());
    // 包囲の輪は最初の輪の1秒後、宿敵は現れて10秒後の画面を保存する。
    if (ringsSpawned_ == 1 && !autoRingCaptured_ && elapsed_ >= nextRing_ - config_.threat.ringInterval + 1.0f &&
        world_.run.tankRunCapturePath_.empty()) {
        RequestCapture("ring");
        autoRingCaptured_ = true;
    }
    if (IsRivalActive() && !autoRivalCaptured_ && elapsed_ >= rivalSpawnedAt_ + 10.0f && world_.run.tankRunCapturePath_.empty()) {
        RequestCapture("rival");
        autoRivalCaptured_ = true;
    }
    // 宿敵の弾が3発以上飛んでいる画面も保存する（計画書 p12 の E1。弾の見た目の確認）。
    if (IsRivalActive() && !autoRivalShotsCaptured_ && world_.run.tankRunCapturePath_.empty()) {
        int shots = 0;
        for (const Bullet* bullet : world_.resources.bulletManager_->GetBulletPtrs()) {
            shots += bullet && !bullet->IsDead() && bullet->IsBossBullet() ? 1 : 0;
        }
        if (shots >= 3) {
            RequestCapture("rival_shots");
            autoRivalShotsCaptured_ = true;
        }
    }
    // 突進の予告の線（予告の半ば）と、撃って1.2秒たった誘導弾の画面も保存する（計画書 p12 の E3）。
    if (IsRivalActive() && world_.run.tankRunCapturePath_.empty() && world_.resources.enemy_) {
        const auto status = world_.resources.enemy_->GetRivalCombatStatus();
        if (!autoRivalDashCaptured_ && status.enabled && status.phase == RivalBossCombat::Phase::DashWarning && status.progress >= 0.5f) {
            RequestCapture("rival_dash");
            autoRivalDashCaptured_ = true;
        } else if (!autoRivalHomingCaptured_) {
            for (const Bullet* bullet : world_.resources.bulletManager_->GetBulletPtrs()) {
                if (bullet && !bullet->IsDead() && bullet->IsHoming() && bullet->GetVisualAge() >= 1.2f) {
                    RequestCapture("rival_homing");
                    autoRivalHomingCaptured_ = true;
                    break;
                }
            }
        }
    }
    if (autoTestNextCapture_ < static_cast<int>(kSectorCaptureSeconds.size()) &&
        elapsed_ >= kSectorCaptureSeconds[static_cast<size_t>(autoTestNextCapture_)]) {
        RequestCapture("sector_" + std::to_string(static_cast<int>(kSectorCaptureSeconds[static_cast<size_t>(autoTestNextCapture_)])));
        ++autoTestNextCapture_;
    }

    const AliveCounts alive = CountAlive();
    if (elapsed_ >= 120.0f) {
        maxAliveAfterTwoMinutes_ = (std::max)(maxAliveAfterTwoMinutes_, alive.total);
    }
    if (autoTestTime_ >= autoTestNextSample_) {
        autoTestNextSample_ += 10.0f;
        const auto now = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(now - sampleStart_).count();
        const double fps = seconds > 0.0 ? static_cast<double>(drawnFrames_ - sampleFrames_) / seconds : 0.0;
        sampleStart_ = now;
        sampleFrames_ = drawnFrames_;
        if (autoTestLog_.tellp() > 0) {
            autoTestLog_ << ",";
        }
        autoTestLog_ << "{\"t\":" << static_cast<int>(elapsed_) << ",\"shapes\":" << alive.shapes << ",\"tanks\":" << alive.tanks
                     << ",\"big\":" << alive.bigPentagons << ",\"total\":" << alive.total << ",\"fps\":" << std::fixed
                     << std::setprecision(1) << fps << std::defaultfloat << ",\"hp\":" << player.GetHp() << ",\"level\":" << level_
                     << ",\"collected\":" << expCollected_ << ",\"dropped\":" << expDropped_ << ",\"shards\":" << pickups_.GetCount()
                     << ",\"shots\":" << player.GetPrimaryAttackCount() - autoSampleShots_ << ",\"heat\":" << player.GetHeat().GetHeat()
                     << ",\"burst\":" << autoBurstStats_[0] << ",\"repeat\":" << autoBurstStats_[1]
                     << ",\"overheats\":" << player.GetHeat().GetOverheatCount() << ",\"threat\":" << threatStage_
                     << ",\"rivalHp\":" << (IsRivalActive() ? world_.resources.enemy_->GetHp() : -1) << "}";
        autoSampleShots_ = player.GetPrimaryAttackCount();
    }

    if (cleared_ && !restRoomOpen_ && autoTestClearedTime_ < 0.0f) {
        autoTestClearedTime_ = autoTestTime_;
    }
    // 機体の遊び方で波を全部通すときは、波の秒の合計とボスの分だけ長く待つ。
    const float fullRunSeconds =
        config_.waves.seconds * static_cast<float>(config_.waves.count) + config_.waves.bossDelay + 300.0f;
    const bool timedOut = autoTestTime_ > kSectorAutoTestExitSeconds + (autoFullRun_ ? fullRunSeconds : 90.0f);
    if ((autoTestClearedTime_ >= 0.0f && autoTestTime_ - autoTestClearedTime_ > 1.5f) || timedOut) {
        if (!autoTestCaptureQueued_) {
            RequestCapture(cleared_ ? "cleared" : "timeout");
            autoTestCaptureQueued_ = true;
            return;
        }
        if (!world_.run.tankRunCapturePath_.empty()) {
            return;
        }
        // 調整パネルの保存：今の設定を別のファイルへ書いて読み戻し、主な値が同じになるかを見る。
        bool roundTrip = false;
        {
            const std::string path = std::string(kAutoTestDirectory) + "/config_roundtrip.json";
            std::error_code ignored;
            std::filesystem::copy_file(ConfigPath(), path, std::filesystem::copy_options::overwrite_existing, ignored);
            std::string error;
            survivor::SpawnConfig loaded;
            if (survivor::SaveSpawnConfig(path, ConfigForSaving(), error) && survivor::LoadSpawnConfig(path, loaded, error)) {
                roundTrip = loaded.ExpToNextLevel(10) == config_.ExpToNextLevel(10) && loaded.heat.maxHeat == config_.heat.maxHeat &&
                            loaded.heat.coolPerSecondWhileFiring == config_.heat.coolPerSecondWhileFiring &&
                            loaded.shapeTargetAlive == config_.shapeTargetAlive && loaded.choiceSlowTimeScale == config_.choiceSlowTimeScale &&
                            loaded.parts[0].perLevel == config_.parts[0].perLevel && loaded.forms[1].damageScale == config_.forms[1].damageScale &&
                            loaded.tankTypes == config_.tankTypes && loaded.weaponsEnabled == config_.weaponsEnabled &&
                            loaded.weapons.size() == config_.weapons.size() && loaded.weapons[1].damageScale == config_.weapons[1].damageScale &&
                            loaded.weapons[2].ammo == config_.weapons[2].ammo && loaded.startWeapons == config_.startWeapons &&
                            loaded.loot.weaponPrice == config_.loot.weaponPrice && loaded.stages.swarmScale == config_.stages.swarmScale &&
                            loaded.barrier.radius == config_.barrier.radius && loaded.elites.healRatio == config_.elites.healRatio &&
                            loaded.crafting.branches.size() == config_.crafting.branches.size() && loaded.exitOpenSeconds == fileExitOpenSeconds_ &&
                            loaded.rival.enabled == fileRivalEnabled_ && loaded.heroes.start == fileHeroStart_ &&
                            loaded.heroes.heroes.size() == config_.heroes.heroes.size() && !config_.heroes.heroes.empty() &&
                            loaded.heroes.heroes[0].primaryAbility.cooldown == config_.heroes.heroes[0].primaryAbility.cooldown &&
                            loaded.heroes.heroes[0].primaryAbility.kind == config_.heroes.heroes[0].primaryAbility.kind &&
                            loaded.heroes.heroes[0].ultimateCharge == config_.heroes.heroes[0].ultimateCharge &&
                            loaded.heroes.heroes.back().ultimate.rate == config_.heroes.heroes.back().ultimate.rate &&
                            loaded.heroes.heroes.back().ultimate.kind == config_.heroes.heroes.back().ultimate.kind &&
                            loaded.heroes.heroes.back().ultimate.radius == config_.heroes.heroes.back().ultimate.radius;
            }
            // 無限の場の値（計画書 p8・p9）の読み戻しと、切って保存しても前のファイルの値が残らないか（H4 で見つけた不具合）。
            if (roundTrip) {
                auto same = [](float a, float b) {
                    return std::abs(a - b) < 0.001f;
                };
                roundTrip = loaded.growth.enabled == config_.growth.enabled && loaded.growth.points.size() == config_.growth.points.size() &&
                            same(loaded.growth.hpPerMinute, config_.growth.hpPerMinute) && same(loaded.spawnForward, config_.spawnForward) &&
                            same(loaded.separation.radiusScale, config_.separation.radiusScale) &&
                            loaded.heroes.single == config_.heroes.single && loaded.heroes.mainOfferPity == config_.heroes.mainOfferPity &&
                            same(loaded.heroes.subWeaponPower, config_.heroes.subWeaponPower) && same(loaded.hud.blastShake, config_.hud.blastShake) && same(loaded.hud.cinematicTilt, config_.hud.cinematicTilt) && same(loaded.rival.spawnCountScale, config_.rival.spawnCountScale) &&
                            same(loaded.rival.spawnMaxScale, config_.rival.spawnMaxScale) && loaded.rival.homingCount == config_.rival.homingCount &&
                            same(loaded.rival.homingTurn, config_.rival.homingTurn) && same(loaded.rival.dashWarning, config_.rival.dashWarning) &&
                            same(loaded.rival.dashShake, config_.rival.dashShake) && loaded.glow.bossTank.enabled == config_.glow.bossTank.enabled &&
                            same(loaded.glow.bossTank.scale, config_.glow.bossTank.scale) && same(loaded.glow.bossTank.bulletSpeed, config_.glow.bossTank.bulletSpeed) && same(loaded.health.contactKnockback, config_.health.contactKnockback) &&
                            same(loaded.health.hurtInvincible, config_.health.hurtInvincible) &&
                            std::equal(loaded.timeline.begin(), loaded.timeline.end(), config_.timeline.begin(), config_.timeline.end(), [&](const auto& a, const auto& b) { return same(a.gap, b.gap) && same(a.warn, b.warn); }) &&
                            loaded.glow.effects.enabled == config_.glow.effects.enabled && loaded.glow.effects.topMost == config_.glow.effects.topMost &&
                            same(loaded.glow.effects.edgeSpeed, config_.glow.effects.edgeSpeed) && same(loaded.glow.effects.edgeVary, config_.glow.effects.edgeVary) &&
                            same(loaded.glow.effects.edgeHold, config_.glow.effects.edgeHold) && same(loaded.glow.effects.edgeShift, config_.glow.effects.edgeShift) &&
                            same(loaded.glow.effects.edgeBright, config_.glow.effects.edgeBright) && same(loaded.glow.effects.edgeDrag, config_.glow.effects.edgeDrag) &&
                            loaded.glow.effects.edgeBlink == config_.glow.effects.edgeBlink && loaded.glow.effects.calmBlink == config_.glow.effects.calmBlink &&
                            same(loaded.glow.effects.soft, config_.glow.effects.soft) && same(loaded.glow.effects.overlap, config_.glow.effects.overlap) &&
                            same(loaded.glow.effects.glow, config_.glow.effects.glow) && same(loaded.glow.effects.birth, config_.glow.effects.birth) &&
                            same(loaded.glow.effects.flash, config_.glow.effects.flash) && loaded.glow.effects.edges == config_.glow.effects.edges &&
                            same(loaded.glow.effects.plate, config_.glow.effects.plate) && same(loaded.glow.effects.crowd, config_.glow.effects.crowd) &&
                            same(loaded.glow.effects.debris, config_.glow.effects.debris) &&
                            same(loaded.glow.effects.clearRadius, config_.glow.effects.clearRadius) &&
                            loaded.glow.needle.enabled == config_.glow.needle.enabled && same(loaded.glow.needle.line, config_.glow.needle.line) &&
                            same(loaded.glow.needle.tail, config_.glow.needle.tail) && same(loaded.glow.needle.bloom, config_.glow.needle.bloom) &&
                            same(loaded.glow.neon.enemyGrid, config_.glow.neon.enemyGrid) && loaded.glow.tank.enabled == config_.glow.tank.enabled &&
                            same(loaded.glow.tank.line, config_.glow.tank.line) && same(loaded.glow.tank.nearGlow, config_.glow.tank.nearGlow) &&
                            same(loaded.glow.tank.turn, config_.glow.tank.turn) && same(loaded.glow.tank.color[1], config_.glow.tank.color[1]) &&
                            loaded.glow.neon.temporal == config_.glow.neon.temporal &&
                            loaded.glow.neon.flatBody == config_.glow.neon.flatBody && same(loaded.glow.neon.enemyLine, config_.glow.neon.enemyLine) &&
                            same(loaded.glow.neon.nebula, config_.glow.neon.nebula) && same(loaded.glow.neon.colorShift, config_.glow.neon.colorShift) &&
                            same(loaded.glow.neon.persistence, config_.glow.neon.persistence) && same(loaded.glow.neon.scanline, config_.glow.neon.scanline) &&
                            same(loaded.glow.neon.nearGlow, config_.glow.neon.nearGlow) &&
                            same(loaded.glow.neon.nearGlowRadius, config_.glow.neon.nearGlowRadius) &&
                            loaded.glow.neon.enabled == config_.glow.neon.enabled && same(loaded.glow.neon.bloom, config_.glow.neon.bloom) &&
                            loaded.damageNumbers.enemyHpBars == config_.damageNumbers.enemyHpBars &&
                            same(loaded.damageNumbers.critScale, config_.damageNumbers.critScale) &&
                            same(loaded.damageNumbers.scale, config_.damageNumbers.scale) && same(loaded.damageNumbers.alpha, config_.damageNumbers.alpha) &&
                            same(loaded.damageNumbers.bigScale, config_.damageNumbers.bigScale) &&
                            same(loaded.damageNumbers.nearRadius, config_.damageNumbers.nearRadius) &&
                            loaded.hud.compact == config_.hud.compact && loaded.hud.hurtNumbers == config_.hud.hurtNumbers &&
                            loaded.hud.levelUpScreen == config_.hud.levelUpScreen &&
                            loaded.hud.levelUpEffect == config_.hud.levelUpEffect && same(loaded.hud.levelUpSlow, config_.hud.levelUpSlow) &&
                            same(loaded.hud.hurtEdge, config_.hud.hurtEdge) && loaded.timeline.size() == config_.timeline.size();
                survivor::SpawnConfig off = ConfigForSaving();
                off.growth.enabled = off.glow.neon.enabled = off.hud.compact = off.hud.hurtNumbers = off.hud.levelUpScreen = off.hud.levelUpEffect = false;
                off.spawnForward = off.spawnSide = off.spawnBack = 0.0f;
                off.separation = {};
                off.heroes.healDropHeal = 0.0f;
                off.heroes.fillerHeal = off.heroes.fillerPower = 0.0f;
                off.heroes.fillerMaxHp = 0;
                off.timeline.clear();
                survivor::SpawnConfig offLoaded;
                roundTrip = roundTrip && survivor::SaveSpawnConfig(path, off, error) && survivor::LoadSpawnConfig(path, offLoaded, error) &&
                            !offLoaded.growth.enabled && !offLoaded.glow.neon.enabled && !offLoaded.hud.compact && !offLoaded.hud.hurtNumbers && !offLoaded.hud.levelUpScreen && !offLoaded.hud.levelUpEffect &&
                            offLoaded.spawnForward + offLoaded.spawnSide + offLoaded.spawnBack == 0.0f &&
                            same(offLoaded.separation.radiusScale, 1.0f) && same(offLoaded.separation.strength, 0.5f) &&
                            offLoaded.heroes.healDropHeal == 0.0f && offLoaded.heroes.fillerHeal == 0.0f && offLoaded.timeline.empty();
            }
            // 機体ごとの歩き・会心率・固有パッシブ（計画書 p13 の A1）が、保存して読み直しても残るか。
            if (roundTrip && !config_.heroes.heroes.empty()) {
                survivor::SpawnConfig own = ConfigForSaving();
                auto& hero = own.heroes.heroes[0];
                hero.walkSpeed = 3.5f;
                hero.critChance = 0.2f;
                hero.innatePerk = "crit";
                hero.innatePerkTier = 2;
                survivor::SpawnConfig ownLoaded;
                roundTrip = survivor::SaveSpawnConfig(path, own, error) && survivor::LoadSpawnConfig(path, ownLoaded, error) &&
                            std::abs(ownLoaded.heroes.heroes[0].walkSpeed - 3.5f) < 0.001f &&
                            std::abs(ownLoaded.heroes.heroes[0].critChance - 0.2f) < 0.001f && ownLoaded.heroes.heroes[0].innatePerk == "crit" &&
                            ownLoaded.heroes.heroes[0].innatePerkTier == 2;
            }
        }
        std::ofstream(std::string(kAutoTestDirectory) + "/autotest.json")
            << "{\"configRoundTrip\":" << (roundTrip ? "true" : "false")
            << ",\"warperOffset\":[" << autoWarperOffset_.x << "," << autoWarperOffset_.y << "," << autoWarperOffset_.z << "]"
            << ",\"audio\":{\"loaded\":" << audio_.GetLoadedFiles() << ",\"missing\":" << audio_.GetMissingFiles() << ",\"plays\":{" << [&] {
                   std::ostringstream plays;
                   bool first = true;
                   for (const auto& [cue, count] : audio_.GetPlayCounts()) {
                       plays << (first ? "" : ",") << "\"" << cue << "\":" << count;
                       first = false;
                   }
                   return plays.str();
               }() << "}}"
            << ",\"homingTurns\":" << autoHomingTurns_ << ",\"elites\":{\"erratic\":" << eliteStats_.erratic << ",\"healers\":" << eliteStats_.spawned[0] << ",\"warpers\":" << eliteStats_.spawned[1]
            << ",\"layers\":" << eliteStats_.spawned[2] << ",\"heals\":" << eliteStats_.heals << ",\"healedHp\":" << eliteStats_.healedHp << ",\"warps\":" << eliteStats_.warps
            << ",\"minesLaid\":" << eliteStats_.minesLaid << ",\"mineExplosions\":" << eliteStats_.mineExplosions << ",\"mineHits\":" << eliteStats_.mineHits << "}"
            << ",\"defeated\":" << world_.combat.defeatedEnemies_ << ",\"swarms\":" << swarmsSpawned_ << ",\"fullRun\":" << (autoFullRun_ ? "true" : "false")
            << ",\"stage\":" << stage_ + 1 << ",\"bossDefeated\":" << (IsBossStage() && rivalDefeated_ ? "true" : "false")
            << ",\"bossDefeatedAt\":" << rivalDefeatedAt_
            << ",\"completed\":" << (cleared_ ? "true" : "false") << ",\"cleared\":" << (cleared_ ? "true" : "false")
            << ",\"sectorSeconds\":" << elapsed_ << ",\"exitOpen\":" << "false" << ",\"exit\":[" << exitPosition_.x
            << "," << exitPosition_.y << "],\"maxAliveAfterTwoMinutes\":" << maxAliveAfterTwoMinutes_
            << ",\"resultState\":" << static_cast<int>(world_.combat.combatFlow_.GetState()) << ",\"level\":" << level_
            << ",\"maxHp\":" << player.GetMaxHp()
            << ",\"expCollected\":" << expCollected_ << ",\"expDropped\":" << expDropped_ << ",\"maxHeat\":" << autoMaxHeat_
            << ",\"overheats\":" << player.GetHeat().GetOverheatCount() << ",\"critShots\":" << player.GetCritShots()
            << ",\"heatMax\":" << player.GetHeat().GetMaxHeat() << ",\"shake\":" << ShakeRecord().dump() << ",\"build\":" << BuildRecord().dump()
            << ",\"threatStage\":" << threatStage_ << ",\"rings\":" << ringsSpawned_ << ",\"rivalSpawnedAt\":" << rivalSpawnedAt_
            << ",\"rivalDefeatedAt\":" << rivalDefeatedAt_ << ",\"wavesSkipped\":" << wavesSkipped_
            << ",\"heavySquares\":" << heavySpawned_ << ",\"lungePentagons\":" << lungeSpawned_ << ",\"maxChasers\":" << autoMaxChasers_
            << ",\"damageNumbers\":" << damageNumbers_.GetSpawnedCount() << ",\"chainHits\":" << autoChainHits_
            << ",\"hero\":{\"enabled\":" << ("true") << ",\"key\":\"" << (Hero().key)
            << "\",\"primary\":\"" << formKey_ << "\",\"ultimateUses\":" << ultimateUses_
            << ",\"walkSpeed\":" << autoMoveDistance_ / (std::max)(0.001f, autoMoveSeconds_) << ",\"speeds\":" << [&] {
                   // 速さの分布（真ん中・9割・一番速い）：自機と、四角・三角・五角。
                   auto describe = [](std::vector<float> values) {
                       std::ostringstream text;
                       if (values.empty()) {
                           return std::string("null");
                       }
                       std::sort(values.begin(), values.end());
                       text << "{\"median\":" << values[values.size() / 2] << ",\"p90\":" << values[values.size() * 9 / 10]
                            << ",\"max\":" << values.back() << ",\"samples\":" << values.size() << "}";
                       return text.str();
                   };
                   return "{\"player\":" + describe(autoPlayerSpeeds_) + ",\"square\":" + describe(autoShapeSpeeds_[0]) +
                          ",\"triangle\":" + describe(autoShapeSpeeds_[1]) + ",\"pentagon\":" + describe(autoShapeSpeeds_[2]) + "}";
               }() << ",\"heroLevel\":" << level_
            << ",\"heroLevelUps\":" << heroLevelUpLog_.size() << ",\"skillTiers\":[" << heroSkillTiers_[0] << "," << heroSkillTiers_[1] << ","
            << heroSkillTiers_[2] << "],\"steadyShots\":" << steadyShots_ << ",\"battleStacksMax\":" << battleStacksMax_
            << ",\"burstShotsPerVolleyMax\":" << burstShotsPerVolleyMax_ << ",\"fillers\":" << fillersTaken_ << ",\"fillerMaxHp\":" << fillerMaxHp_
            << ",\"fillerPower\":" << fillerPower_ << ",\"crits\":" << player.GetSurvivorCrits() << ",\"critNumbers\":" << damageNumbers_.GetCriticalCount() << ",\"hurtNumbers\":["
            << playerNumbers_.GetSpawnedCount(SurvivorPlayerNumbers::Kind::Hurt) << ","
            << playerNumbers_.GetSpawnedCount(SurvivorPlayerNumbers::Kind::Heal) << ","
            << playerNumbers_.GetSpawnedCount(SurvivorPlayerNumbers::Kind::Revive) << "],\"hpLost\":" << player.GetSurvivorHpLost() << ",\"levelUpBursts\":" << levelUpBursts_ << ",\"levelUpPushed\":" << levelUpPushed_
            << ",\"guardBlocks\":" << player.GetSurvivorGuardBlocks() << ",\"revivesUsed\":" << player.GetSurvivorRevivesUsed()
            << ",\"expBonus\":" << expBonus_ << ",\"growthSpawned\":" << growthSpawned_ << ",\"growthAliveMax\":" << growthAliveMax_
            << ",\"surges\":" << surgesStarted_ << ",\"enemyHpScaleEnd\":" << EnemyHpScale() << ",\"enemySpeedScaleEnd\":" << EnemySpeedScale() << ",\"healsDropped\":" << healsDropped_ << ",\"healsBigDropped\":" << healsBigDropped_ << ",\"healsCollected\":" << healsCollected_
            << ",\"healedByPickups\":" << healedByPickups_ << ",\"areaScale\":" << HeroAreaScale() << ",\"levelUpLog\":[" << [&] {
                   std::ostringstream log;
                   for (size_t i = 0; i < heroLevelUpLog_.size(); ++i) {
                       log << (i ? "," : "") << "\"" << heroLevelUpLog_[i] << "\"";
                   }
                   return log.str();
               }() << "]"
            << ",\"subWeaponTiers\":[" << [&] {
                   std::ostringstream tiers;
                   for (size_t i = 0; i < subWeaponTiers_.size(); ++i) {
                       tiers << (i ? "," : "") << subWeaponTiers_[i];
                   }
                   return tiers.str();
               }() << "],\"mortarBlasts\":" << mortarBlasts_ << ",\"droneShots\":" << droneShots_ << ",\"flameDamage\":" << flameDamage_
            << ",\"pulses\":" << pulses_ << ",\"orbitDamage\":" << orbitDamage_
            << ",\"orbitBulletsCleared\":" << orbitBulletsCleared_ << ",\"turretShots\":" << turretShots_ << ",\"mineBlasts\":" << mineBlasts_ << ",\"timelineEvents\":" << timelineEvents_ << ",\"spawnSectors\":[" << spawnSectors_[0] << "," << spawnSectors_[1] << "," << spawnSectors_[2] << "," << spawnSectors_[3]
            << "],\"separationDeepPairsAvg\":" << (separationCalls_ > 0 ? static_cast<double>(separationDeepPairs_) / static_cast<double>(separationCalls_) : 0.0)
            << ",\"separationDeepPairsMax\":" << separationDeepPairsMax_ << ",\"midBossKills\":" << midBossKills_ << ",\"burstShots\":" << burstShots_ << ",\"burstVolleys\":" << burstVolleys_
            << ",\"ultimateCharge\":" << ultimateCharge_
            << ",\"ultimateFullAt\":" << ultimateFullAt_ << ",\"ultimateFills\":" << ultimateFills_
            << ",\"barrageShots\":" << barrageShots_ << ",\"barrageSeconds\":" << barrageSeconds_ << ",\"overheats\":" << player.GetHeat().GetOverheatCount()
            << ",\"roundsCounted\":" << (player.GetSurvivorRounds() >= 0 ? "true" : "false")
            << ",\"bulletDamage\":" << player.GetStats().bulletDamage << ",\"primaryShots\":" << player.GetPrimaryAttackCount()
            << "}"
            << ",\"waves\":{\"count\":" << config_.waves.count << ",\"seconds\":" << config_.waves.seconds << ",\"maxHp\":" << player.GetMaxHp()
            << ",\"damageTaken\":" << player.GetSurvivorDamageTaken() << ",\"damageCapped\":" << player.GetSurvivorDamageCapped()
            << ",\"hits\":" << player.GetSurvivorHits() << ",\"sameSourceBlocked\":" << player.GetSurvivorSameSourceBlocked() << ",\"invincibleBlocked\":" << player.GetSurvivorInvincibleBlocked()
            << ",\"repairs\":" << repairs_ << ",\"repairSpent\":" << repairSpent_ << ",\"points\":" << bag_.money
            << ",\"healthCheck\":" << (autoHealthCheck_.tellp() > 0 ? autoHealthCheck_.str() : std::string("null")) << ",\"records\":[" << [&] {
                   std::ostringstream records;
                   for (size_t i = 0; i < waveRecords_.size(); ++i) {
                       const WaveRecord& r = waveRecords_[i];
                       records << (i ? "," : "") << "{\"wave\":" << r.wave << ",\"points\":" << r.points << ",\"damage\":" << r.damage
                               << ",\"capped\":" << r.capped << ",\"wound\":" << r.wound << ",\"hp\":" << r.hp << ",\"maxHp\":" << r.maxHp
                               << ",\"seconds\":" << r.seconds << "}";
                   }
                   return records.str();
               }() << "]}"
            << ",\"shop\":{\"spent\":" << shopSpent_ << ",\"rerolls\":" << shopRerollsTotal_ << ",\"tiers\":[" << upgradeTiers_[0] << ","
            << upgradeTiers_[1] << "],\"perks\":\"" << [&] {
                   std::string names;
                   for (size_t i = 0; i < survivor::kPerkCount; ++i) {
                       if (perks_[i]) {
                           names += std::string(names.empty() ? "" : " ") + survivor::GetPerkInfo(static_cast<survivor::PerkId>(i)).key +
                                    (perks_[i] > 1 ? std::to_string(perks_[i]) : std::string());
                       }
                   }
                   return names;
               }() << "\",\"bought\":[" << [&] {
                   std::ostringstream bought;
                   for (size_t i = 0; i < shopLog_.size(); ++i) {
                       bought << (i ? "," : "") << "\"" << shopLog_[i] << "\"";
                   }
                   return bought.str();
               }() << "],\"maxHp\":" << player.GetMaxHp() << "}"
            << ",\"result\":{\"lastHit\":\"" << player.GetSurvivorLastHit() << "\",\"dead\":" << (player.IsDead() ? "true" : "false")
            << ",\"pointsEarned\":" << pointsEarned_ << ",\"score\":" << (ComputeHeroScore().total) << "}"
            // 機体のセーブ（K6）：書いて読み直し、同じになるか。解放の確認・結果画面で足した解放ポイント・次の機体まで。
            << ",\"heroSave\":{\"roundTrip\":" << [&] {
                   std::string error;
                   survivor::HeroSave loaded;
                   const bool same = survivor::SaveHeroSave(HeroSavePath(), heroSave_, error) &&
                                     survivor::LoadHeroSave(HeroSavePath(), loaded, error) && loaded == heroSave_;
                   return same ? "true" : "false";
               }() << ",\"unlockOk\":" << (autoUnlockOk_ ? "true" : "false") << ",\"points\":" << heroSave_.points
            << ",\"gained\":" << heroAwardGained_ << ",\"bonus\":" << heroAwardBonus_ << ",\"unlocked\":" << heroSave_.unlocked.size()
            << ",\"selected\":\"" << heroSave_.selected << "\",\"sorties\":" << heroSave_.sorties << ",\"next\":\"" << NextHeroText() << "\"}"
            << ",\"inventoryOpens\":" << inventoryOpens_ << ",\"inventoryFrozen\":" << (autoInventoryFrozen_ ? "true" : "false")
            << ",\"money\":" << bag_.money << ",\"weapons\":[" <<
            [&] {
                std::ostringstream weapons;
                for (size_t i = 0; i < weaponSlots_.size(); ++i) {
                    const AutoWeaponStat& stat = autoWeaponStats_[i];
                    weapons << (i ? "," : "") << "{\"key\":\""
                            << (weaponSlots_[i] >= 0 ? config_.weapons[static_cast<size_t>(weaponSlots_[i])].key : std::string())
                            << "\",\"seconds\":" << stat.seconds << ",\"attacks\":" << stat.attacks << ",\"barrels\":" << stat.barrels
                            << ",\"damageScale\":" << stat.damageScale << ",\"shotDamage\":" << stat.shotDamage << ",\"reloadScale\":" << stat.reloadScale
                            << ",\"railShots\":" << stat.railShots << ",\"overheats\":" << stat.overheats << ",\"blasts\":" << stat.blasts << ",\"captured\":" << (stat.captured ? "true" : "false") << "}";
                }
                return weapons.str();
            }() << "]"
            << ",\"samples\":[" << autoTestLog_.str() << "]}\n";
        autoTest_ = AutoTest::None;
        PostQuitMessage(0);
    }
}

void SurvivorRunController::UpdateTourAutoTest(float dt)
{
    // 各地点へまっすぐ進み、着いたら（または10秒で）止まってカメラが落ち着くのを待ち、画面を保存する。
    auto& player = *world_.resources.player_;
    autoTestTime_ += dt;
    autoTestLegTime_ += dt;
    const myEngine::Vector3 position = player.GetWorldPosition();
    const myEngine::Vector3 aim = position + myEngine::Vector3{6.0f, 0.0f, 0.0f};

    if (autoTestCaptureQueued_) {
        // 保存の要求は描画で写され、次の更新の初めに書き出されて空に戻る。
        if (!world_.run.tankRunCapturePath_.empty()) {
            return;
        }
        autoTestCaptureQueued_ = false;
        autoTestSettling_ = false;
        autoTestLegTime_ = 0.0f;
        ++autoTestWaypoint_;
    }

    if (autoTestWaypoint_ >= kTourWaypoints.size()) {
        float minX = 0, minY = 0, maxX = 0, maxY = 0;
        arenacamera::ArenaBounds(world_.resources.stage_->GetBlocks(), minX, minY, maxX, maxY);
        std::ofstream(std::string(kAutoTestDirectory) + "/autotest.json")
            << "{\"completed\":true,\"arena\":[" << minX << "," << minY << "," << maxX << "," << maxY << "],\"halfView\":["
            << arenacamera::HalfViewHeight() * arenacamera::kAspect << "," << arenacamera::HalfViewHeight() << "],\"waypoints\":["
            << autoTestLog_.str() << "],\"enemies\":" << world_.resources.enemyManager_->GetEnemyCount()
            << ",\"rivalActive\":" << (world_.gameplayQueries->IsRunRivalActive() ? "true" : "false")
            << ",\"menuOpen\":" << (IsPaused() ? "true" : "false")
            << ",\"playerDead\":" << (player.IsDead() ? "true" : "false") << ",\"seconds\":" << autoTestTime_ << "}\n";
        autoTest_ = AutoTest::None;
        PostQuitMessage(0);
        return;
    }

    const AutoTestWaypoint& waypoint = kTourWaypoints[autoTestWaypoint_];
    const myEngine::Vector3 offset{waypoint.target.x - position.x, waypoint.target.y - position.y, 0.0f};
    const float distance = myEngine::Length(offset);
    if (!autoTestSettling_ && (distance < 1.5f || autoTestLegTime_ > 10.0f)) {
        autoTestSettling_ = true;
        autoTestLegTime_ = 0.0f;
    }
    if (!autoTestSettling_) {
        player.SetDemoInput(true, {offset.x / distance, offset.y / distance}, aim, false, false);
        return;
    }
    // 止まっている間は撃ち、主砲のまわりの熱の輪が画面に写るようにする。
    player.SetDemoInput(true, {0.0f, 0.0f}, aim, true, false);
    if (autoTestLegTime_ < 1.2f) {
        return;
    }
    const myEngine::Vector3 camera = world_.resources.camera->GetTranslate();
    if (autoTestWaypoint_ > 0) {
        autoTestLog_ << ",";
    }
    autoTestLog_ << "{\"name\":\"" << waypoint.name << "\",\"target\":[" << waypoint.target.x << "," << waypoint.target.y
                 << "],\"player\":[" << position.x << "," << position.y << "],\"camera\":[" << camera.x << "," << camera.y
                 << "],\"reached\":" << (distance < kAutoTestReachDistance ? "true" : "false")
                 << ",\"aimError\":" << MeasureAimRoundTripError() << ",\"heat\":" << player.GetHeat().GetHeat() << "}";
    RequestCapture(waypoint.name);
    autoTestCaptureQueued_ = true;
}

void SurvivorRunController::UpdatePerfAutoTest(float dt)
{
    // 0〜15秒：敵を200体まで湧かせる（自機は中央で止まり、撃たない）。
    // 15〜35秒：散らばった場面を測る（敵はほぼ画面の外）。35秒から：画面の外の図形を2秒ごとに画面の中へ移し、
    // 自機は撃ち始める。45〜65秒：画面が敵で埋まった場面を測る。
    constexpr float kSpreadFrom = 15.0f, kSpreadTo = 35.0f, kCrowdFrom = 45.0f, kCrowdTo = 65.0f;
    auto& player = *world_.resources.player_;
    autoTestTime_ += dt;
    const myEngine::Vector3 position = player.GetWorldPosition();
    myEngine::Vector3 aim = position + myEngine::Vector3{6.0f, 0.0f, 0.0f};
    if (const ExpEnemy* nearest = world_.resources.enemyManager_->FindNearestEnemy(position, 30.0f)) {
        aim = nearest->GetWorldPosition();
    }
    player.SetDemoInput(true, {0.0f, 0.0f}, aim, perfCrowded_, false);
    if (autoTestTime_ >= kSpreadTo && (!perfCrowded_ || std::fmod(autoTestTime_ - kSpreadTo, 2.0f) < dt)) {
        perfCrowded_ = true;
        const myEngine::Vector3 camera = world_.resources.camera->GetTranslate();
        const float halfHeight = arenacamera::HalfViewHeight() - 1.5f;
        const float halfWidth = arenacamera::HalfViewHeight() * arenacamera::kAspect - 1.5f;
        std::uniform_real_distribution<float> x(camera.x - halfWidth, camera.x + halfWidth), y(camera.y - halfHeight, camera.y + halfHeight);
        for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead() || enemy->IsExpeditionCombatRole() || enemy->GetType() == ExpEnemyType::Shooter) {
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
    if (autoTestTime_ >= 30.0f && autoTestNextCapture_ == 0 && world_.run.tankRunCapturePath_.empty()) {
        RequestCapture("perf_spread");
        ++autoTestNextCapture_;
    }
    if (autoTestTime_ >= 60.0f && autoTestNextCapture_ == 1 && world_.run.tankRunCapturePath_.empty()) {
        RequestCapture("perf_crowd");
        ++autoTestNextCapture_;
    }

    // 1秒ごとに、その1秒の fps・敵の数・画面の中の敵の数を記録する。
    if (autoTestTime_ >= perfNextSample_) {
        perfNextSample_ += 1.0f;
        const auto now = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(now - sampleStart_).count();
        const double fps = seconds > 0.0 ? static_cast<double>(drawnFrames_ - sampleFrames_) / seconds : 0.0;
        sampleStart_ = now;
        sampleFrames_ = drawnFrames_;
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
        const float t = autoTestTime_ - 1.0f;
        const int phase = t >= kSpreadFrom && t < kSpreadTo ? 0 : t >= kCrowdFrom && t < kCrowdTo ? 1 : -1;
        if (phase >= 0) {
            PerfPhase& sum = perfPhases_[static_cast<size_t>(phase)];
            ++sum.samples;
            sum.fpsSum += fps;
            sum.fpsMin = (std::min)(sum.fpsMin, fps);
            sum.aliveSum += alive;
            sum.onScreenSum += onScreen;
        }
        perfLog_ << (perfLog_.tellp() > 0 ? "," : "") << "{\"t\":" << static_cast<int>(t) << ",\"fps\":" << std::fixed << std::setprecision(1)
                 << fps << std::defaultfloat << ",\"alive\":" << alive << ",\"onScreen\":" << onScreen
                 << ",\"bullets\":" << world_.resources.bulletManager_->GetBulletCount() << "}";
    }

    if (autoTestTime_ < kCrowdTo + 0.5f || !world_.run.tankRunCapturePath_.empty()) {
        return;
    }
    auto phaseJson = [](const char* name, const PerfPhase& sum) {
        std::ostringstream text;
        const double n = (std::max)(1, sum.samples);
        text << "{\"name\":\"" << name << "\",\"samples\":" << sum.samples << ",\"fpsAvg\":" << std::fixed << std::setprecision(1)
             << sum.fpsSum / n << ",\"fpsMin\":" << (sum.samples > 0 ? sum.fpsMin : 0.0) << ",\"aliveAvg\":" << sum.aliveSum / n
             << ",\"onScreenAvg\":" << sum.onScreenSum / n << "}";
        return text.str();
    };
    std::ofstream(std::string(kAutoTestDirectory) + "/perf.json")
        << "{\"completed\":true,\"phases\":[" << phaseJson("spread", perfPhases_[0]) << "," << phaseJson("crowd", perfPhases_[1])
        << "],\"separationMsAvg\":" << (separationCalls_ > 0 ? separationSeconds_ * 1000.0 / static_cast<double>(separationCalls_) : 0.0)
        << ",\"samples\":[" << perfLog_.str() << "]}\n";
    autoTest_ = AutoTest::None;
    PostQuitMessage(0);
}

} // namespace gameplay
