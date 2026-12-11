#include "game/run/autotest/SurvivorSectorTest.h"
#include "game/run/session/EnemySeparation.h"
#include "game/run/session/SurvivorAudio.h"
#include "game/run/session/SurvivorHealPickups.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorHeroRoster.h"
#include "game/run/session/SurvivorInventory.h"
#include "game/run/session/SurvivorLevelUp.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunHud.h"
#include "game/run/session/SurvivorRunRecorder.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/run/session/SurvivorTuning.h"
#include "game/run/session/SurvivorWaveShop.h"
#include "game/session/GameplaySystems.h"
#include <filesystem>
#include <sstream>

// 区画を通す自動確認の結果（autotest.json）のうち、出撃の部品から読める値をまとめる。

namespace gameplay {

using namespace survivorrun;

namespace {
/// @brief 設定の切り替えを全部切り、0 にできる数字を 0 にする（保存で残るかを確かめる）。
survivor::SpawnConfig TurnOff(survivor::SpawnConfig config)
{
    config.growth.enabled = config.glow.neon.enabled = false;
    config.hud.compact = config.hud.hurtNumbers = config.hud.levelUpScreen = config.hud.levelUpEffect = false;
    config.spawnForward = config.spawnSide = config.spawnBack = 0.0f;
    config.separation = {};
    config.heroes.healDropHeal = config.heroes.fillerHeal = config.heroes.fillerPower = 0.0f;
    config.heroes.fillerMaxHp = 0;
    config.timeline.clear();
    return config;
}

/// @brief 機体・パーク・副武器の数字を、いつもと違う大きい値にする（保存で残るかを確かめる）。
survivor::SpawnConfig TurnUp(survivor::SpawnConfig config)
{
    for (survivor::HeroDefinition& hero : config.heroes.heroes) {
        hero.walkSpeed = 3.5f;
        hero.critChance = 0.2f;
        hero.innatePerk = "crit";
        hero.innatePerkTier = 2;
    }
    survivor::PerkDefinition all{"testAll", "全部入り", "確認用", 321, 2, {}};
    for (size_t i = 0; i < survivor::kPerkStatCount; ++i) {
        const auto stat = static_cast<survivor::PerkStat>(i);
        all.effects.push_back({stat, survivor::GetPerkStatInfo(stat).max});
    }
    config.shop.perks.insert(config.shop.perks.begin(), all);
    survivor::SubWeaponConfig::ForEach(config.subWeapons, [](survivor::SubWeapon, auto& numbers) {
        using Numbers = std::remove_reference_t<decltype(numbers)>;
        const auto toHigh = [](const char*, const char*, auto& value, auto, auto high) {
            value = high;
        };
        Numbers::Fields(numbers, toHigh);
        for (auto& tier : numbers.tiers) {
            Numbers::Tier::Fields(tier, toHigh);
        }
    });
    return config;
}

/// @brief 調整パネルの保存：設定を前のファイルの上へ書いて読み戻し、全部の値が同じになるか。
bool ConfigSurvivesSaving(const survivor::SpawnConfig& config)
{
    const std::string path = std::string(kAutoTestDirectory) + "/config_roundtrip.json";
    std::error_code ignored;
    std::filesystem::copy_file(ConfigPath(), path, std::filesystem::copy_options::overwrite_existing, ignored);
    const auto survives = [&path](const survivor::SpawnConfig& saved) {
        std::string error;
        survivor::SpawnConfig loaded;
        return survivor::SaveSpawnConfig(path, saved, error) && survivor::LoadSpawnConfig(path, loaded, error) &&
               survivor::SpawnConfigText(survivor::SpawnConfig{}) != survivor::SpawnConfigText(saved) &&
               loaded.heroes.heroes.size() == saved.heroes.heroes.size() &&
               survivor::SpawnConfigText(loaded) == survivor::SpawnConfigText(saved);
    };
    return survives(config) && survives(TurnOff(config)) && survives(TurnUp(config));
}

/// @brief 技と副武器の記録（「,"名前":値」の並び）を、1つのまとまりにする。
nlohmann::json AbilityRecords(const SurvivorHero& hero)
{
    std::ostringstream text;
    hero.AppendAbilityRecords(text);
    hero.AppendSubWeaponRecords(text);
    const std::string fields = text.str();
    return fields.empty() ? nlohmann::json::object() : nlohmann::json::parse("{" + fields.substr(1) + "}");
}

nlohmann::json EliteReport(const SurvivorRunParts& run)
{
    const auto& stats = run.spawner.Elites().GetStats();
    return {{"erratic", stats.erratic},   {"healers", stats.spawned[0]},  {"warpers", stats.spawned[1]},
            {"layers", stats.spawned[2]}, {"heals", stats.heals},         {"healedHp", stats.healedHp},
            {"warps", stats.warps},       {"minesLaid", stats.minesLaid}, {"mineExplosions", stats.mineExplosions},
            {"mineHits", stats.mineHits}};
}

/// @brief 機体・レベルアップ・湧き方・回復の値。
nlohmann::json HeroReport(const SurvivorRunParts& run)
{
    using Kind = SurvivorPlayerNumbers::Kind;
    const auto& player = *run.world.resources.player_;
    const SurvivorHeroBuild& build = run.hero.Build();
    const SurvivorSpawner::Stats& spawns = run.spawner.GetStats();
    const SurvivorHealPickups::Stats& heals = run.heals.GetStats();
    const SurvivorPlayerNumbers& numbers = run.hud.PlayerNumbers();
    nlohmann::json root{
        {"enabled", true},
        {"key", run.hero.Hero().key},
        {"primary", run.hero.GetWeaponKey()},
        {"ultimateUses", run.hero.GetUltimateUses()},
        {"heroLevel", run.state.level},
        {"heroLevelUps", run.levelUp.GetLog().size()},
        {"skillTiers", build.GetSkillTiers()},
        {"fillers", build.GetFillersTaken()},
        {"fillerMaxHp", build.GetFillerMaxHp()},
        {"fillerPower", build.GetFillerPower()},
        {"crits", player.GetWeapons().GetCrits()},
        {"critNumbers", run.hud.DamageNumbers().GetCriticalCount()},
        {"hurtNumbers", {numbers.GetSpawnedCount(Kind::Hurt), numbers.GetSpawnedCount(Kind::Heal), numbers.GetSpawnedCount(Kind::Revive)}},
        {"hpLost", player.GetVitality().GetRecords().hpLost},
        {"levelUpBursts", run.levelUp.GetBursts()},
        {"levelUpPushed", run.levelUp.GetPushed()},
        {"guardBlocks", player.GetVitality().GetRecords().guardBlocks},
        {"revivesUsed", player.GetVitality().GetRecords().revivesUsed},
        {"expBonus", run.state.expBonus},
        {"growthSpawned", spawns.growthSpawned},
        {"growthAliveMax", spawns.growthAliveMax},
        {"surges", spawns.surges},
        {"enemyHpScaleEnd", run.spawner.EnemyHpScale()},
        {"enemySpeedScaleEnd", run.spawner.EnemySpeedScale()},
        {"healsDropped", heals.dropped},
        {"healsBigDropped", heals.bigDropped},
        {"healsCollected", heals.collected},
        {"healedByPickups", heals.healed},
        {"areaScale", run.hero.HeroAreaScale()},
        {"levelUpLog", run.levelUp.GetLog()},
        {"subWeaponTiers", run.hero.GetSubWeaponTiers()},
        {"timelineEvents", spawns.timelineEvents},
        {"spawnSectors", spawns.sectors},
        {"separationDeepPairsAvg", run.separation.GetStats().AverageDeepPairs()},
        {"separationDeepPairsMax", run.separation.GetStats().deepPairsMax},
        {"midBossKills", spawns.midBossKills},
        {"ultimateCharge", run.hero.GetUltimateCharge()},
        {"ultimateFullAt", run.hero.GetUltimateFullAt()},
        {"ultimateFills", run.hero.GetUltimateFills()},
        {"overheats", player.GetWeapons().GetHeat().GetOverheatCount()},
        {"roundsCounted", player.GetWeapons().GetRounds() >= 0},
        {"bulletDamage", player.GetStats().bulletDamage},
        {"primaryShots", player.GetWeapons().GetPrimaryAttackCount()}};
    root.update(AbilityRecords(run.hero));
    return root;
}

nlohmann::json WaveReport(const SurvivorRunParts& run)
{
    const auto& player = *run.world.resources.player_;
    nlohmann::json records = nlohmann::json::array();
    for (const SurvivorWaveRecord& wave : run.state.waveRecords) {
        records.push_back({{"wave", wave.wave},
                           {"points", wave.points},
                           {"damage", wave.damage},
                           {"capped", wave.capped},
                           {"wound", wave.wound},
                           {"hp", wave.hp},
                           {"maxHp", wave.maxHp},
                           {"seconds", wave.seconds}});
    }
    return {{"count", run.config.waves.count},
            {"seconds", run.config.waves.seconds},
            {"maxHp", player.GetMaxHp()},
            {"damageTaken", player.GetVitality().GetRecords().damageTaken},
            {"damageCapped", player.GetVitality().GetRecords().capped},
            {"hits", player.GetVitality().GetRecords().hits},
            {"sameSourceBlocked", player.GetVitality().GetRecords().sameSourceBlocked},
            {"invincibleBlocked", player.GetVitality().GetRecords().invincibleBlocked},
            {"repairs", run.shop.GetStats().repairs},
            {"repairSpent", run.shop.GetStats().repairSpent},
            {"points", run.state.points},
            {"records", records}};
}

nlohmann::json ShopReport(const SurvivorRunParts& run)
{
    const SurvivorHeroBuild& build = run.hero.Build();
    std::string perks;
    for (size_t i = 0; i < build.Perks().size(); ++i) {
        if (const int tier = build.PerkTier(i); tier > 0) {
            perks += (perks.empty() ? "" : " ") + build.Perks()[i].key + (tier > 1 ? std::to_string(tier) : std::string());
        }
    }
    const SurvivorWaveShop::Stats& stats = run.shop.GetStats();
    return {{"spent", stats.spent}, {"rerolls", stats.rerolls}, {"tiers", build.GetUpgradeTiers()},
            {"perks", perks},       {"bought", stats.log},      {"maxHp", run.world.resources.player_->GetMaxHp()}};
}

/// @brief 機体のセーブ：書いて読み直し、同じになるか。結果画面で足した解放ポイント・次の機体まで。
nlohmann::json SaveReport(const SurvivorRunParts& run)
{
    const survivor::HeroSave& save = run.roster.GetSave();
    std::string error;
    survivor::HeroSave loaded;
    const bool same = survivor::SaveHeroSave(run.roster.SavePath(), save, error) &&
                      survivor::LoadHeroSave(run.roster.SavePath(), loaded, error) && loaded == save;
    return {{"roundTrip", same},
            {"points", save.points},
            {"gained", run.roster.GetGained()},
            {"bonus", run.roster.GetBonus()},
            {"unlocked", save.unlocked.size()},
            {"selected", save.selected},
            {"sorties", save.sorties},
            {"next", run.roster.NextHeroText()}};
}
} // namespace

nlohmann::json BuildSectorReport(const SurvivorRunParts& run)
{
    const auto& player = *run.world.resources.player_;
    const SurvivorSpawner::Stats& spawns = run.spawner.GetStats();
    return {
        {"configRoundTrip", ConfigSurvivesSaving(run.tuning.ConfigForSaving())},
        {"audio", {{"loaded", run.audio.GetLoadedFiles()}, {"missing", run.audio.GetMissingFiles()}, {"plays", run.audio.GetPlayCounts()}}},
        {"elites", EliteReport(run)},
        {"defeated", run.world.combatFlow->GetDefeatedEnemies()},
        {"swarms", spawns.swarms},
        {"fullRun", run.options.fullRun},
        {"stage", run.state.stage + 1},
        {"bossDefeated", IsBossStage(run.config, run.state) && run.rival.IsDefeated()},
        {"bossDefeatedAt", run.rival.GetDefeatedAt()},
        {"completed", run.state.cleared},
        {"cleared", run.state.cleared},
        {"sectorSeconds", run.state.elapsed},
        {"resultState", static_cast<int>(run.world.combatFlow->GetState())},
        {"level", run.state.level},
        {"maxHp", player.GetMaxHp()},
        {"expCollected", run.state.expCollected},
        {"expDropped", run.state.expDropped},
        {"overheats", player.GetWeapons().GetHeat().GetOverheatCount()},
        {"heatMax", player.GetWeapons().GetHeat().GetMaxHeat()},
        {"shake", run.recorder.ShakeRecord()},
        {"build", run.recorder.BuildRecord()},
        {"threatStage", run.spawner.GetThreatStage()},
        {"rings", spawns.rings},
        {"rivalSpawnedAt", run.rival.GetSpawnedAt()},
        {"rivalDefeatedAt", run.rival.GetDefeatedAt()},
        {"wavesSkipped", spawns.wavesSkipped},
        {"heavySquares", spawns.heavySquares},
        {"lungePentagons", spawns.lungePentagons},
        {"damageNumbers", run.hud.DamageNumbers().GetSpawnedCount()},
        {"hero", HeroReport(run)},
        {"waves", WaveReport(run)},
        {"shop", ShopReport(run)},
        {"result",
         {{"lastHit", player.GetVitality().GetRecords().lastHit},
          {"dead", player.IsDead()},
          {"pointsEarned", run.state.pointsEarned},
          {"score", ComputeScore(run.config, run.state, run.rival.IsDefeated()).total}}},
        {"heroSave", SaveReport(run)},
        {"inventoryOpens", run.inventory.GetOpens()},
        {"money", run.state.points}};
}

} // namespace gameplay
