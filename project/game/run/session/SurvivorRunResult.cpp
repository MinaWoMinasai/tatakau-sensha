#include "game/run/session/SurvivorRunController.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>

// 育つ戦車の試作の結果画面と、遊んだ記録・fps の記録。

namespace gameplay {

using namespace survivorrun;

bool SurvivorRunController::UsesResultScreen() const
{
    return config_.heroes.single && test_.mode == AutoTest::None;
}

bool SurvivorRunController::IsResultVisible() const
{
    return world_.combatFlow->IsResultShown();
}

void SurvivorRunController::RefreshResult(int selection)
{
    if (!resultText_ || !resultMenu_ || UsesResultScreen()) {
        return;
    }
    const auto& player = *world_.resources.player_;
    std::ostringstream text;
    // 機体の遊び方（計画書 p4 の K5）：機体・進んだ波・死因・組み立て・スコアの内訳。
    const HeroScore score = ComputeHeroScore();
    auto fixed = [](float value) {
        std::ostringstream out;
        out << value;
        return out.str();
    };
    text << "機体　　　　　" << Hero().name << "\n"
         << "進んだ所　　　"
         << (IsBossStage(config_, state_) ? std::string("ボスの波") : "波 " + std::to_string(state_.stage + 1) + "/" + std::to_string(config_.waves.count))
         << (score.boss ? "　ボス撃破" : "") << "　　時間 " << Clock(state_.elapsed) << "\n"
         << (state_.cleared ? std::string()
                      : "死因　　　　　" + (player.GetSurvivorLastHit().empty() ? std::string("不明") : player.GetSurvivorLastHit()) + "\n")
         << "撃破　　　　　" << world_.combatFlow->GetDefeatedEnemies() << "　　受けたダメージ " << player.GetSurvivorDamageTaken()
         << "　　修理 " << repairs_ << " 回\n"
         << "強化の段　　　主武器 " << UpgradeTier(0) << "・Q " << UpgradeTier(survivor::kUltimateTarget) << "\n"
         << "パーク　　　　" <<
        [&] {
            std::string names;
            int owned = 0;
            for (size_t i = 0; i < Perks().size(); ++i) {
                if (PerkTier(i) > 0) {
                    names += (owned == 0 ? "" : owned % 4 == 0 ? "\n　　　　　　　" : "・") + Perks()[i].name;
                    ++owned;
                }
            }
            return owned > 0 ? names : std::string("なし");
        }()
         << "\n"
         << "スコア　　　　進んだ波 " << score.waves << " × " << fixed(config_.waves.scorePerWave) << "　＋　稼いだポイント "
         << score.points << " × " << fixed(config_.waves.scorePerPoint) << "　＋　ボス "
         << (score.boss ? fixed(config_.waves.scoreBoss) : std::string("0")) << "\n"
         << "　　　　　　　＝ " << score.total << "\n"
         << "解放ポイント　+" << heroAwardGained_
         << (heroAwardBonus_ > 0 ? "（初クリア +" + std::to_string(heroAwardBonus_) + "）" : std::string()) << "　　合計 "
         << heroSave_.points << "\n"
         << "次の機体　　　" << NextHeroText();
    resultText_->SetText(text.str());
    std::ostringstream menu;
    menu << (selection == 0 ? "> " : "   ") << "もう1回（R）\n" << (selection == 1 ? "> " : "   ") << "タイトルへ";
    resultMenu_->SetText(menu.str());
}

void SurvivorRunController::SampleFps()
{
    const auto now = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(now - fpsClock_).count();
    if (seconds < 5.0) {
        return;
    }
    fpsSamples_.push_back(static_cast<float>(static_cast<double>(test_.drawnFrames - fpsFrames_) / seconds));
    fpsClock_ = now;
    fpsFrames_ = test_.drawnFrames;
}

void SurvivorRunController::WriteRunLog()
{
    if (!myEngine::kDeveloperTools || world_.titleDemoController->IsTitleDemo()) {
        return;
    }
    // 自分で遊んだ回を後で見比べるための記録。自動確認では同じ名前に上書きする。
    const std::string directory = std::string(kAutoTestDirectory) + "/runs";
    std::error_code ignored;
    std::filesystem::create_directories(directory, ignored);
    // MYENGINE_SURVIVOR_RUN_LOG=名前：自動確認でも別の名前で残す（機体ごとに何回か通して比べる。K8）。
    std::string name = "autotest";
    wchar_t logName[64]{};
    if (const DWORD length = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_RUN_LOG", logName, 64); test_.mode != AutoTest::None && length > 0 && length < 64) {
        name.clear();
        for (DWORD i = 0; i < length; ++i) {
            name.push_back(static_cast<char>(logName[i]));
        }
    }
    if (test_.mode == AutoTest::None) {
        SYSTEMTIME time{};
        GetLocalTime(&time);
        std::ostringstream stamp;
        stamp << std::setfill('0') << time.wYear << std::setw(2) << time.wMonth << std::setw(2) << time.wDay << "_" << std::setw(2)
              << time.wHour << std::setw(2) << time.wMinute << std::setw(2) << time.wSecond;
        name = stamp.str();
    }
    const auto& player = *world_.resources.player_;
    float fpsMin = 0.0f, fpsSum = 0.0f;
    for (size_t i = 0; i < fpsSamples_.size(); ++i) {
        fpsMin = i == 0 ? fpsSamples_[i] : (std::min)(fpsMin, fpsSamples_[i]);
        fpsSum += fpsSamples_[i];
    }
    std::ofstream output(directory + "/run_" + name + ".json");
    output << "{\"cleared\":" << (state_.cleared ? "true" : "false") << ",\"seconds\":" << state_.elapsed << ",\"level\":" << state_.level
           << ",\"kills\":" << world_.combatFlow->GetDefeatedEnemies() << ",\"damageTaken\":" << world_.combatFlow->GetDamageTaken()
           << ",\"primary\":\"" << formKey_ << "\",\"threatStage\":" << spawner_.GetThreatStage() << ",\"rings\":" << spawner_.GetStats().rings
           << ",\"rivalSpawnedAt\":" << rival_.GetSpawnedAt() << ",\"rivalDefeatedAt\":" << rival_.GetDefeatedAt() << ",\"stage\":" << state_.stage + 1
           << ",\"money\":" << state_.points << ",\"levelTimes\":[";
    for (size_t i = 0; i < state_.levelTimes.size(); ++i) {
        output << (i ? "," : "") << std::lround(state_.levelTimes[i]);
    }
    output << "]"
           << ",\"heat\":{\"overheats\":" << player.GetHeat().GetOverheatCount() << ",\"secondsAbove70\":" << heatHighSeconds_
           << ",\"railShots\":" << player.GetSpecialCombatStats().railShots << "},\"fps\":{\"min\":" << fpsMin << ",\"avg\":"
           << (fpsSamples_.empty() ? 0.0f : fpsSum / static_cast<float>(fpsSamples_.size())) << ",\"samples\":"
           << fpsSamples_.size() << "}";
    // 機体の遊び方の記録（計画書 p4 の K8）：進んだ波・生き延びた秒・毎秒のダメージ・受けたダメージ・回復した量・死因・買った物・Q の回数。
    const HeroScore score = ComputeHeroScore();
    output << ",\"hero\":{\"key\":\"" << Hero().key << "\",\"wave\":" << state_.stage + 1 << ",\"wavesCleared\":" << score.waves
           << ",\"waveCount\":" << config_.waves.count << ",\"boss\":" << (score.boss ? "true" : "false")
           << ",\"dead\":" << (player.IsDead() ? "true" : "false") << ",\"runSeconds\":" << state_.runSeconds
           << ",\"damageDealt\":" << state_.damageDealt
           << ",\"dps\":" << (state_.runSeconds > 0.0f ? static_cast<float>(state_.damageDealt) / state_.runSeconds : 0.0f)
           << ",\"damageTaken\":" << player.GetSurvivorDamageTaken() << ",\"healed\":" << player.GetSurvivorHealed() << ",\"deathCause\":\""
           << (player.IsDead() ? player.GetSurvivorLastHit() : std::string()) << "\",\"ultimates\":" << GetUltimateUses()
           << ",\"pointsEarned\":" << state_.pointsEarned << ",\"score\":" << score.total << ",\"repairs\":" << repairs_
           << ",\"damageBy\":{\"shockwave\":" << GetShockwaveDamage() << ",\"ultimateShots\":" << UltimateBehavior().GetShots()
           << ",\"primaryShots\":" << player.GetPrimaryAttackCount() << "}"
           << ",\"bossAt\":" << (score.boss ? rival_.GetDefeatedAt() : -1.0f) << ",\"kills\":" << world_.combatFlow->GetDefeatedEnemies()
           << ",\"repairSpent\":" << repairSpent_ << ",\"shopSpent\":" << shopSpent_ << ",\"tiers\":[" << upgradeTiers_[0] << ","
           << upgradeTiers_[1] << "],\"bought\":[";
    for (size_t i = 0; i < shopLog_.size(); ++i) {
        output << (i ? "," : "") << "\"" << shopLog_[i] << "\"";
    }
    output << "],\"waves\":[";
    for (size_t i = 0; i < state_.waveRecords.size(); ++i) {
        const SurvivorWaveRecord& r = state_.waveRecords[i];
        output << (i ? "," : "") << "{\"wave\":" << r.wave << ",\"points\":" << r.points << ",\"damage\":" << r.damage << ",\"wound\":" << r.wound
               << ",\"hp\":" << r.hp << ",\"maxHp\":" << r.maxHp << "}";
    }
    output << "]}";
    output << "}\n";
}

} // namespace gameplay
