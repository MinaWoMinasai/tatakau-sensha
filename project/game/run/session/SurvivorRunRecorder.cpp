#include "game/run/session/SurvivorRunRecorder.h"
#include "game/debug/MenuFlow.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/run/session/SurvivorWaveShop.h"
#include "game/session/GameplaySystems.h"
#include "game/settings/UserSettings.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <numeric>

namespace gameplay {

using namespace survivorrun;

namespace {
constexpr double kFpsSeconds = 5.0;
/// @brief 熱がこの割合を超えたら「高い」と数える。
constexpr float kHighHeatRatio = 0.7f;
/// @brief ゆれの強さがこれを超えたら「強い」と数える。
constexpr float kStrongShake = 0.5f;
constexpr const char* kPlayLogPath = "save/playlog.jsonl";

double RoundTo(double value, double scale)
{
    return std::round(value * scale) / scale;
}

/// @brief 今の日時を、format（年・月・日・時・分・秒の順）の形の文字にする。
std::string FormatNow(const char* format)
{
    SYSTEMTIME now{};
    GetLocalTime(&now);
    char text[32]{};
    sprintf_s(text, format, now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
    return text;
}
} // namespace

void SurvivorRunRecorder::Start()
{
    fpsClock_ = std::chrono::steady_clock::now();
}

void SurvivorRunRecorder::SampleFps()
{
    const auto now = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(now - fpsClock_).count();
    if (seconds < kFpsSeconds) {
        return;
    }
    fpsSamples_.push_back(static_cast<float>(static_cast<double>(options_.drawnFrames - fpsFrames_) / seconds));
    fpsClock_ = now;
    fpsFrames_ = options_.drawnFrames;
}

void SurvivorRunRecorder::CountHeat(float dt)
{
    const PlayerHeat& heat = world_.resources.player_->GetWeapons().GetHeat();
    if (heat.GetHeat() >= heat.GetMaxHeat() * kHighHeatRatio) {
        heatHighSeconds_ += dt;
    }
}

void SurvivorRunRecorder::CountShake(float dt)
{
    // 残り時間が前のフレームより増えたら、ゆれが始まったか、強まって延びた（同じフレームに何度起きても1回）。
    const float remaining = world_.cameraShake.GetRemainingSeconds();
    if (remaining > shake_.previousTimer + 0.0001f) {
        const float power = world_.cameraShake.GetPeakPower() * usersettings::ShakeScale();
        ++shake_.count;
        shake_.strong += power > kStrongShake ? 1 : 0;
        shake_.powerSum += power;
        shake_.powerMax = (std::max)(shake_.powerMax, power);
    }
    shake_.activeSeconds += remaining > 0.0f ? dt : 0.0f;
    shake_.seconds += dt;
    shake_.previousTimer = remaining;
}

void SurvivorRunRecorder::RestartHits()
{
    hitsBase_ = world_.resources.player_->GetVitality().GetRecords().hits;
}

nlohmann::json SurvivorRunRecorder::BuildRecord() const
{
    const SurvivorHeroBuild& build = hero_.Build();
    nlohmann::json subs = nlohmann::json::object(), perks = nlohmann::json::object(), skills = nlohmann::json::object();
    const auto add = [](nlohmann::json& to, const std::string& name, int tier) {
        if (tier > 0) {
            to[name] = tier;
        }
    };
    for (size_t i = 0; i < survivor::kSubWeaponCount; ++i) {
        const auto weapon = static_cast<survivor::SubWeapon>(i);
        add(subs, survivor::GetSubWeaponInfo(weapon).name, hero_.SubWeaponTier(weapon));
    }
    for (size_t i = 0; i < build.Perks().size(); ++i) {
        add(perks, build.Perks()[i].name, build.PerkTier(i));
    }
    for (size_t i = 0; i < survivor::kHeroSkillCount; ++i) {
        const auto skill = static_cast<survivor::HeroSkill>(i);
        add(skills, survivor::GetHeroSkillInfo(skill).name, build.SkillTier(skill));
    }
    // 秒は 0.1 秒に丸める。まだなら -1（主武器が上がりきった秒、ボスが出た秒・倒した秒）。
    const auto at = [](float seconds) {
        return seconds < 0.0f ? -1.0 : RoundTo(seconds, 10.0);
    };
    return {{"mainTier", build.UpgradeTier(0)},
            {"subs", subs},
            {"perks", perks},
            {"skills", skills},
            {"mainOffers", build.GetMainOffers()},
            {"levelUps", build.GetLevelUpsOpened()},
            {"mainMaxedAt", at(hero_.GetMainMaxedAt())},
            {"bossAt", at(rival_.GetSpawnedAt())},
            {"bossDefeatedAt", at(rival_.GetDefeatedAt())}};
}

nlohmann::json SurvivorRunRecorder::ShakeRecord() const
{
    const double seconds = (std::max)(0.001f, shake_.seconds);
    const auto round = [](double value) {
        return RoundTo(value, 1000.0);
    };
    return {{"count", shake_.count},
            {"perSecond", round(shake_.count / seconds)},
            {"strong", shake_.strong},
            {"meanPower", round(shake_.count > 0 ? shake_.powerSum / shake_.count : 0.0)},
            {"maxPower", round(shake_.powerMax)},
            {"powerPerSecond", round(shake_.powerSum / seconds)},
            {"activeRatio", round(shake_.activeSeconds / seconds)},
            {"blastShake", config_.hud.blastShake}};
}

std::string SurvivorRunRecorder::PlayLogPath()
{
    // MYENGINE_PLAYLOG_FILE=場所：書く場所を替える（記録の確認用。画面の出入りの確認や隠した窓でも書く）。
    char value[MAX_PATH]{};
    if (const DWORD length = GetEnvironmentVariableA("MYENGINE_PLAYLOG_FILE", value, MAX_PATH); length > 0 && length < MAX_PATH) {
        return value;
    }
    const bool checking = menuflow::IsActive() || GetEnvironmentVariableA("MYENGINE_HIDDEN_WINDOW", nullptr, 0) > 0;
    return checking ? std::string() : std::string(kPlayLogPath);
}

void SurvivorRunRecorder::AppendPlayLog(const std::string& outcome)
{
    // 人が遊んだ回だけ：自動確認・タイトルの後ろでは書かない。
    const bool played = !options_.IsAutomatic() && !options_.speedTest && !world_.titleDemoController->IsTitleDemo();
    if (playLogWritten_ || !played || state_.elapsed <= 0.0f) {
        return;
    }
    playLogWritten_ = true;
    const std::filesystem::path file(PlayLogPath());
    if (file.empty()) {
        return;
    }
    const auto& player = *world_.resources.player_;
    nlohmann::json line{{"at", FormatNow("%04u-%02u-%02uT%02u:%02u:%02u")},
                        {"outcome", outcome},
                        {"seconds", RoundTo(state_.elapsed, 10.0)},
                        {"level", state_.level},
                        {"kills", world_.combatFlow->GetDefeatedEnemies()},
                        {"hits", player.GetVitality().GetRecords().hits - hitsBase_},
                        {"killer", outcome == "dead" ? player.GetVitality().GetRecords().lastHit : std::string()}};
    line.update(BuildRecord());
    std::error_code error;
    if (file.has_parent_path()) {
        std::filesystem::create_directories(file.parent_path(), error);
    }
    std::ofstream(file, std::ios::app) << line.dump() << "\n";
}

std::string SurvivorRunRecorder::RunLogName() const
{
    if (!options_.IsAutomatic()) {
        return FormatNow("%u%02u%02u_%02u%02u%02u");
    }
    // 自動確認では同じ名前に上書きする。MYENGINE_SURVIVOR_RUN_LOG=名前：別の名前で残す（機体ごとに何回か通して比べる）。
    char name[64]{};
    const DWORD length = GetEnvironmentVariableA("MYENGINE_SURVIVOR_RUN_LOG", name, sizeof(name));
    return length > 0 && length < sizeof(name) ? std::string(name) : std::string("autotest");
}

nlohmann::json SurvivorRunRecorder::HeroRecord(const SurvivorScore& score) const
{
    const auto& player = *world_.resources.player_;
    const SurvivorWaveShop::Stats& shop = shop_.GetStats();
    nlohmann::json waves = nlohmann::json::array();
    for (const SurvivorWaveRecord& wave : state_.waveRecords) {
        waves.push_back({{"wave", wave.wave},
                         {"points", wave.points},
                         {"damage", wave.damage},
                         {"wound", wave.wound},
                         {"hp", wave.hp},
                         {"maxHp", wave.maxHp}});
    }
    return {{"key", hero_.Hero().key},
            {"wave", state_.stage + 1},
            {"wavesCleared", score.waves},
            {"waveCount", config_.waves.count},
            {"boss", score.boss},
            {"dead", player.IsDead()},
            {"runSeconds", state_.runSeconds},
            {"damageDealt", state_.damageDealt},
            {"dps", state_.runSeconds > 0.0f ? static_cast<float>(state_.damageDealt) / state_.runSeconds : 0.0f},
            {"damageTaken", player.GetVitality().GetRecords().damageTaken},
            {"healed", player.GetVitality().GetRecords().healed},
            {"deathCause", player.IsDead() ? player.GetVitality().GetRecords().lastHit : std::string()},
            {"ultimates", hero_.GetUltimateUses()},
            {"pointsEarned", state_.pointsEarned},
            {"score", score.total},
            {"repairs", shop.repairs},
            {"damageBy",
             {{"shockwave", hero_.GetShockwaveDamage()},
              {"ultimateShots", hero_.UltimateBehavior().GetShots()},
              {"primaryShots", player.GetWeapons().GetPrimaryAttackCount()}}},
            {"bossAt", score.boss ? rival_.GetDefeatedAt() : -1.0f},
            {"kills", world_.combatFlow->GetDefeatedEnemies()},
            {"repairSpent", shop.repairSpent},
            {"shopSpent", shop.spent},
            {"tiers", hero_.Build().GetUpgradeTiers()},
            {"bought", shop.log},
            {"waves", waves}};
}

void SurvivorRunRecorder::WriteRunLog(const SurvivorScore& score) const
{
    if (!myEngine::kDeveloperTools || world_.titleDemoController->IsTitleDemo()) {
        return;
    }
    const std::string directory = std::string(kAutoTestDirectory) + "/runs";
    std::error_code ignored;
    std::filesystem::create_directories(directory, ignored);
    const auto& player = *world_.resources.player_;
    const float fpsSum = std::accumulate(fpsSamples_.begin(), fpsSamples_.end(), 0.0f);
    const bool hasFps = !fpsSamples_.empty();
    std::vector<long> levelTimes;
    for (const float at : state_.levelTimes) {
        levelTimes.push_back(std::lround(at));
    }
    const nlohmann::json root{{"cleared", state_.cleared},
                              {"seconds", state_.elapsed},
                              {"level", state_.level},
                              {"kills", world_.combatFlow->GetDefeatedEnemies()},
                              {"damageTaken", world_.combatFlow->GetDamageTaken()},
                              {"primary", hero_.GetWeaponKey()},
                              {"threatStage", spawner_.GetThreatStage()},
                              {"rings", spawner_.GetStats().rings},
                              {"rivalSpawnedAt", rival_.GetSpawnedAt()},
                              {"rivalDefeatedAt", rival_.GetDefeatedAt()},
                              {"stage", state_.stage + 1},
                              {"money", state_.points},
                              {"levelTimes", levelTimes},
                              {"heat",
                               {{"overheats", player.GetWeapons().GetHeat().GetOverheatCount()},
                                {"secondsAbove70", heatHighSeconds_},
                                {"railShots", player.GetWeapons().GetSpecialCombatStats().railShots}}},
                              {"fps",
                               {{"min", hasFps ? *std::min_element(fpsSamples_.begin(), fpsSamples_.end()) : 0.0f},
                                {"avg", hasFps ? fpsSum / static_cast<float>(fpsSamples_.size()) : 0.0f},
                                {"samples", fpsSamples_.size()}}},
                              {"hero", HeroRecord(score)}};
    std::ofstream(directory + "/run_" + RunLogName() + ".json") << root.dump() << "\n";
}

} // namespace gameplay
