#include "game/editor/session/GameplayEditor.h"
#include "game/session/GameplaySystems.h"
#include "game/weapon/CombatTypes.h"
#include "RuntimeProfiler.h"
#include "StartupTrace.h"
#include "GameStartMode.h"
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

void GameplayEditor::DrawBulletStatusDebugTable()
{
#ifdef USE_IMGUI
    if (!world_.presentation.showBulletStatusDebugTable_ || !world_.resources.bulletManager_) {
        return;
    }

    const std::vector<Bullet*> bullets = world_.resources.bulletManager_->GetBulletPtrs();
    ImGui::Text("現在の弾数: %zu", bullets.size());
    if (!ImGui::BeginTable("BulletStatusDebugTable", 7, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
                           ImVec2(0.0f, 180.0f))) {
        return;
    }

    ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 36.0f);
    ImGui::TableSetupColumn("所属", ImGuiTableColumnFlags_WidthFixed, 74.0f);
    ImGui::TableSetupColumn("ダメージ", ImGuiTableColumnFlags_WidthFixed, 78.0f);
    ImGui::TableSetupColumn("弾HP", ImGuiTableColumnFlags_WidthFixed, 82.0f);
    ImGui::TableSetupColumn("貫通力", ImGuiTableColumnFlags_WidthFixed, 74.0f);
    ImGui::TableSetupColumn("位置", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("速度", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableHeadersRow();

    for (size_t i = 0; i < bullets.size(); ++i) {
        Bullet* bullet = bullets[i];
        if (!bullet) {
            continue;
        }
        const myEngine::Vector3 pos = bullet->GetWorldPosition();
        const myEngine::Vector3 vel = bullet->GetMove();

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("%zu", i);
        ImGui::TableSetColumnIndex(1);
        ImGui::TextColored(bullet->GetOwner() == kPlayer ? ImVec4(1.0f, 0.92f, 0.28f, 1.0f) : ImVec4(1.0f, 0.36f, 0.48f, 1.0f), "%s",
                           BulletOwnerName(bullet->GetOwner()));
        ImGui::TableSetColumnIndex(2);
        ImGui::Text("%u", bullet->GetDamage());
        ImGui::TableSetColumnIndex(3);
        ImGui::Text("%.1f", bullet->GetBulletHp());
        ImGui::TableSetColumnIndex(4);
        ImGui::Text("%.1f", bullet->GetBulletPenetration());
        ImGui::TableSetColumnIndex(5);
        ImGui::Text("%.1f, %.1f", pos.x, pos.y);
        ImGui::TableSetColumnIndex(6);
        ImGui::Text("%.2f, %.2f", vel.x, vel.y);
    }

    ImGui::EndTable();
#endif
}

void GameplayEditor::DrawBulletStatusDebugOverlay()
{
#ifdef USE_IMGUI
    if (!world_.presentation.showBulletStatusDebugOverlay_ || !world_.resources.bulletManager_) {
        return;
    }

    const std::vector<Bullet*> bullets = world_.resources.bulletManager_->GetBulletPtrs();
    ImDrawList* drawList = ImGui::GetForegroundDrawList(ImGui::GetMainViewport());
    const int maxLabels = (std::max)(1, world_.presentation.bulletStatusDebugMaxLabels_);
    int drawn = 0;
    for (Bullet* bullet : bullets) {
        if (!bullet || bullet->IsDead()) {
            continue;
        }
        if (drawn >= maxLabels) {
            break;
        }

        const myEngine::Vector3 worldPos = bullet->GetWorldPosition();
        const myEngine::Vector2 screen = world_.gameplayHud->WorldToScreen(worldPos + myEngine::Vector3{0.0f, 0.85f, 0.0f});
        if (screen.x < -80.0f || screen.x > myEngine::WinApp::kClientWidth + 80.0f || screen.y < -40.0f ||
            screen.y > myEngine::WinApp::kClientHeight + 40.0f) {
            continue;
        }

        char text[64]{};
        std::snprintf(text, sizeof(text), "%c HP %.1f  PEN %.1f",
                      bullet->GetOwner() == kPlayer ? 'P' : (bullet->GetOwner() == kExpEnemyHostile ? 'X' : 'E'), bullet->GetBulletHp(),
                      bullet->GetBulletPenetration());

        const ImVec2 textPos(screen.x + 8.0f, screen.y - 10.0f);
        drawList->AddText(ImVec2(textPos.x + 1.0f, textPos.y + 1.0f), IM_COL32(0, 0, 0, 220), text);
        drawList->AddText(textPos, BulletOwnerDebugColor(bullet->GetOwner()), text);
        ++drawn;
    }
#else
    (void)this;
#endif
}

void GameplayEditor::DrawLevelEditorBalanceLab(bool embedded)
{
#ifdef USE_IMGUI
    if (!world_.resources.balanceEditor_.initialized && world_.resources.currentLevelData_.balance.is_object()) {
        world_.gameplaySettings->LoadBalanceEditorFromJson(world_.resources.currentLevelData_.balance);
    }

    if (!embedded) {
        ImGui::Begin("レベルバランス調整ラボ");
    }
    ImGui::Text("実行中のバランスを調整し、必要なら level_test.json に保存します。");
    ImGui::Checkbox("通常ランダムスポーン有効", &world_.resources.balanceEditor_.defaultRandomSpawnEnabled);
    ImGui::Separator();

    if (ImGui::CollapsingHeader("プレイヤー", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragInt("最大HP", &world_.resources.balanceEditor_.playerMaxHp, 10.0f, 1, 9999);
        ImGui::DragFloat("リロード速度 基礎値", &world_.resources.balanceEditor_.playerReloadSpeed, 0.05f, 0.05f, 60.0f);
        ImGui::DragFloat("リロード最小値", &world_.resources.balanceEditor_.playerMinReloadSpeed, 0.05f, 0.05f, 60.0f);
        ImGui::DragFloat("弾ダメージ 基礎値", &world_.resources.balanceEditor_.playerBulletDamage, 0.1f, 0.1f, 999.0f);
        ImGui::DragFloat("弾速 基礎値", &world_.resources.balanceEditor_.playerBulletSpeed, 0.01f, 0.01f, 5.0f);
        ImGui::DragFloat("移動速度 基礎値", &world_.resources.balanceEditor_.playerMoveSpeed, 0.005f, 0.01f, 5.0f);
        ImGui::DragFloat("自然回復 基礎値", &world_.resources.balanceEditor_.playerStaminaRecovery, 0.01f, 0.0f, 20.0f);
        ImGui::DragFloat("最大スタミナ 基礎値", &world_.resources.balanceEditor_.playerMaxStamina, 0.1f, 0.0f, 20.0f);
        ImGui::DragInt("体当たりダメージ", &world_.resources.balanceEditor_.playerBodyDamage, 1.0f, 1, 999);
        ImGui::Checkbox("適用時に全回復", &world_.resources.balanceEditor_.healToFull);
        if (world_.resources.player_) {
            ImGui::Text("現在HP: %d / %d", world_.resources.player_->GetHp(), world_.resources.player_->GetMaxHp());
            const Player::PlayerStats& stats = world_.resources.player_->GetStats();
            ImGui::Text("現在値: リロード %.2f / 弾ダメ %.2f / 弾速 %.3f / 移動 %.3f / 回復 %.2f", stats.reloadSpeed, stats.bulletDamage,
                        stats.bulletSpeed, stats.moveSpeed, stats.staminaRecovery);
        }
    }

    if (ImGui::CollapsingHeader("接触/被弾ダメージ", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragInt("ダメージブロック", &world_.resources.balanceEditor_.damageBlock, 1.0f, 1, 999);
        ImGui::DragInt("ボス接触", &world_.resources.balanceEditor_.bossContact, 1.0f, 1, 999);
        ImGui::DragInt("経験値敵接触", &world_.resources.balanceEditor_.expEnemyContact, 1.0f, 1, 999);
        ImGui::DragInt("射撃敵接触", &world_.resources.balanceEditor_.shooterContact, 1.0f, 1, 999);
        ImGui::DragInt("射撃敵の弾", &world_.resources.balanceEditor_.shooterBullet, 1.0f, 1, 999);
        ImGui::DragFloat("射撃敵の探知半径", &world_.resources.balanceEditor_.shooterDetectionRadius, 0.25f, 1.0f, 100.0f);
        ImGui::DragFloat("射撃敵の砲塔旋回速度", &world_.resources.balanceEditor_.shooterTurnSpeed, 0.1f, 0.1f, 30.0f);
        ImGui::DragFloat("射撃敵の発射間隔", &world_.resources.balanceEditor_.shooterFireInterval, 0.05f, 0.1f, 10.0f);
        ImGui::DragFloat("射撃敵の弾速", &world_.resources.balanceEditor_.shooterBulletSpeed, 0.01f, 0.01f, 2.0f);
    }

    if (ImGui::CollapsingHeader("ボス通常攻撃", ImGuiTreeNodeFlags_DefaultOpen)) {
        const char* patternNames[] = {"拡散", "リング", "狙撃", "交互射撃"};
        ImGui::Combo("攻撃パターン", &world_.resources.balanceEditor_.bossAttackPattern, patternNames, IM_ARRAYSIZE(patternNames));
        ImGui::DragFloat("弾速", &world_.resources.balanceEditor_.bossBulletSpeed, 0.01f, 0.01f, 2.0f);
        ImGui::DragInt("弾数", &world_.resources.balanceEditor_.bossBulletCount, 1.0f, 1, 64);
        ImGui::DragFloat("拡散角度", &world_.resources.balanceEditor_.bossSpreadAngleDeg, 1.0f, 0.0f, 360.0f);
        ImGui::DragFloat("クールタイム", &world_.resources.balanceEditor_.bossCooldown, 0.01f, 0.05f, 5.0f);
        ImGui::DragInt("弾ダメージ", &world_.resources.balanceEditor_.bossBulletDamage, 1.0f, 1, 999);
        ImGui::DragFloat("弾HP (0=ダメージ値)", &world_.resources.balanceEditor_.bossBulletHp, 0.1f, 0.0f, 999.0f);
        ImGui::DragFloat("弾貫通力 (0=ダメージ値)", &world_.resources.balanceEditor_.bossBulletPenetration, 0.1f, 0.0f, 999.0f);
        ImGui::Checkbox("ランダム拡散", &world_.resources.balanceEditor_.bossRandomSpread);
        if (world_.resources.enemy_) {
            ImGui::Text("ボスレベル: %d", world_.resources.enemy_->GetLevel());
            ImGui::Text("ボス経験値: %u", world_.resources.enemy_->GetEnemyExp());
        }
    }

    if (ImGui::CollapsingHeader("敵RPG / 陣営", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("経験値敵をボスと敵対させる", &world_.resources.balanceEditor_.expEnemyHostileToBoss);
        ImGui::DragInt("ボスから経験値敵へのダメージ", &world_.resources.balanceEditor_.bossExpEnemyDamage, 1.0f, 1, 999);
        ImGui::DragInt("ボスが経験値敵撃破で回復", &world_.resources.balanceEditor_.bossHealOnExpEnemyKill, 1.0f, 0, 999);
        ImGui::DragInt("ボスの必要撃破数/レベル", &world_.resources.balanceEditor_.bossKillsPerLevel, 1.0f, 1, 99);
        ImGui::DragInt("ボス最大HP増加/レベル", &world_.resources.balanceEditor_.bossMaxHpGainPerLevel, 1.0f, 0, 999);
        ImGui::DragInt("ボス攻撃力増加/レベル", &world_.resources.balanceEditor_.bossDamageGainPerLevel, 1.0f, 0, 99);
        ImGui::Checkbox("ボスのレベリング狩りモード", &world_.resources.balanceEditor_.bossLevelingModeEnabled);
        ImGui::DragFloat("狩り開始 プレイヤー距離", &world_.resources.balanceEditor_.bossLevelingEnterDistance, 0.5f, 1.0f, 120.0f);
        ImGui::DragFloat("狩り終了 プレイヤー距離", &world_.resources.balanceEditor_.bossLevelingExitDistance, 0.5f, 0.5f, 120.0f);
        ImGui::DragFloat("狩り探索半径", &world_.resources.balanceEditor_.bossLevelingSearchRadius, 1.0f, 1.0f, 200.0f);
        ImGui::DragFloat("180度旋回にかかる秒数", &world_.resources.balanceEditor_.bossAimTurnHalfSeconds, 0.05f, 0.05f, 5.0f);
        if (world_.resources.enemy_) {
            ImGui::Text("現在のボスモード: %s", world_.resources.enemy_->IsLevelingModeActive() ? "レベリング狩り" : "プレイヤー圧力");
        }
        ImGui::TextWrapped("有効にすると、ボスと経験値敵が敵対陣営として衝突します。ボスは経験値敵を倒すと回復し、レベルアップします。");
    }

    ImGui::Separator();
    if (ImGui::Button("実行中ゲームへ適用")) {
        world_.resources.currentLevelData_.balance = world_.gameplaySettings->BuildBalanceJsonFromEditor();
        world_.resources.enemyManager_->SetDefaultRandomSpawnEnabled(world_.resources.balanceEditor_.defaultRandomSpawnEnabled);
        world_.levelRuntime->ApplyLevelBalance(world_.resources.currentLevelData_.balance);
        world_.resources.balanceEditor_.statusMessage = "Applied balance to running game.";
    }
    ImGui::SameLine();
    if (ImGui::Button("level_test.jsonへ保存")) {
        world_.gameplaySettings->SaveBalanceEditorToLevelFile("resources/levels/level_test.json");
    }
    if (ImGui::Button("JSONから再読み込み")) {
        LevelData levelData;
        if (world_.levelRuntime->LoadLevelFile(levelData)) {
            world_.gameplaySettings->LoadBalanceEditorFromJson(levelData.balance);
            world_.resources.balanceEditor_.statusMessage = "Reloaded balance editor values from JSON.";
        } else {
            world_.resources.balanceEditor_.statusMessage = "Failed to reload level JSON.";
        }
    }

    if (!world_.resources.balanceEditor_.statusMessage.empty()) {
        ImGui::TextWrapped("%s", world_.resources.balanceEditor_.statusMessage.c_str());
    }
    if (!embedded) {
        ImGui::End();
    }
#else
    (void)embedded;
#endif
}

void GameplayEditor::ApplyLevelObject(const LevelObject& levelObject, bool allowBossSpawn)
{
    if (levelObject.type == "PlayerSpawn" || levelObject.type == "BossSpawn") {
        if (!allowBossSpawn) {
            return;
        }
        std::cerr << "[LevelLoader] Spawn markers are ignored after initialization: " << levelObject.name << std::endl;
        return;
    }
    if (levelObject.type == "Enemy") {
        const int hp = ReadCustomInt(levelObject.customProperties, "hp", -1);
        world_.resources.enemyManager_->SpawnLevelEnemy(levelObject.transform.translate, levelObject.prefab, hp);
        return;
    }
    if (levelObject.type == "SpawnArea") {
        AddLevelSpawnAreaFromObject(levelObject);
        return;
    }
    if (levelObject.type == "Obstacle") {
        world_.resources.stage_->AddLevelObstacle(levelObject.transform, levelObject.prefab);
        world_.presentation.stagePostCacheValid_ = false;
        return;
    }
    if (levelObject.type == "Item") {
        world_.levelRuntime->AddLevelItem(levelObject);
        return;
    }
    if (levelObject.type == "MESH") {
        const std::filesystem::path modelPath = std::filesystem::path("resources") / levelObject.prefab;
        if (levelObject.prefab.empty() || !std::filesystem::exists(modelPath)) {
            std::cerr << "[LevelLoader] Skipped MESH with missing model: " << levelObject.prefab << " (" << levelObject.name << ")"
                      << std::endl;
            return;
        }

        LevelVisualObject visual{};
        visual.name = levelObject.name;
        visual.object = std::make_unique<myEngine::Object3d>();
        visual.object->Initialize();
        visual.object->SetModel(levelObject.prefab);
        visual.object->SetTransform(levelObject.transform);
        visual.object->Update();
        world_.resources.levelItems_.push_back(std::move(visual));
        return;
    }

    std::cerr << "[LevelLoader] Unsupported object type: " << levelObject.type << " (" << levelObject.name << ")" << std::endl;
}

void GameplayEditor::AddLevelSpawnArea(const LevelSpawnArea& spawnArea)
{
    EnemyManager::SpawnArea area{};
    area.name = spawnArea.name;
    area.prefab = spawnArea.prefab;
    area.center = spawnArea.center;
    area.size = spawnArea.size;
    area.spawnInterval = spawnArea.spawnInterval;
    area.maxAlive = spawnArea.maxAlive;
    area.hp = spawnArea.hp;
    area.enabled = spawnArea.enabled;
    world_.resources.enemyManager_->AddLevelSpawnArea(area);
}

void GameplayEditor::AddLevelSpawnAreaFromObject(const LevelObject& levelObject)
{
    LevelSpawnArea spawnArea{};
    spawnArea.name = levelObject.name;
    spawnArea.prefab = levelObject.prefab;
    spawnArea.center = levelObject.transform.translate;
    spawnArea.size = levelObject.transform.scale;
    spawnArea.spawnInterval = ReadCustomFloat(levelObject.customProperties, "spawnInterval", 2.0f);
    spawnArea.maxAlive = ReadCustomInt(levelObject.customProperties, "maxAlive", 8);
    spawnArea.hp = ReadCustomInt(levelObject.customProperties, "hp", -1);
    spawnArea.enabled = ReadCustomBool(levelObject.customProperties, "enabled", true);
    spawnArea.prefab = ReadCustomString(levelObject.customProperties, "enemyPrefab", spawnArea.prefab);
    AddLevelSpawnArea(spawnArea);
}

void GameplayEditor::UpdateLevelBossPhases()
{
    if (!world_.resources.enemy_ || world_.resources.enemy_->GetMaxHp() <= 0) {
        return;
    }

    // HP比が閾値以下になった未発動の段階を配列順で適用する。同じ更新で複数段階が成立し得る。
    const float hpRate = static_cast<float>(world_.resources.enemy_->GetHp()) / static_cast<float>(world_.resources.enemy_->GetMaxHp());
    for (RuntimeBossPhase& runtimePhase : world_.resources.levelBossPhases_) {
        if (runtimePhase.activated || hpRate > runtimePhase.phase.startHpRate) {
            continue;
        }

        runtimePhase.activated = true;
        world_.combat.screenEffectDirector_.TriggerBossPhaseChange();
        world_.combatFlow->SetEventCallout(GetBossPhaseDisplayName(runtimePhase.phase), 1.10f);
        world_.presentation.cameraShakeTimer_ = (std::max)(world_.presentation.cameraShakeTimer_, 0.30f);
        world_.presentation.cameraShakeDuration_ = 0.30f;
        world_.presentation.cameraShakePower_ = (std::max)(world_.presentation.cameraShakePower_, 0.45f);
        std::cerr << "[Level Editor] Activate boss phase: " << runtimePhase.phase.name << std::endl;
        if (!runtimePhase.phase.message.empty()) {
            std::cerr << "[Level Editor] " << runtimePhase.phase.message << std::endl;
        }
        ApplyBossPhaseTuning(runtimePhase.phase);
        for (const LevelObject& object : runtimePhase.phase.objects) {
            ApplyLevelObject(object, true);
        }
    }
}

void GameplayEditor::ApplyBossPhaseTuning(const LevelBossPhase& phase)
{
    if (!phase.customProperties.is_object()) {
        return;
    }

    if (phase.customProperties.contains("bossAttack") && phase.customProperties["bossAttack"].is_object() && world_.resources.enemy_) {
        const nlohmann::json& attackJson = phase.customProperties["bossAttack"];
        Enemy::BossAttackConfig config = world_.resources.enemy_->GetBossAttackConfig();
        config.bulletSpeed = ReadCustomFloat(attackJson, "bulletSpeed", config.bulletSpeed);
        config.bulletCount = ReadCustomInt(attackJson, "bulletCount", config.bulletCount);
        config.spreadAngleDeg = ReadCustomFloat(attackJson, "spreadAngleDeg", config.spreadAngleDeg);
        config.cooldown = ReadCustomFloat(attackJson, "cooldown", config.cooldown);
        config.damage = static_cast<uint32_t>(ReadCustomInt(attackJson, "damage", static_cast<int>(config.damage)));
        config.bulletHp = ReadCustomFloat(attackJson, "bulletHp", config.bulletHp);
        config.bulletPenetration = ReadCustomFloat(attackJson, "bulletPenetration", config.bulletPenetration);
        config.randomSpread = ReadCustomBool(attackJson, "randomSpread", config.randomSpread);
        config.pattern = static_cast<Enemy::BossAttackConfig::Pattern>(
            (std::clamp)(ReadCustomInt(attackJson, "pattern", static_cast<int>(config.pattern)), 0, 3));
        world_.resources.enemy_->SetBossAttackConfig(config);
    }

    if (phase.customProperties.contains("effectPreset") && phase.customProperties["effectPreset"].is_object()) {
        ApplyLevelEffectPreset(phase.customProperties["effectPreset"]);
    }
}

void GameplayEditor::ApplyLevelEffectPreset(const nlohmann::json& effectJson)
{
    if (effectJson.contains("gridColor") && effectJson["gridColor"].is_object()) {
        world_.presentation.worldGridColor_ = ReadJsonVector4(effectJson["gridColor"], world_.presentation.worldGridColor_);
    }
    if (effectJson.contains("enemyGridColor") && effectJson["enemyGridColor"].is_object()) {
        world_.presentation.enemyGridColor_ = ReadJsonVector4(effectJson["enemyGridColor"], world_.presentation.enemyGridColor_);
    }
    if (effectJson.contains("bossOutlineColor") && effectJson["bossOutlineColor"].is_object() && world_.resources.enemyPostEffect_) {
        myEngine::BloomParam& enemyPost = world_.resources.enemyPostEffect_->GetParam();
        enemyPost.outlineColor = ReadJsonVector3(effectJson["bossOutlineColor"], enemyPost.outlineColor);
    }
    if (effectJson.contains("enemyBloomIntensity") && effectJson["enemyBloomIntensity"].is_number() && world_.resources.enemyPostEffect_) {
        world_.resources.enemyPostEffect_->GetParam().intensity = effectJson["enemyBloomIntensity"].get<float>();
    }
    if (effectJson.contains("gridBloomIntensity") && effectJson["gridBloomIntensity"].is_number() && world_.resources.neonGridPostEffect_) {
        world_.resources.neonGridPostEffect_->GetParam().intensity = effectJson["gridBloomIntensity"].get<float>();
    }
    if (effectJson.contains("cameraShakePower") && effectJson["cameraShakePower"].is_number()) {
        world_.presentation.cameraShakePower_ = effectJson["cameraShakePower"].get<float>();
        world_.presentation.cameraShakeTimer_ = world_.presentation.cameraShakeDuration_;
    }
}

void GameplayEditor::QueueLevelEditorPreview()
{
    if (!world_.resources.neonGridRenderer_) {
        return;
    }

    for (const LevelObject& object : world_.resources.currentLevelData_.objects) {
        QueueLevelObjectPreview(object, {0.45f, 0.95f, 1.0f, 0.65f});
    }
    for (const LevelSpawnArea& spawnArea : world_.resources.currentLevelData_.spawnAreas) {
        QueueLevelSpawnAreaPreview(spawnArea, {1.0f, 0.85f, 0.2f, 0.70f});
    }
    for (const RuntimeBossPhase& runtimePhase : world_.resources.levelBossPhases_) {
        const myEngine::Vector4 color =
            runtimePhase.activated ? myEngine::Vector4{1.0f, 0.25f, 0.25f, 0.85f} : myEngine::Vector4{0.85f, 0.35f, 1.0f, 0.45f};
        for (const LevelObject& object : runtimePhase.phase.objects) {
            QueueLevelObjectPreview(object, color);
        }
    }
}

void GameplayEditor::QueueLevelObjectPreview(const LevelObject& levelObject, const myEngine::Vector4& color)
{
    if (levelObject.type == "SpawnArea") {
        LevelSpawnArea spawnArea{};
        spawnArea.name = levelObject.name;
        spawnArea.prefab = levelObject.prefab;
        spawnArea.center = levelObject.transform.translate;
        spawnArea.size = levelObject.transform.scale;
        QueueLevelSpawnAreaPreview(spawnArea, color);
        return;
    }

    if (levelObject.type == "Obstacle") {
        world_.resources.neonGridRenderer_->QueueRectangle(
            levelObject.transform.translate,
            {MapChip::kBlockWidth * levelObject.transform.scale.x, MapChip::kBlockHeight * levelObject.transform.scale.y, 1.0f}, 0.08f,
            color);
        return;
    }

    const float radius = levelObject.type == "BossSpawn" ? 3.0f : 1.7f;
    world_.resources.neonGridRenderer_->QueueLocalGrid(levelObject.transform.translate, radius, 0.75f, 0.055f, color);
}

void GameplayEditor::QueueLevelSpawnAreaPreview(const LevelSpawnArea& spawnArea, const myEngine::Vector4& color)
{
    world_.resources.neonGridRenderer_->QueueRectangle(spawnArea.center, spawnArea.size, 0.09f, color);
    world_.resources.neonGridRenderer_->QueueLocalGrid(spawnArea.center, (std::min)(spawnArea.size.x, spawnArea.size.y) * 0.22f, 1.0f,
                                                       0.045f, color);
}
} // namespace gameplay
