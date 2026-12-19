#include "game/run/autotest/SurvivorMortalTest.h"
#include "game/run/session/SurvivorHealPickups.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorLevelUp.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunRecorder.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

namespace gameplay {

namespace {
constexpr float kEndSeconds = 600.0f;
constexpr double kMaxWallSeconds = 2400.0;
constexpr float kSampleSeconds = 30.0f;
/// @brief 自機のまわりこの半径に、この数以上いたら「囲まれた」と数える。
constexpr float kCrowdRadius = 2.5f;
constexpr int kCrowdCount = 6;
/// @brief 強化の画面を読む秒。
constexpr float kReadSeconds = 0.5f;
} // namespace

SurvivorMortalTest::SurvivorMortalTest(SurvivorRunParts& run)
    : SurvivorAutoTest(run), bot_(run.world, run.config, run.rival, run.hero, run.pickups, run.heals, run.options),
      seed_(run.options.ChooseSeed()), start_(std::chrono::steady_clock::now()), nextSample_(kSampleSeconds)
{
    char pick[16]{};
    avoidMainWeapon_ = GetEnvironmentVariableA("MYENGINE_SURVIVOR_MORTAL_PICK", pick, sizeof(pick)) > 0 && std::string(pick) == "nomain";
    aimAtRival_ = GetEnvironmentVariableA("MYENGINE_SURVIVOR_MORTAL_BOSSAIM", nullptr, 0) > 0;
    run_.world.resources.player_->GetVitality().SetDebugNoDamage(false);
    // 動きの乱数は、湧きの乱数と分ける（動き方を変えても、湧きの並びの始まりは同じになる）。
    bot_.Seed(seed_ * 2654435761u + 17u);
    bot_.SetAimAtRival(aimAtRival_);
}

void SurvivorMortalTest::CountHits()
{
    // 同じ更新で2つ以上当たったときは、最後の相手に入れる。
    const auto& player = *run_.world.resources.player_;
    if (player.GetVitality().GetRecords().hits == hits_) {
        return;
    }
    auto& by = hitsBy_[player.GetVitality().GetRecords().lastHit];
    by.first += player.GetVitality().GetRecords().hits - hits_;
    by.second += player.GetVitality().GetRecords().damageTaken - damage_;
    hits_ = player.GetVitality().GetRecords().hits;
    damage_ = player.GetVitality().GetRecords().damageTaken;
    if (firstHitAt_ < 0.0f) {
        firstHitAt_ = run_.state.elapsed;
    }
}

void SurvivorMortalTest::CountCrowd()
{
    const myEngine::Vector3 self = run_.world.resources.player_->GetWorldPosition();
    int crowd = 0;
    for (const ExpEnemy* enemy : run_.world.resources.enemyManager_->GetEnemyPtrs()) {
        if (enemy && !enemy->IsDead()) {
            const myEngine::Vector3 at = enemy->GetWorldPosition();
            crowd += std::hypot(at.x - self.x, at.y - self.y) <= kCrowdRadius ? 1 : 0;
        }
    }
    maxCrowd_ = (std::max)(maxCrowd_, crowd);
    if (crowd >= kCrowdCount) {
        surroundedSeconds_ += (std::max)(0.0f, run_.state.elapsed - lastElapsed_);
    }
    lastElapsed_ = run_.state.elapsed;
}

void SurvivorMortalTest::Sample()
{
    const auto& player = *run_.world.resources.player_;
    const int alive = run_.spawner.CountAlive().total;
    maxAlive_ = (std::max)(maxAlive_, alive);
    if (run_.state.elapsed >= nextSample_) {
        samples_.push_back({{"t", static_cast<int>(std::lround(nextSample_))},
                            {"alive", alive},
                            {"level", run_.state.level},
                            {"hp", player.GetHp()},
                            {"wound", player.GetVitality().GetWound()},
                            {"hits", hits_},
                            {"damage", damage_},
                            {"main", run_.hero.Build().UpgradeTier(0)},
                            {"kills", run_.world.combatFlow->GetDefeatedEnemies()}});
        nextSample_ += kSampleSeconds;
    }
    if (run_.rival.IsSpawned() && atRival_.level < 0) {
        atRival_ = {run_.state.level, static_cast<int>(hits_), run_.hero.Build().UpgradeTier(0), run_.hero.CountOwnedSubWeapons()};
    }
}

double SurvivorMortalTest::WallSeconds() const
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start_).count();
}

void SurvivorMortalTest::ChooseLevelUp()
{
    SurvivorLevelUpScreen& screen = run_.upgradeScreen.Screen();
    if (!run_.config.hud.levelUpScreen || screen.IsClosing() || screen.GetAge() < kReadSeconds) {
        return;
    }
    const auto score = [this](const SurvivorOffer& offer) {
        if (offer.IsMainWeapon()) {
            return avoidMainWeapon_ ? -1 : 2;
        }
        return offer.kind == SurvivorOffer::Kind::SubWeapon ? 1 : 0;
    };
    const auto& offers = run_.levelUp.GetOffers();
    const auto best = std::max_element(offers.begin(), offers.end(), [&](const SurvivorOffer& a, const SurvivorOffer& b) {
        return score(a) < score(b);
    });
    screen.Pick(static_cast<size_t>(best - offers.begin()));
}

void SurvivorMortalTest::Update(float dt)
{
    const auto& player = *run_.world.resources.player_;
    noDamageSeen_ = noDamageSeen_ || player.GetVitality().IsDebugNoDamage();
    CountHits();
    CountCrowd();
    Sample();
    // 宿敵を倒したときは、撃破の演出の終わり（FinishAtRivalDefeat）で終える。
    const bool timeUp = run_.state.elapsed >= kEndSeconds;
    if (player.IsDead() || timeUp || WallSeconds() > kMaxWallSeconds) {
        WriteResult(player.IsDead() ? "dead" : timeUp ? "time" : "timeout");
        Finish();
        return;
    }
    if (run_.levelUp.IsOpen()) {
        ChooseLevelUp();
    } else if (!run_.isPaused()) {
        bot_.Drive(dt);
    }
}

bool SurvivorMortalTest::FinishAtRivalDefeat()
{
    WriteResult("boss");
    Finish();
    return true;
}

void SurvivorMortalTest::WriteResult(const std::string& outcome)
{
    const auto& player = *run_.world.resources.player_;
    nlohmann::json by = nlohmann::json::object();
    for (const auto& [name, value] : hitsBy_) {
        by[name] = {{"hits", value.first}, {"damage", value.second}};
    }
    const nlohmann::json root{{"mortal", true},
                              {"config", survivorrun::ConfigPath()},
                              {"seed", seed_},
                              {"pick", avoidMainWeapon_ ? "nomain" : "main"},
                              {"build", run_.recorder.BuildRecord()},
                              {"shake", run_.recorder.ShakeRecord()},
                              {"bossAim", aimAtRival_},
                              {"surroundedSeconds", std::round(surroundedSeconds_ * 10.0) / 10.0},
                              {"levelAtBoss", atRival_.level},
                              {"hitsAtBoss", atRival_.hits},
                              {"mainAtBoss", atRival_.mainTier},
                              {"subsAtBoss", atRival_.subWeapons},
                              {"maxCrowd", maxCrowd_},
                              {"invincibleBlocked", player.GetVitality().GetRecords().invincibleBlocked},
                              {"contactKnockback", run_.config.health.contactKnockback},
                              {"hurtInvincible", run_.config.health.hurtInvincible},
                              {"mainOfferPity", run_.config.heroes.mainOfferPity},
                              {"subWeaponPower", run_.config.heroes.subWeaponPower},
                              {"outcome", outcome},
                              {"seconds", run_.state.elapsed},
                              {"killer", outcome == "dead" ? player.GetVitality().GetRecords().lastHit : std::string()},
                              {"hits", hits_},
                              {"damageTaken", damage_},
                              {"hpLost", player.GetVitality().GetRecords().hpLost},
                              {"firstHitAt", firstHitAt_},
                              {"hitsBy", by},
                              {"level", run_.state.level},
                              {"kills", run_.world.combatFlow->GetDefeatedEnemies()},
                              {"maxAlive", maxAlive_},
                              {"maxHp", player.GetMaxHp()},
                              {"healed", player.GetVitality().GetRecords().healed},
                              {"healsCollected", run_.heals.GetStats().collected},
                              {"ultimates", run_.hero.GetUltimateUses()},
                              {"levelTimes", run_.state.levelTimes},
                              {"picks", run_.levelUp.GetLog()},
                              {"noDamageSeen", noDamageSeen_},
                              {"wallSeconds", WallSeconds()},
                              {"samples", samples_}};
    WriteTestFile("autotest.json", root.dump());
}

} // namespace gameplay
