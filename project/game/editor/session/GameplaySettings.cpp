#include "game/editor/session/GameplaySettings.h"
#include "game/session/GameplaySystems.h"
#include "game/weapon/CombatTypes.h"
#include "RuntimeProfiler.h"
#include "StartupTrace.h"
#include "game/ui/TankCombatNeonGeometry.h"
#include "game/effects/TankSpecialNeonGeometry.h"
#include "CollisionConfig.h"
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

#include "game/session/GameplayHelpers.h"

namespace gameplay {

using namespace detail;

void GameplaySettings::LoadBalanceEditorFromJson(const nlohmann::json& balanceJson)
{
    if (!balanceJson.is_object()) {
        return;
    }

    world_.resources.balanceEditor_.defaultRandomSpawnEnabled =
        ReadCustomBool(balanceJson, "defaultRandomSpawnEnabled", world_.resources.balanceEditor_.defaultRandomSpawnEnabled);
    if (balanceJson.contains("player") && balanceJson["player"].is_object()) {
        const nlohmann::json& playerJson = balanceJson["player"];
        world_.resources.balanceEditor_.playerMaxHp = ReadCustomInt(playerJson, "maxHp", world_.resources.balanceEditor_.playerMaxHp);
        world_.resources.balanceEditor_.playerReloadSpeed =
            ReadCustomFloat(playerJson, "reloadSpeed", world_.resources.balanceEditor_.playerReloadSpeed);
        world_.resources.balanceEditor_.playerBulletDamage =
            ReadCustomFloat(playerJson, "bulletDamage", world_.resources.balanceEditor_.playerBulletDamage);
        world_.resources.balanceEditor_.playerBulletSpeed =
            ReadCustomFloat(playerJson, "bulletSpeed", world_.resources.balanceEditor_.playerBulletSpeed);
        world_.resources.balanceEditor_.playerMoveSpeed =
            ReadCustomFloat(playerJson, "moveSpeed", world_.resources.balanceEditor_.playerMoveSpeed);
        world_.resources.balanceEditor_.playerStaminaRecovery =
            ReadCustomFloat(playerJson, "staminaRecovery", world_.resources.balanceEditor_.playerStaminaRecovery);
        world_.resources.balanceEditor_.playerMaxStamina =
            ReadCustomFloat(playerJson, "maxStamina", world_.resources.balanceEditor_.playerMaxStamina);
        world_.resources.balanceEditor_.playerMinReloadSpeed =
            ReadCustomFloat(playerJson, "minReloadSpeed", world_.resources.balanceEditor_.playerMinReloadSpeed);
        world_.resources.balanceEditor_.playerBodyDamage =
            ReadCustomInt(playerJson, "bodyDamage", world_.resources.balanceEditor_.playerBodyDamage);
        world_.resources.balanceEditor_.healToFull = ReadCustomBool(playerJson, "healToFull", world_.resources.balanceEditor_.healToFull);
    }
    if (balanceJson.contains("damage") && balanceJson["damage"].is_object()) {
        const nlohmann::json& damageJson = balanceJson["damage"];
        world_.resources.balanceEditor_.damageBlock = ReadCustomInt(damageJson, "damageBlock", world_.resources.balanceEditor_.damageBlock);
        world_.resources.balanceEditor_.bossContact = ReadCustomInt(damageJson, "bossContact", world_.resources.balanceEditor_.bossContact);
        world_.resources.balanceEditor_.expEnemyContact =
            ReadCustomInt(damageJson, "expEnemyContact", world_.resources.balanceEditor_.expEnemyContact);
        world_.resources.balanceEditor_.shooterContact =
            ReadCustomInt(damageJson, "shooterContact", world_.resources.balanceEditor_.shooterContact);
        world_.resources.balanceEditor_.shooterBullet =
            ReadCustomInt(damageJson, "shooterBullet", world_.resources.balanceEditor_.shooterBullet);
        world_.resources.balanceEditor_.shooterDetectionRadius =
            ReadCustomFloat(damageJson, "shooterDetectionRadius", world_.resources.balanceEditor_.shooterDetectionRadius);
        world_.resources.balanceEditor_.shooterTurnSpeed =
            ReadCustomFloat(damageJson, "shooterTurnSpeed", world_.resources.balanceEditor_.shooterTurnSpeed);
        world_.resources.balanceEditor_.shooterFireInterval =
            ReadCustomFloat(damageJson, "shooterFireInterval", world_.resources.balanceEditor_.shooterFireInterval);
        world_.resources.balanceEditor_.shooterBulletSpeed =
            ReadCustomFloat(damageJson, "shooterBulletSpeed", world_.resources.balanceEditor_.shooterBulletSpeed);
    }
    if (balanceJson.contains("bossAttackDefault") && balanceJson["bossAttackDefault"].is_object()) {
        const nlohmann::json& attackJson = balanceJson["bossAttackDefault"];
        world_.resources.balanceEditor_.bossBulletSpeed =
            ReadCustomFloat(attackJson, "bulletSpeed", world_.resources.balanceEditor_.bossBulletSpeed);
        world_.resources.balanceEditor_.bossBulletCount =
            ReadCustomInt(attackJson, "bulletCount", world_.resources.balanceEditor_.bossBulletCount);
        world_.resources.balanceEditor_.bossSpreadAngleDeg =
            ReadCustomFloat(attackJson, "spreadAngleDeg", world_.resources.balanceEditor_.bossSpreadAngleDeg);
        world_.resources.balanceEditor_.bossCooldown =
            ReadCustomFloat(attackJson, "cooldown", world_.resources.balanceEditor_.bossCooldown);
        world_.resources.balanceEditor_.bossBulletDamage =
            ReadCustomInt(attackJson, "damage", world_.resources.balanceEditor_.bossBulletDamage);
        world_.resources.balanceEditor_.bossBulletHp =
            ReadCustomFloat(attackJson, "bulletHp", world_.resources.balanceEditor_.bossBulletHp);
        world_.resources.balanceEditor_.bossBulletPenetration =
            ReadCustomFloat(attackJson, "bulletPenetration", world_.resources.balanceEditor_.bossBulletPenetration);
        world_.resources.balanceEditor_.bossRandomSpread =
            ReadCustomBool(attackJson, "randomSpread", world_.resources.balanceEditor_.bossRandomSpread);
        world_.resources.balanceEditor_.bossAttackPattern =
            (std::clamp)(ReadCustomInt(attackJson, "pattern", world_.resources.balanceEditor_.bossAttackPattern), 0, 3);
    }
    if (balanceJson.contains("enemySystem") && balanceJson["enemySystem"].is_object()) {
        const nlohmann::json& enemySystemJson = balanceJson["enemySystem"];
        world_.resources.balanceEditor_.expEnemyHostileToBoss =
            ReadCustomBool(enemySystemJson, "expEnemyHostileToBoss", world_.resources.balanceEditor_.expEnemyHostileToBoss);
        world_.resources.balanceEditor_.bossExpEnemyDamage =
            ReadCustomInt(enemySystemJson, "bossExpEnemyDamage", world_.resources.balanceEditor_.bossExpEnemyDamage);
        world_.resources.balanceEditor_.bossHealOnExpEnemyKill =
            ReadCustomInt(enemySystemJson, "bossHealOnExpEnemyKill", world_.resources.balanceEditor_.bossHealOnExpEnemyKill);
        world_.resources.balanceEditor_.bossKillsPerLevel =
            ReadCustomInt(enemySystemJson, "bossKillsPerLevel", world_.resources.balanceEditor_.bossKillsPerLevel);
        world_.resources.balanceEditor_.bossMaxHpGainPerLevel =
            ReadCustomInt(enemySystemJson, "bossMaxHpGainPerLevel", world_.resources.balanceEditor_.bossMaxHpGainPerLevel);
        world_.resources.balanceEditor_.bossDamageGainPerLevel =
            ReadCustomInt(enemySystemJson, "bossDamageGainPerLevel", world_.resources.balanceEditor_.bossDamageGainPerLevel);
        world_.resources.balanceEditor_.bossLevelingModeEnabled =
            ReadCustomBool(enemySystemJson, "bossLevelingModeEnabled", world_.resources.balanceEditor_.bossLevelingModeEnabled);
        world_.resources.balanceEditor_.bossLevelingEnterDistance =
            ReadCustomFloat(enemySystemJson, "bossLevelingEnterDistance", world_.resources.balanceEditor_.bossLevelingEnterDistance);
        world_.resources.balanceEditor_.bossLevelingExitDistance =
            ReadCustomFloat(enemySystemJson, "bossLevelingExitDistance", world_.resources.balanceEditor_.bossLevelingExitDistance);
        world_.resources.balanceEditor_.bossLevelingSearchRadius =
            ReadCustomFloat(enemySystemJson, "bossLevelingSearchRadius", world_.resources.balanceEditor_.bossLevelingSearchRadius);
        world_.resources.balanceEditor_.bossAimTurnHalfSeconds =
            ReadCustomFloat(enemySystemJson, "bossAimTurnHalfSeconds", world_.resources.balanceEditor_.bossAimTurnHalfSeconds);
    }
    world_.resources.balanceEditor_.initialized = true;
}

nlohmann::json GameplaySettings::BuildBalanceJsonFromEditor() const
{
    nlohmann::json balance = nlohmann::json::object();
    balance["defaultRandomSpawnEnabled"] = world_.resources.balanceEditor_.defaultRandomSpawnEnabled;
    balance["player"] = {{"maxHp", (std::max)(1, world_.resources.balanceEditor_.playerMaxHp)},
                         {"reloadSpeed", (std::max)(0.05f, world_.resources.balanceEditor_.playerReloadSpeed)},
                         {"minReloadSpeed", (std::max)(0.05f, world_.resources.balanceEditor_.playerMinReloadSpeed)},
                         {"bulletDamage", (std::max)(0.1f, world_.resources.balanceEditor_.playerBulletDamage)},
                         {"bulletSpeed", (std::max)(0.01f, world_.resources.balanceEditor_.playerBulletSpeed)},
                         {"moveSpeed", (std::max)(0.01f, world_.resources.balanceEditor_.playerMoveSpeed)},
                         {"staminaRecovery", (std::max)(0.0f, world_.resources.balanceEditor_.playerStaminaRecovery)},
                         {"maxStamina", (std::max)(0.0f, world_.resources.balanceEditor_.playerMaxStamina)},
                         {"bodyDamage", (std::max)(1, world_.resources.balanceEditor_.playerBodyDamage)},
                         {"healToFull", world_.resources.balanceEditor_.healToFull}};
    balance["damage"] = {{"damageBlock", (std::max)(1, world_.resources.balanceEditor_.damageBlock)},
                         {"bossContact", (std::max)(1, world_.resources.balanceEditor_.bossContact)},
                         {"expEnemyContact", (std::max)(1, world_.resources.balanceEditor_.expEnemyContact)},
                         {"shooterContact", (std::max)(1, world_.resources.balanceEditor_.shooterContact)},
                         {"shooterBullet", (std::max)(1, world_.resources.balanceEditor_.shooterBullet)},
                         {"shooterDetectionRadius", (std::max)(1.0f, world_.resources.balanceEditor_.shooterDetectionRadius)},
                         {"shooterTurnSpeed", (std::max)(0.1f, world_.resources.balanceEditor_.shooterTurnSpeed)},
                         {"shooterFireInterval", (std::max)(0.1f, world_.resources.balanceEditor_.shooterFireInterval)},
                         {"shooterBulletSpeed", (std::max)(0.01f, world_.resources.balanceEditor_.shooterBulletSpeed)}};
    balance["bossAttackDefault"] = {{"bulletSpeed", (std::max)(0.01f, world_.resources.balanceEditor_.bossBulletSpeed)},
                                    {"bulletCount", (std::max)(1, world_.resources.balanceEditor_.bossBulletCount)},
                                    {"spreadAngleDeg", (std::clamp)(world_.resources.balanceEditor_.bossSpreadAngleDeg, 0.0f, 360.0f)},
                                    {"cooldown", (std::max)(0.05f, world_.resources.balanceEditor_.bossCooldown)},
                                    {"damage", (std::max)(1, world_.resources.balanceEditor_.bossBulletDamage)},
                                    {"bulletHp", (std::max)(0.0f, world_.resources.balanceEditor_.bossBulletHp)},
                                    {"bulletPenetration", (std::max)(0.0f, world_.resources.balanceEditor_.bossBulletPenetration)},
                                    {"randomSpread", world_.resources.balanceEditor_.bossRandomSpread},
                                    {"pattern", (std::clamp)(world_.resources.balanceEditor_.bossAttackPattern, 0, 3)}};
    balance["enemySystem"] = {{"expEnemyHostileToBoss", world_.resources.balanceEditor_.expEnemyHostileToBoss},
                              {"bossExpEnemyDamage", (std::max)(1, world_.resources.balanceEditor_.bossExpEnemyDamage)},
                              {"bossHealOnExpEnemyKill", (std::max)(0, world_.resources.balanceEditor_.bossHealOnExpEnemyKill)},
                              {"bossKillsPerLevel", (std::max)(1, world_.resources.balanceEditor_.bossKillsPerLevel)},
                              {"bossMaxHpGainPerLevel", (std::max)(0, world_.resources.balanceEditor_.bossMaxHpGainPerLevel)},
                              {"bossDamageGainPerLevel", (std::max)(0, world_.resources.balanceEditor_.bossDamageGainPerLevel)},
                              {"bossLevelingModeEnabled", world_.resources.balanceEditor_.bossLevelingModeEnabled},
                              {"bossLevelingEnterDistance", (std::max)(1.0f, world_.resources.balanceEditor_.bossLevelingEnterDistance)},
                              {"bossLevelingExitDistance", (std::clamp)(world_.resources.balanceEditor_.bossLevelingExitDistance, 0.5f,
                                                                        world_.resources.balanceEditor_.bossLevelingEnterDistance)},
                              {"bossLevelingSearchRadius", (std::max)(1.0f, world_.resources.balanceEditor_.bossLevelingSearchRadius)},
                              {"bossAimTurnHalfSeconds", (std::max)(0.05f, world_.resources.balanceEditor_.bossAimTurnHalfSeconds)}};
    if (world_.resources.currentLevelData_.balance.is_object() && world_.resources.currentLevelData_.balance.contains("notes") &&
        world_.resources.currentLevelData_.balance["notes"].is_string()) {
        balance["notes"] = world_.resources.currentLevelData_.balance["notes"];
    } else {
        balance["notes"] = "Level Editor の Balance Lab で調整した値。";
    }
    return balance;
}

bool GameplaySettings::SaveBalanceEditorToLevelFile(const std::string& filePath)
{
    nlohmann::json levelJson = nlohmann::json::object();
    {
        std::ifstream in(filePath);
        if (in.is_open()) {
            try {
                in >> levelJson;
            }
            catch (const std::exception& e) {
                world_.resources.balanceEditor_.statusMessage = std::string("Failed to parse level JSON: ") + e.what();
                return false;
            }
        }
    }
    if (!levelJson.is_object()) {
        levelJson = nlohmann::json::object();
    }

    levelJson["balance"] = BuildBalanceJsonFromEditor();
    std::ofstream out(filePath);
    if (!out.is_open()) {
        world_.resources.balanceEditor_.statusMessage = "Failed to open level JSON for writing.";
        return false;
    }
    out << levelJson.dump(2) << std::endl;
    world_.resources.currentLevelData_.balance = levelJson["balance"];
    world_.resources.balanceEditor_.statusMessage = "Saved balance to " + filePath;
    return true;
}

void GameplaySettings::DrawPostEffectParamControls(const char* labelPrefix, myEngine::BloomParam& param)
{
#ifdef USE_IMGUI
    ImGui::PushID(labelPrefix);
    const char* bloomModes[] = {"OFF", "Legacy", "Quality", "Light"};
    int bloomMode = static_cast<int>(param.bloomMode);
    if (ImGui::Combo("カテゴリのBloom方式", &bloomMode, bloomModes, 4)) {
        param.bloomMode = static_cast<uint32_t>(bloomMode);
    }
    ImGui::DragFloat("Legacyブルーム強度", &param.intensity, 0.01f, 0.0f, 8.0f);
    ImGui::DragFloat("QualityブルームGain", &param.bloomGain, 0.01f, 0.0f, 2.0f);
    ImGui::DragFloat("Quality Soft knee", &param.bloomSoftKnee, 0.01f, 0.0f, 1.0f);
    ImGui::DragFloat("Quality Scatter", &param.bloomScatter, 0.01f, 0.0f, 0.8f);
    ImGui::DragFloat("Quality Radius", &param.bloomRadius, 0.01f, 0.25f, 2.0f);
    ImGui::DragFloat("ブルームしきい値", &param.threshold, 0.01f, 0.0f, 2.0f);
    ImGui::DragFloat("歪み量", &param.distortionAmount, 0.001f, 0.0f, 0.2f);
    ImGui::DragFloat("色収差", &param.chromAbAmount, 0.001f, 0.0f, 0.2f);
    ImGui::DragFloat("グリッチ", &param.glitchAmount, 0.001f, 0.0f, 0.2f);
    ImGui::DragFloat("ディゾルブ", &param.dissolveThreshold, 0.01f, 0.0f, 1.0f);
    ImGui::ColorEdit3("ディゾルブ境界色", &param.dissolveEdgeColor.x);
    ImGui::DragFloat("ディゾルブ境界幅", &param.dissolveEdgeWidth, 0.001f, 0.0f, 0.25f);
    ImGui::DragFloat("ディゾルブノイズ密度", &param.dissolveNoiseScale, 1.0f, 1.0f, 400.0f);
    ImGui::DragFloat("ディゾルブノイズ速度", &param.dissolveNoiseSpeed, 0.01f, 0.0f, 10.0f);
    ImGui::DragFloat("アウトライン幅", &param.outlineWidth, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat("アウトラインしきい値", &param.outlineThreshold, 0.01f, 0.0f, 1.0f);
    ImGui::ColorEdit3("アウトライン色", &param.outlineColor.x);
    ImGui::DragFloat("アウトライン発光強度", &param.outlineBloomIntensity, 0.01f, 0.0f, 8.0f);
    ImGui::DragFloat("アウトライン発光幅", &param.outlineBloomWidth, 0.1f, 0.0f, 30.0f);
    ImGui::PopID();
#else
    (void)labelPrefix;
    (void)param;
#endif
}

nlohmann::json GameplaySettings::BuildGamePostEffectConfig() const
{
    auto makeEntry = [](bool enabled, const myEngine::ObjectPostEffect* effect) {
        nlohmann::json entry = nlohmann::json::object();
        entry["enabled"] = enabled;
        if (effect) {
            entry["param"] = WriteBloomParamJson(effect->GetParam());
        }
        return entry;
    };

    nlohmann::json config = nlohmann::json::object();
    config["version"] = 1;
    config["player"] = makeEntry(world_.visuals->enablePlayerPostEffect, world_.resources.playerPostEffect_.get());
    config["bossEnemy"] = makeEntry(world_.visuals->enableEnemyPostEffect, world_.resources.enemyPostEffect_.get());
    config["expEnemy"] = makeEntry(world_.visuals->enableExpEnemyPostEffect, world_.resources.expEnemyPostEffect_.get());
    config["stage"] = makeEntry(world_.visuals->enableStagePostEffect, world_.resources.stagePostEffect_.get());
    config["grid"] = makeEntry(world_.visuals->enableNeonGridPostEffect, world_.resources.neonGridPostEffect_.get());
    config["bulletTrail"] = makeEntry(world_.visuals->enableBulletTrailPostEffect, world_.resources.bulletTrailPostEffect_.get());
    config["particles"] = makeEntry(world_.visuals->enableParticlePostEffect, world_.resources.particlePostEffect_.get());
    config["sharedObjectBloom"] = {{"param", world_.resources.sharedObjectBloomPostEffect_
                                                 ? WriteBloomParamJson(world_.resources.sharedObjectBloomPostEffect_->GetParam())
                                                 : nlohmann::json::object()}};
    config["expEnemyPostCull"] = {{"halfWidth", world_.visuals->expEnemyPostVisibleHalfWidth},
                                  {"halfHeight", world_.visuals->expEnemyPostVisibleHalfHeight}};
    config["slowMotionPlayerPost"] = {{"keepPlayerColor", world_.visuals->keepPlayerColorDuringSlow},
                                      {"chromAbAmount", world_.visuals->slowPlayerChromAbAmount},
                                      {"distortionAmount", world_.visuals->slowPlayerDistortionAmount},
                                      {"glitchAmount", world_.visuals->slowPlayerGlitchAmount}};
    config["deathPulse"] = {{"enabled", world_.visuals->enableDeathPostPulse},
                            {"duration", world_.visuals->deathPostPulseDuration},
                            {"bloomBoost", world_.visuals->deathPostBloomBoost},
                            {"chromAbAmount", world_.visuals->deathPostChromAbAmount},
                            {"shockwaveStrength", world_.visuals->deathPostShockwaveStrength},
                            {"shockwaveWidth", world_.visuals->deathPostShockwaveWidth},
                            {"shockwaveMaxRadius", world_.visuals->deathPostShockwaveMaxRadius}};
    return config;
}

void GameplaySettings::ApplyGamePostEffectConfig(const nlohmann::json& configJson)
{
    auto& visuals = world_.visuals.Edit();
    if (!configJson.is_object()) {
        return;
    }

    auto applyEntry = [&](const char* key, bool* enabled, myEngine::ObjectPostEffect* effect) {
        if (!configJson.contains(key) || !configJson[key].is_object()) {
            return;
        }
        const nlohmann::json& entry = configJson[key];
        if (enabled) {
            *enabled = ReadCustomBool(entry, "enabled", *enabled);
        }
        if (effect && entry.contains("param")) {
            myEngine::BloomParam param = effect->GetParam();
            ReadBloomParamJson(entry["param"], param);
            effect->SetParam(param);
        }
    };

    applyEntry("player", &visuals.enablePlayerPostEffect, world_.resources.playerPostEffect_.get());
    applyEntry("bossEnemy", &visuals.enableEnemyPostEffect, world_.resources.enemyPostEffect_.get());
    applyEntry("expEnemy", &visuals.enableExpEnemyPostEffect, world_.resources.expEnemyPostEffect_.get());
    applyEntry("stage", &visuals.enableStagePostEffect, world_.resources.stagePostEffect_.get());
    applyEntry("grid", &visuals.enableNeonGridPostEffect, world_.resources.neonGridPostEffect_.get());
    applyEntry("bulletTrail", &visuals.enableBulletTrailPostEffect, world_.resources.bulletTrailPostEffect_.get());
    applyEntry("particles", &visuals.enableParticlePostEffect, world_.resources.particlePostEffect_.get());
    applyEntry("sharedObjectBloom", nullptr, world_.resources.sharedObjectBloomPostEffect_.get());

    if (configJson.contains("expEnemyPostCull") && configJson["expEnemyPostCull"].is_object()) {
        const nlohmann::json& cullJson = configJson["expEnemyPostCull"];
        visuals.expEnemyPostVisibleHalfWidth =
            ReadCustomFloat(cullJson, "halfWidth", visuals.expEnemyPostVisibleHalfWidth);
        visuals.expEnemyPostVisibleHalfHeight =
            ReadCustomFloat(cullJson, "halfHeight", visuals.expEnemyPostVisibleHalfHeight);
    }
    if (configJson.contains("slowMotionPlayerPost") && configJson["slowMotionPlayerPost"].is_object()) {
        const nlohmann::json& slowJson = configJson["slowMotionPlayerPost"];
        visuals.keepPlayerColorDuringSlow =
            ReadCustomBool(slowJson, "keepPlayerColor", visuals.keepPlayerColorDuringSlow);
        visuals.slowPlayerChromAbAmount =
            ReadCustomFloat(slowJson, "chromAbAmount", visuals.slowPlayerChromAbAmount);
        visuals.slowPlayerDistortionAmount =
            ReadCustomFloat(slowJson, "distortionAmount", visuals.slowPlayerDistortionAmount);
        visuals.slowPlayerGlitchAmount =
            ReadCustomFloat(slowJson, "glitchAmount", visuals.slowPlayerGlitchAmount);
    }
    if (configJson.contains("deathPulse") && configJson["deathPulse"].is_object()) {
        const nlohmann::json& pulseJson = configJson["deathPulse"];
        visuals.enableDeathPostPulse = ReadCustomBool(pulseJson, "enabled", visuals.enableDeathPostPulse);
        visuals.deathPostPulseDuration = ReadCustomFloat(pulseJson, "duration", visuals.deathPostPulseDuration);
        visuals.deathPostBloomBoost = ReadCustomFloat(pulseJson, "bloomBoost", visuals.deathPostBloomBoost);
        visuals.deathPostChromAbAmount =
            ReadCustomFloat(pulseJson, "chromAbAmount", visuals.deathPostChromAbAmount);
        visuals.deathPostShockwaveStrength =
            ReadCustomFloat(pulseJson, "shockwaveStrength", visuals.deathPostShockwaveStrength);
        visuals.deathPostShockwaveWidth =
            ReadCustomFloat(pulseJson, "shockwaveWidth", visuals.deathPostShockwaveWidth);
        visuals.deathPostShockwaveMaxRadius =
            ReadCustomFloat(pulseJson, "shockwaveMaxRadius", visuals.deathPostShockwaveMaxRadius);
    }

}

bool GameplaySettings::LoadGamePostEffectConfig(const std::string& filePath)
{
    std::ifstream file(filePath);
    if (!file.is_open()) {
        world_.presentation.postEffectConfigStatus_ = "ポスト設定ファイルが見つからないため、初期値を使用します。";
        return false;
    }

    nlohmann::json configJson;
    try {
        file >> configJson;
    }
    catch (...) {
        world_.presentation.postEffectConfigStatus_ = "ポスト設定JSONの読み込みに失敗しました。";
        return false;
    }

    ApplyGamePostEffectConfig(configJson);
    world_.presentation.postEffectConfigStatus_ = "ポスト設定を読み込みました: " + filePath;
    return true;
}

bool GameplaySettings::SaveGamePostEffectConfig(const std::string& filePath) const
{
    std::filesystem::create_directories(std::filesystem::path(filePath).parent_path());
    std::ofstream file(filePath);
    if (!file.is_open()) {
        return false;
    }
    file << BuildGamePostEffectConfig().dump(2);
    return true;
}

nlohmann::json GameplaySettings::BuildGameVisualConfig() const
{
    nlohmann::json config = nlohmann::json::object();
    config["version"] = 3;
    const auto& surface = world_.visuals->stageSurface;
    config["stageSurface"] = {{"enabled", surface.enabled},
                              {"floorEnabled", surface.floorEnabled},
                              {"blocksEnabled", surface.blocksEnabled},
                              {"floorColor", WriteJsonVector4(surface.floorColor)},
                              {"floorMetallic", surface.floorMetallic},
                              {"floorRoughness", surface.floorRoughness},
                              {"floorDepth", surface.floorDepth},
                              {"floorPadding", surface.floorPadding},
                              {"floorLightIntensity", surface.floorLightIntensity},
                              {"blockColor", WriteJsonVector4(surface.blockColor)},
                              {"gridMinPixelWidth", surface.gridMinPixelWidth},
                              {"damageBlockColor", WriteJsonVector4(surface.damageBlockColor)},
                              {"blockMetallic", surface.blockMetallic},
                              {"blockRoughness", surface.blockRoughness},
                              {"blockHeight", surface.blockHeight},
                              {"blockEmission", surface.blockEmission},
                              {"blockLightIntensity", surface.blockLightIntensity},
                              {"sideLineDivisions", surface.sideLineDivisions},
                              {"wallStyle", surface.wallStyle},
                              {"exteriorEnabled", surface.exteriorEnabled},
                              {"exteriorHeight", surface.exteriorHeight},
                              {"exteriorGap", surface.exteriorGap},
                              {"exteriorWidth", surface.exteriorWidth},
                              {"stackLevels", surface.stackLevels},
                              {"wallLineWidth", surface.wallLineWidth},
                              {"floorLocalLight", surface.floorLocalLight},
                              {"floorLightColor", WriteJsonVector4(surface.floorLightColor)},
                              {"floorLocalIntensity", surface.floorLocalIntensity},
                              {"floorLocalRadius", surface.floorLocalRadius},
                              {"floorLocalHeight", surface.floorLocalHeight},
                              {"floorDetail", surface.floorDetail}};
    config["textAppearance"] = {{"fontMode", world_.visuals->gameTextFontMode},
                                {"neonEnabled", world_.visuals->gameTextNeonEnabled},
                                {"outlineEnabled", world_.visuals->gameTextOutlineEnabled},
                                {"outlineColor", WriteJsonVector4(world_.visuals->gameTextOutlineColor)},
                                {"outlineThickness", world_.visuals->gameTextOutlineThickness},
                                {"glowColor", WriteJsonVector4(world_.visuals->gameTextNeonStyle.glowColor)},
                                {"sourceBrightness", world_.visuals->gameTextNeonStyle.sourceBrightness},
                                {"threshold", world_.visuals->gameTextNeonStyle.threshold},
                                {"innerIntensity", world_.visuals->gameTextNeonStyle.innerIntensity},
                                {"outerIntensity", world_.visuals->gameTextNeonStyle.outerIntensity}};
    config["neonGrid"] = {{"showWorldGrid", world_.visuals->showNeonGrid},
                          {"showActorLocalGrid", world_.visuals->showActorLocalGrid},
                          {"worldSpacing", world_.visuals->worldGridSpacing},
                          {"worldLineWidth", world_.visuals->worldGridLineWidth},
                          {"worldColor", WriteJsonVector4(world_.visuals->worldGridColor)},
                          {"actorRadius", world_.visuals->actorGridRadius},
                          {"actorSpacing", world_.visuals->actorGridSpacing},
                          {"actorLineWidth", world_.visuals->actorGridLineWidth},
                          {"lineSoftEdgeRatio", world_.visuals->neonLineSoftEdgeRatio},
                          {"lineCoreIntensity", world_.visuals->neonLineCoreIntensity},
                          {"particleTriangleGlowWidthScale", world_.visuals->neonParticleTriangleGlowWidthScale},
                          {"particleTriangleCoreWidthScale", world_.visuals->neonParticleTriangleCoreWidthScale},
                          {"particleTriangleBrightness", world_.visuals->neonParticleTriangleBrightness},
                          {"particleTriangleTrailSpacing", world_.visuals->neonParticleTriangleTrailSpacing},
                          {"particleTriangleBirthScale", world_.visuals->neonParticleTriangleBirthScale},
                          {"particleTriangleTrailCopies", world_.visuals->neonParticleTriangleTrailCopies},
                          {"triangleEffectMode", world_.visuals->neonTriangleEffectMode},
                          {"playerColor", WriteJsonVector4(world_.visuals->playerGridColor)},
                          {"bossEnemyColor", WriteJsonVector4(world_.visuals->enemyGridColor)},
                          {"expEnemyColor", WriteJsonVector4(world_.visuals->expEnemyGridColor)},
                          {"showStageBlockNeonOutlines", world_.visuals->showStageBlockNeonOutlines},
                          {"showStageNormalBlockBodies", world_.visuals->showStageNormalBlockBodies},
                          {"stageBlockNeonLineWidth", world_.visuals->stageBlockNeonLineWidth},
                          {"stageBlockNeonDepthBias", world_.visuals->stageBlockNeonDepthBias},
                          {"stageBlockNeonColor", WriteJsonVector4(world_.visuals->stageBlockNeonColor)},
                          {"showStageDamageBlockNeonOutlines", world_.visuals->showStageDamageBlockNeonOutlines},
                          {"stageDamageBlockNeonColor", WriteJsonVector4(world_.visuals->stageDamageBlockNeonColor)},
                          {"stageDamageBlockPulseSpeed", world_.visuals->stageDamageBlockPulseSpeed},
                          {"stageDamageBlockPulseMin", world_.visuals->stageDamageBlockPulseMin},
                          {"stageDamageBlockPulseMax", world_.visuals->stageDamageBlockPulseMax},
                          {"cullActorLocalGrid", world_.visuals->cullActorLocalGrid},
                          {"maxExpEnemyLocalGrids", world_.visuals->maxExpEnemyLocalGrids},
                          {"expEnemyNeonRenderMode", world_.visuals->expEnemyNeonRenderMode},
                          {"expEnemyNeonSquareSize", world_.visuals->expEnemyNeonSquareSize},
                          {"expEnemyNeonTriangleRadius", world_.visuals->expEnemyNeonTriangleRadius},
                          {"expEnemyNeonPentagonRadius", world_.visuals->expEnemyNeonPentagonRadius},
                          {"expEnemyNeonShooterRadius", world_.visuals->expEnemyNeonShooterRadius},
                          {"expEnemyNeonLineWidth", world_.visuals->expEnemyNeonLineWidth},
                          {"playerNeonRenderMode", world_.visuals->playerNeonRenderMode},
                          {"bossNeonRenderMode", world_.visuals->bossNeonRenderMode},
                          {"playerNeonBillboardRadius", world_.visuals->playerNeonBillboardRadius},
                          {"bossNeonBillboardRadius", world_.visuals->bossNeonBillboardRadius},
                          {"actorNeonBillboardLineWidth", world_.visuals->actorNeonBillboardLineWidth},
                          {"playerNeonEmission", world_.visuals->playerNeonEmission},
                          {"bossNeonEmission", world_.visuals->bossNeonEmission},
                          {"bossNeonBarrelForwardOffset", world_.visuals->bossNeonBarrelForwardOffset},
                          {"bossNeonBarrelSideOffset", world_.visuals->bossNeonBarrelSideOffset},
                          {"bossNeonBarrelLengthScale", world_.visuals->bossNeonBarrelLengthScale},
                          {"bossNeonBarrelWidthScale", world_.visuals->bossNeonBarrelWidthScale},
                          {"bossNeonBarrelAngleDeg", world_.visuals->bossNeonBarrelAngleDeg},
                          {"fillActorNeonBodies", world_.visuals->fillActorNeonBodies},
                          {"actorNeonBodyFillColor", WriteJsonVector4(world_.visuals->actorNeonBodyFillColor)},
                          {"playerDashCurrentAlpha", world_.visuals->playerDashCurrentAlpha},
                          {"playerAfterimageAlpha", world_.visuals->playerAfterimageAlpha},
                          {"playerAfterimageInterval", world_.visuals->playerAfterimageInterval},
                          {"playerAfterimageLifetime", world_.visuals->playerAfterimageLifetime},
                          {"showTriangleDemo", world_.visuals->showNeonTriangleDemo},
                          {"triangleCenter", WriteJsonVector3(world_.visuals->neonTriangleDemoCenter)},
                          {"triangleRadius", world_.visuals->neonTriangleDemoRadius},
                          {"triangleLineWidth", world_.visuals->neonTriangleDemoLineWidth},
                          {"triangleRotateSpeed", world_.visuals->neonTriangleDemoRotateSpeed},
                          {"triangleColor", WriteJsonVector4(world_.visuals->neonTriangleDemoColor)}};
    if (world_.resources.bulletManager_) {
        config["bulletTrail"] = WriteBulletTrailSettingsJson(world_.resources.bulletManager_->GetTrailSettings());
    }
    return config;
}

void GameplaySettings::ApplyGameVisualConfig(const nlohmann::json& configJson)
{
    auto& visuals = world_.visuals.Edit();
    if (!configJson.is_object()) {
        return;
    }
    if (configJson.contains("stageSurface") && configJson["stageSurface"].is_object()) {
        const auto& data = configJson["stageSurface"];
        auto& surface = visuals.stageSurface;
        // バージョン2の設定は、新しい壁スタイルを明示しない限りPhase 1のままにする。
        surface.wallStyle = ReadCustomInt(data, "wallStyle", 0);
        surface.exteriorEnabled = ReadCustomBool(data, "exteriorEnabled", false);
        surface.exteriorHeight = ReadCustomFloat(data, "exteriorHeight", surface.exteriorHeight);
        surface.exteriorGap = ReadCustomFloat(data, "exteriorGap", surface.exteriorGap);
        surface.exteriorWidth = ReadCustomFloat(data, "exteriorWidth", surface.exteriorWidth);
        surface.stackLevels = ReadCustomInt(data, "stackLevels", surface.stackLevels);
        surface.wallLineWidth = ReadCustomFloat(data, "wallLineWidth", surface.wallLineWidth);
        surface.floorLocalLight = ReadCustomBool(data, "floorLocalLight", false);
        if (data.contains("floorLightColor")) {
            surface.floorLightColor = ReadJsonVector4(data["floorLightColor"], surface.floorLightColor);
        }
        surface.floorLocalIntensity = ReadCustomFloat(data, "floorLocalIntensity", surface.floorLocalIntensity);
        surface.floorLocalRadius = ReadCustomFloat(data, "floorLocalRadius", surface.floorLocalRadius);
        surface.floorLocalHeight = ReadCustomFloat(data, "floorLocalHeight", surface.floorLocalHeight);
        surface.floorDetail = ReadCustomFloat(data, "floorDetail", 0.0f);
        surface.enabled = ReadCustomBool(data, "enabled", surface.enabled);
        surface.floorEnabled = ReadCustomBool(data, "floorEnabled", surface.floorEnabled);
        surface.blocksEnabled = ReadCustomBool(data, "blocksEnabled", surface.blocksEnabled);
        if (data.contains("floorColor")) {
            surface.floorColor = ReadJsonVector4(data["floorColor"], surface.floorColor);
        }
        if (data.contains("blockColor")) {
            surface.blockColor = ReadJsonVector4(data["blockColor"], surface.blockColor);
        }
        if (data.contains("damageBlockColor")) {
            surface.damageBlockColor = ReadJsonVector4(data["damageBlockColor"], surface.damageBlockColor);
        }
        surface.floorMetallic = ReadCustomFloat(data, "floorMetallic", surface.floorMetallic);
        surface.floorRoughness = ReadCustomFloat(data, "floorRoughness", surface.floorRoughness);
        surface.floorDepth = ReadCustomFloat(data, "floorDepth", surface.floorDepth);
        surface.floorPadding = ReadCustomFloat(data, "floorPadding", surface.floorPadding);
        surface.floorLightIntensity = ReadCustomFloat(data, "floorLightIntensity", surface.floorLightIntensity);
        surface.gridMinPixelWidth = ReadCustomFloat(data, "gridMinPixelWidth", surface.gridMinPixelWidth);
        surface.blockMetallic = ReadCustomFloat(data, "blockMetallic", surface.blockMetallic);
        surface.blockRoughness = ReadCustomFloat(data, "blockRoughness", surface.blockRoughness);
        surface.blockHeight = ReadCustomFloat(data, "blockHeight", surface.blockHeight);
        surface.blockEmission = ReadCustomFloat(data, "blockEmission", surface.blockEmission);
        surface.blockLightIntensity = ReadCustomFloat(data, "blockLightIntensity", surface.blockLightIntensity);
        surface.sideLineDivisions = ReadCustomInt(data, "sideLineDivisions", surface.sideLineDivisions);
        stagesurface::Sanitize(surface);
    }
    if (configJson.contains("textAppearance") && configJson["textAppearance"].is_object()) {
        const nlohmann::json& textJson = configJson["textAppearance"];
        visuals.gameTextFontMode = (std::clamp)(ReadCustomInt(textJson, "fontMode", visuals.gameTextFontMode), 0, 1);
        visuals.gameTextNeonEnabled = ReadCustomBool(textJson, "neonEnabled", visuals.gameTextNeonEnabled);
        visuals.gameTextOutlineEnabled = ReadCustomBool(textJson, "outlineEnabled", visuals.gameTextOutlineEnabled);
        if (textJson.contains("outlineColor")) {
            visuals.gameTextOutlineColor = ReadJsonVector4(textJson["outlineColor"], visuals.gameTextOutlineColor);
        }
        visuals.gameTextOutlineThickness =
            (std::max)(0.0f, ReadCustomFloat(textJson, "outlineThickness", visuals.gameTextOutlineThickness));
        if (textJson.contains("glowColor")) {
            visuals.gameTextNeonStyle.glowColor = ReadJsonVector4(textJson["glowColor"], visuals.gameTextNeonStyle.glowColor);
        }
        visuals.gameTextNeonStyle.sourceBrightness =
            ReadCustomFloat(textJson, "sourceBrightness", visuals.gameTextNeonStyle.sourceBrightness);
        visuals.gameTextNeonStyle.threshold = ReadCustomFloat(textJson, "threshold", visuals.gameTextNeonStyle.threshold);
        visuals.gameTextNeonStyle.innerIntensity =
            ReadCustomFloat(textJson, "innerIntensity", visuals.gameTextNeonStyle.innerIntensity);
        visuals.gameTextNeonStyle.outerIntensity =
            ReadCustomFloat(textJson, "outerIntensity", visuals.gameTextNeonStyle.outerIntensity);
    }
    world_.gameplayHud->ApplyGameTextAppearance();
    if (configJson.contains("neonGrid") && configJson["neonGrid"].is_object()) {
        const nlohmann::json& gridJson = configJson["neonGrid"];
        visuals.showNeonGrid = ReadCustomBool(gridJson, "showWorldGrid", visuals.showNeonGrid);
        visuals.showActorLocalGrid = ReadCustomBool(gridJson, "showActorLocalGrid", visuals.showActorLocalGrid);
        visuals.worldGridSpacing = ReadCustomFloat(gridJson, "worldSpacing", visuals.worldGridSpacing);
        visuals.worldGridLineWidth = ReadCustomFloat(gridJson, "worldLineWidth", visuals.worldGridLineWidth);
        if (gridJson.contains("worldColor")) {
            visuals.worldGridColor = ReadJsonVector4(gridJson["worldColor"], visuals.worldGridColor);
        }
        visuals.actorGridRadius = ReadCustomFloat(gridJson, "actorRadius", visuals.actorGridRadius);
        visuals.actorGridSpacing = ReadCustomFloat(gridJson, "actorSpacing", visuals.actorGridSpacing);
        visuals.actorGridLineWidth = ReadCustomFloat(gridJson, "actorLineWidth", visuals.actorGridLineWidth);
        visuals.neonLineSoftEdgeRatio =
            ReadCustomFloat(gridJson, "lineSoftEdgeRatio", visuals.neonLineSoftEdgeRatio);
        visuals.neonLineCoreIntensity =
            ReadCustomFloat(gridJson, "lineCoreIntensity", visuals.neonLineCoreIntensity);
        visuals.neonParticleTriangleGlowWidthScale =
            (std::max)(1.0f, ReadCustomFloat(gridJson, "particleTriangleGlowWidthScale",
                                             visuals.neonParticleTriangleGlowWidthScale));
        visuals.neonParticleTriangleCoreWidthScale =
            (std::max)(0.01f, ReadCustomFloat(gridJson, "particleTriangleCoreWidthScale",
                                              visuals.neonParticleTriangleCoreWidthScale));
        visuals.neonParticleTriangleBrightness =
            (std::max)(0.0f, ReadCustomFloat(gridJson, "particleTriangleBrightness", visuals.neonParticleTriangleBrightness));
        visuals.neonParticleTriangleTrailSpacing =
            (std::max)(0.0f,
                       ReadCustomFloat(gridJson, "particleTriangleTrailSpacing", visuals.neonParticleTriangleTrailSpacing));
        visuals.neonParticleTriangleBirthScale =
            (std::clamp)(ReadCustomFloat(gridJson, "particleTriangleBirthScale", visuals.neonParticleTriangleBirthScale),
                         0.05f, 1.0f);
        visuals.neonParticleTriangleTrailCopies =
            (std::clamp)(ReadCustomInt(gridJson, "particleTriangleTrailCopies", visuals.neonParticleTriangleTrailCopies), 0,
                         8);
        visuals.neonTriangleEffectMode =
            (std::clamp)(ReadCustomInt(gridJson, "triangleEffectMode", visuals.neonTriangleEffectMode), 0, 2);
        myEngine::ParticleManager::GetInstance()->SetNeonTriangleEffectMode(
            static_cast<myEngine::ParticleManager::NeonTriangleEffectMode>(visuals.neonTriangleEffectMode));
        if (gridJson.contains("playerColor")) {
            visuals.playerGridColor = ReadJsonVector4(gridJson["playerColor"], visuals.playerGridColor);
        }
        if (gridJson.contains("bossEnemyColor")) {
            visuals.enemyGridColor = ReadJsonVector4(gridJson["bossEnemyColor"], visuals.enemyGridColor);
        }
        if (gridJson.contains("expEnemyColor")) {
            visuals.expEnemyGridColor = ReadJsonVector4(gridJson["expEnemyColor"], visuals.expEnemyGridColor);
        }
        visuals.showStageBlockNeonOutlines =
            ReadCustomBool(gridJson, "showStageBlockNeonOutlines", visuals.showStageBlockNeonOutlines);
        visuals.showStageNormalBlockBodies =
            ReadCustomBool(gridJson, "showStageNormalBlockBodies", visuals.showStageNormalBlockBodies);
        visuals.stageBlockNeonLineWidth =
            ReadCustomFloat(gridJson, "stageBlockNeonLineWidth", visuals.stageBlockNeonLineWidth);
        visuals.stageBlockNeonDepthBias =
            ReadCustomFloat(gridJson, "stageBlockNeonDepthBias", visuals.stageBlockNeonDepthBias);
        if (gridJson.contains("stageBlockNeonColor")) {
            visuals.stageBlockNeonColor =
                ReadJsonVector4(gridJson["stageBlockNeonColor"], visuals.stageBlockNeonColor);
        }
        visuals.showStageDamageBlockNeonOutlines =
            ReadCustomBool(gridJson, "showStageDamageBlockNeonOutlines", visuals.showStageDamageBlockNeonOutlines);
        if (gridJson.contains("stageDamageBlockNeonColor")) {
            visuals.stageDamageBlockNeonColor =
                ReadJsonVector4(gridJson["stageDamageBlockNeonColor"], visuals.stageDamageBlockNeonColor);
        }
        visuals.stageDamageBlockPulseSpeed =
            ReadCustomFloat(gridJson, "stageDamageBlockPulseSpeed", visuals.stageDamageBlockPulseSpeed);
        visuals.stageDamageBlockPulseMin =
            ReadCustomFloat(gridJson, "stageDamageBlockPulseMin", visuals.stageDamageBlockPulseMin);
        visuals.stageDamageBlockPulseMax =
            ReadCustomFloat(gridJson, "stageDamageBlockPulseMax", visuals.stageDamageBlockPulseMax);
        if (visuals.stageDamageBlockPulseMin > visuals.stageDamageBlockPulseMax) {
            std::swap(visuals.stageDamageBlockPulseMin, visuals.stageDamageBlockPulseMax);
        }
        visuals.cullActorLocalGrid = ReadCustomBool(gridJson, "cullActorLocalGrid", visuals.cullActorLocalGrid);
        visuals.maxExpEnemyLocalGrids =
            ReadCustomInt(gridJson, "maxExpEnemyLocalGrids", visuals.maxExpEnemyLocalGrids);
        visuals.expEnemyNeonRenderMode =
            ReadCustomInt(gridJson, "expEnemyNeonRenderMode", visuals.expEnemyNeonRenderMode);
        if (gridJson.contains("useExpEnemyNeonBillboards") && !gridJson.contains("expEnemyNeonRenderMode")) {
            visuals.expEnemyNeonRenderMode = ReadCustomBool(gridJson, "useExpEnemyNeonBillboards", false) ? 1 : 0;
        }
        visuals.expEnemyNeonRenderMode = (std::clamp)(visuals.expEnemyNeonRenderMode, 0, 3);
        visuals.expEnemyNeonSquareSize =
            ReadCustomFloat(gridJson, "expEnemyNeonSquareSize", visuals.expEnemyNeonSquareSize);
        visuals.expEnemyNeonTriangleRadius =
            ReadCustomFloat(gridJson, "expEnemyNeonTriangleRadius", visuals.expEnemyNeonTriangleRadius);
        visuals.expEnemyNeonPentagonRadius =
            ReadCustomFloat(gridJson, "expEnemyNeonPentagonRadius", visuals.expEnemyNeonPentagonRadius);
        visuals.expEnemyNeonShooterRadius =
            ReadCustomFloat(gridJson, "expEnemyNeonShooterRadius", visuals.expEnemyNeonShooterRadius);
        visuals.expEnemyNeonLineWidth =
            ReadCustomFloat(gridJson, "expEnemyNeonLineWidth", visuals.expEnemyNeonLineWidth);
        visuals.playerNeonRenderMode =
            (std::clamp)(ReadCustomInt(gridJson, "playerNeonRenderMode", visuals.playerNeonRenderMode), 0, 1);
        visuals.bossNeonRenderMode =
            (std::clamp)(ReadCustomInt(gridJson, "bossNeonRenderMode", visuals.bossNeonRenderMode), 0, 1);
        visuals.playerNeonBillboardRadius =
            ReadCustomFloat(gridJson, "playerNeonBillboardRadius", visuals.playerNeonBillboardRadius);
        visuals.bossNeonBillboardRadius =
            ReadCustomFloat(gridJson, "bossNeonBillboardRadius", visuals.bossNeonBillboardRadius);
        visuals.actorNeonBillboardLineWidth =
            ReadCustomFloat(gridJson, "actorNeonBillboardLineWidth", visuals.actorNeonBillboardLineWidth);
        visuals.playerNeonEmission =
            (std::clamp)(ReadCustomFloat(gridJson, "playerNeonEmission", visuals.playerNeonEmission), 0.0f, 4.0f);
        visuals.bossNeonEmission =
            (std::clamp)(ReadCustomFloat(gridJson, "bossNeonEmission", visuals.bossNeonEmission), 0.0f, 4.0f);
        visuals.bossNeonBarrelForwardOffset =
            ReadCustomFloat(gridJson, "bossNeonBarrelForwardOffset", visuals.bossNeonBarrelForwardOffset);
        visuals.bossNeonBarrelSideOffset =
            ReadCustomFloat(gridJson, "bossNeonBarrelSideOffset", visuals.bossNeonBarrelSideOffset);
        visuals.bossNeonBarrelLengthScale =
            ReadCustomFloat(gridJson, "bossNeonBarrelLengthScale", visuals.bossNeonBarrelLengthScale);
        visuals.bossNeonBarrelWidthScale =
            ReadCustomFloat(gridJson, "bossNeonBarrelWidthScale", visuals.bossNeonBarrelWidthScale);
        visuals.bossNeonBarrelAngleDeg =
            ReadCustomFloat(gridJson, "bossNeonBarrelAngleDeg", visuals.bossNeonBarrelAngleDeg);
        visuals.fillActorNeonBodies =
            ReadCustomBool(gridJson, "fillActorNeonBodies", visuals.fillActorNeonBodies);
        if (gridJson.contains("actorNeonBodyFillColor")) {
            visuals.actorNeonBodyFillColor =
                ReadJsonVector4(gridJson["actorNeonBodyFillColor"], visuals.actorNeonBodyFillColor);
        }
        visuals.playerDashCurrentAlpha =
            ReadCustomFloat(gridJson, "playerDashCurrentAlpha", visuals.playerDashCurrentAlpha);
        visuals.playerAfterimageAlpha =
            ReadCustomFloat(gridJson, "playerAfterimageAlpha", visuals.playerAfterimageAlpha);
        visuals.playerAfterimageInterval =
            (std::max)(0.01f, ReadCustomFloat(gridJson, "playerAfterimageInterval", visuals.playerAfterimageInterval));
        visuals.playerAfterimageLifetime =
            (std::max)(0.05f, ReadCustomFloat(gridJson, "playerAfterimageLifetime", visuals.playerAfterimageLifetime));
        visuals.showNeonTriangleDemo = ReadCustomBool(gridJson, "showTriangleDemo", visuals.showNeonTriangleDemo);
        if (gridJson.contains("triangleCenter")) {
            visuals.neonTriangleDemoCenter =
                ReadJsonVector3(gridJson["triangleCenter"], visuals.neonTriangleDemoCenter);
        }
        visuals.neonTriangleDemoRadius =
            ReadCustomFloat(gridJson, "triangleRadius", visuals.neonTriangleDemoRadius);
        visuals.neonTriangleDemoLineWidth =
            ReadCustomFloat(gridJson, "triangleLineWidth", visuals.neonTriangleDemoLineWidth);
        visuals.neonTriangleDemoRotateSpeed =
            ReadCustomFloat(gridJson, "triangleRotateSpeed", visuals.neonTriangleDemoRotateSpeed);
        if (gridJson.contains("triangleColor")) {
            visuals.neonTriangleDemoColor = ReadJsonVector4(gridJson["triangleColor"], visuals.neonTriangleDemoColor);
        }
    }
    if (world_.resources.bulletManager_ && configJson.contains("bulletTrail")) {
        auto trail = world_.resources.bulletManager_->GetTrailSettings();
        ReadBulletTrailSettingsJson(configJson["bulletTrail"], trail);
        world_.resources.bulletManager_->SetTrailSettings(trail);
    }
}

bool GameplaySettings::LoadGameVisualConfig(const std::string& filePath)
{
    std::ifstream file(filePath);
    if (!file.is_open()) {
        world_.presentation.visualConfigStatus_ = "見た目設定ファイルが見つからないため、初期値を使用します。";
        return false;
    }

    nlohmann::json configJson;
    try {
        file >> configJson;
    }
    catch (...) {
        world_.presentation.visualConfigStatus_ = "見た目設定JSONの読み込みに失敗しました。";
        return false;
    }

    ApplyGameVisualConfig(configJson);
    world_.presentation.visualConfigStatus_ = "見た目設定を読み込みました: " + filePath;
    return true;
}

bool GameplaySettings::SaveGameVisualConfig(const std::string& filePath) const
{
    std::filesystem::create_directories(std::filesystem::path(filePath).parent_path());
    std::ofstream file(filePath);
    if (!file.is_open()) {
        return false;
    }
    file << BuildGameVisualConfig().dump(2);
    return true;
}
} // namespace gameplay
