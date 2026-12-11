// GameplayEditor のうち、F12 で開くゲームデバッグコンソールの画面。
#include "game/editor/session/GameplayEditor.h"
#include "game/session/GameplaySystems.h"
#include "game/session/GameplayHelpers.h"
#include "RuntimeProfiler.h"
#include <chrono>
#include <cstdio>
#include <string>
#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace gameplay {

using namespace detail;

void GameplayEditor::DrawGameplayDebugUi()
{
#ifdef USE_IMGUI
    if (!world_.developerView->showGameDebugConsole) {
        return;
    }

    ImGui::SetNextWindowSize(ImVec2(620.0f, 540.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("ゲームデバッグコンソール", &world_.developerView.Edit().showGameDebugConsole)) {
        ImGui::End();
        return;
    }

    if (ImGui::BeginTabBar("GameDebugTabs")) {
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
        const ImGuiTabItemFlags previewTabFlags =
            world_.resources.selectNeonSkinnedPreviewTab_ ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
        world_.resources.selectNeonSkinnedPreviewTab_ = false;
        if (world_.resources.neonSkinnedPreview_ && ImGui::BeginTabItem("Neon Preview", nullptr, previewTabFlags)) {
            world_.resources.neonSkinnedPreview_->DrawImGui();
            ImGui::EndTabItem();
        }
#endif
        if (ImGui::BeginTabItem("概要")) {
            DrawOverviewTab();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("ゲームプレイ")) {
            ImGui::Text("主砲: %s", world_.resources.player_->GetMainGun().name.c_str());
            bool noDamage = world_.resources.player_->IsDebugNoDamage();
            if (ImGui::Checkbox("デバッグ無敵: プレイヤーHPを減らさない", &noDamage)) {
                world_.resources.player_->SetDebugNoDamage(noDamage);
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("見た目")) {
            DrawLookTab();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("ポスト")) {
            DrawPostTab();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("ツール")) {
            DrawToolsTab();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("バランス")) {
            DrawLevelEditorBalanceLab(true);
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
#endif
}

#ifdef USE_IMGUI
void GameplayEditor::DrawOverviewTab()
{
    ImGui::Text("FPS: %.2f", ImGui::GetIO().Framerate);
    ImGui::Text("デルタタイム: %.8f", world_.combat.finalDeltaTime * 60.0f);
    ImGui::Text("経験値敵の数: %zu", world_.resources.enemyManager_ ? world_.resources.enemyManager_->GetEnemyCount() : 0);
    ImGui::Text("弾軌跡インスタンス数: %zu",
                world_.resources.bulletManager_ ? world_.resources.bulletManager_->GetTrailInstanceCount() : 0);
    world_.performanceMonitor->DrawPerformanceCaptureImGui();
    ImGui::SeparatorText("処理時間比較");
    world_.performanceMonitor->DrawPerformanceBreakdownImGui();
    ImGui::Separator();
    ImGui::Checkbox("追従HPバーを表示", &world_.visuals.Edit().showFollowHpBars);
    ImGui::Checkbox("プレイヤースタミナバーを表示", &world_.visuals.Edit().showPlayerStaminaBar);
    ImGui::Checkbox("当たり判定を表示 (F7)", &world_.developerView.Edit().showCollisionDebug);
    ImGui::Checkbox("弾の当たり判定も表示", &world_.developerView.Edit().showCollisionDebugBullets);
    ImGui::Checkbox("弾HP/貫通力ラベルを表示", &world_.developerView.Edit().showBulletStatusDebugOverlay);
    ImGui::Checkbox("弾HP/貫通力テーブルを表示", &world_.developerView.Edit().showBulletStatusDebugTable);
    ImGui::DragInt("弾ラベル最大数", &world_.developerView.Edit().bulletStatusDebugMaxLabels, 1.0f, 1, 200);
    ImGui::Checkbox("ポスト負荷表示を表示 (F8)", &world_.developerView.Edit().showPostProfileOverlay);
    bool gameplayOutlines = world_.combat.screenEffectDirector_.IsOutlineEnabled();
    if (ImGui::Checkbox("ゲーム用 Depth Based Outline", &gameplayOutlines)) {
        world_.combat.screenEffectDirector_.SetOutlineEnabled(gameplayOutlines);
    }
    ImGui::Text("F12: このコンソールを表示/非表示");
}

void GameplayEditor::DrawLookTab()
{
    if (ImGui::Button("見た目設定を保存")) {
        if (world_.gameplaySettings->SaveGameVisualConfig()) {
            world_.presentation.visualConfigStatus_ = "見た目設定を保存しました: resources/configs/gameVisuals.json";
        } else {
            world_.presentation.visualConfigStatus_ = "見た目設定の保存に失敗しました。";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("見た目設定を再読み込み")) {
        world_.gameplaySettings->LoadGameVisualConfig();
    }
    if (!world_.presentation.visualConfigStatus_.empty()) {
        ImGui::TextWrapped("%s", world_.presentation.visualConfigStatus_.c_str());
    }
    ImGui::Separator();
    DrawGameTextLook();
    ImGui::Separator();
    DrawStageSurfaceLook();
    DrawNeonLook();
    DrawBulletTrailLook();
}

void GameplayEditor::DrawGameTextLook()
{
    if (ImGui::CollapsingHeader("ゲーム文字 / ネオン", ImGuiTreeNodeFlags_DefaultOpen)) {
        const char* fontModes[] = {"オリジナルへ戻す (Meiryo)", "Zen Maru Gothic Bold"};
        bool appearanceChanged =
            ImGui::Combo("ゲームフォント", &world_.visuals.Edit().gameTextFontMode, fontModes, IM_ARRAYSIZE(fontModes));
        appearanceChanged |= ImGui::Checkbox("文字ネオンを有効化", &world_.visuals.Edit().gameTextNeonEnabled);
        appearanceChanged |= ImGui::Checkbox("黒アウトラインを表示", &world_.visuals.Edit().gameTextOutlineEnabled);
        appearanceChanged |= ImGui::ColorEdit4("文字アウトライン色", &world_.visuals.Edit().gameTextOutlineColor.x);
        appearanceChanged |= ImGui::DragFloat("文字アウトライン幅", &world_.visuals.Edit().gameTextOutlineThickness, 0.05f, 0.0f, 8.0f);
        appearanceChanged |= ImGui::ColorEdit4("文字発光色", &world_.visuals.Edit().gameTextNeonStyle.glowColor.x);
        appearanceChanged |=
            ImGui::DragFloat("文字発光源輝度", &world_.visuals.Edit().gameTextNeonStyle.sourceBrightness, 0.02f, 0.0f, 8.0f);
        appearanceChanged |=
            ImGui::DragFloat("文字ブルームしきい値", &world_.visuals.Edit().gameTextNeonStyle.threshold, 0.01f, 0.0f, 4.0f);
        appearanceChanged |= ImGui::DragFloat("文字内光強度", &world_.visuals.Edit().gameTextNeonStyle.innerIntensity, 0.01f, 0.0f, 4.0f);
        appearanceChanged |= ImGui::DragFloat("文字外光強度", &world_.visuals.Edit().gameTextNeonStyle.outerIntensity, 0.01f, 0.0f, 4.0f);
        if (ImGui::Button("文字表示を完全に元へ戻す")) {
            world_.visuals.Edit().gameTextFontMode = 0;
            world_.visuals.Edit().gameTextNeonEnabled = false;
            world_.visuals.Edit().gameTextOutlineEnabled = false;
            appearanceChanged = true;
        }
        if (appearanceChanged) {
            world_.gameplayHud->ApplyGameTextAppearance();
        }
        ImGui::TextDisabled("保存・再読込は上の見た目設定ボタンを使用します。 ");
    }
}

void GameplayEditor::DrawStageSurfaceLook()
{
    if (ImGui::CollapsingHeader("Phase 1.5 / 床・連続壁", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& surface = world_.visuals.Edit().stageSurface;
        ImGui::Checkbox("新しいステージ表現を使用", &surface.enabled);
        if (ImGui::Button("従来表示へ戻す")) {
            surface.enabled = false;
        }
        ImGui::SameLine();
        if (ImGui::Button("Phase 1.5 の初期値")) {
            surface = stagesurface::Settings{};
            surface.enabled = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Phase 1 比較")) {
            surface = stagesurface::Phase1Settings();
        }
        const char* wallStyles[] = {"Phase 1 / ベベルタイル", "Phase 1.5 / 連続した直線壁"};
        ImGui::Combo("壁の形状", &surface.wallStyle, wallStyles, 2);
        ImGui::Checkbox("外側の構造物", &surface.exteriorEnabled);
        ImGui::SliderFloat("外周壁の高さ", &surface.exteriorHeight, 1, 12);
        ImGui::SliderFloat("外周壁との間隔", &surface.exteriorGap, .5f, 12);
        ImGui::SliderFloat("外周壁の幅", &surface.exteriorWidth, .5f, 6);
        ImGui::SliderInt("内側の積層数", &surface.stackLevels, 1, 5);
        ImGui::SliderFloat("直線壁の発光線幅", &surface.wallLineWidth, .008f, .08f);
        ImGui::Checkbox("床に自機の局所光", &surface.floorLocalLight);
        ImGui::ColorEdit3("床の局所光色", &surface.floorLightColor.x);
        ImGui::SliderFloat("床の局所光強度", &surface.floorLocalIntensity, 0, 80);
        ImGui::SliderFloat("床の局所光半径", &surface.floorLocalRadius, 2, 24);
        ImGui::SliderFloat("光源の高さ（XY平面基準）", &surface.floorLocalHeight, .5f, 8);
        ImGui::SliderFloat("床の法線ディテール（実験）", &surface.floorDetail, 0, .2f);
        ImGui::Checkbox("開発用 / 軽く傾けた視点", &world_.developerView.Edit().developerStageTilt);
        ImGui::SliderFloat("比較視点の角度", &world_.developerView.Edit().developerStageTiltDegrees, 5, 28);
        ImGui::Checkbox("不透明3D床", &surface.floorEnabled);
        ImGui::ColorEdit3("床の色", &surface.floorColor.x);
        ImGui::SliderFloat("床の金属度", &surface.floorMetallic, 0.0f, 1.0f);
        ImGui::SliderFloat("床の粗さ", &surface.floorRoughness, 0.15f, 1.0f);
        ImGui::DragFloat("床の奥行き (+Z)", &surface.floorDepth, 0.01f, 1.02f, 8.0f);
        ImGui::DragFloat("床の外周余白", &surface.floorPadding, 0.25f, 0.0f, 64.0f);
        ImGui::DragFloat("床の照明強度", &surface.floorLightIntensity, 0.02f, 0.0f, 5.0f);
        ImGui::SliderFloat("床グリッドの最小画面幅 (px)", &surface.gridMinPixelWidth, 0.5f, 2.0f);
        ImGui::Checkbox("3D壁・ブロック", &surface.blocksEnabled);
        ImGui::ColorEdit3("ブロック本体色", &surface.blockColor.x);
        ImGui::ColorEdit3("ダメージブロック本体色", &surface.damageBlockColor.x);
        ImGui::SliderFloat("ブロックの金属度", &surface.blockMetallic, 0.0f, 1.0f);
        ImGui::SliderFloat("ブロックの粗さ", &surface.blockRoughness, 0.15f, 1.0f);
        ImGui::DragFloat("ブロックの見た目の高さ", &surface.blockHeight, 0.02f, 0.5f, 6.0f);
        ImGui::DragFloat("ブロック枠線の発光強度", &surface.blockEmission, 0.01f, 0.0f, 2.0f);
        ImGui::DragFloat("ブロックの照明強度", &surface.blockLightIntensity, 0.02f, 0.0f, 5.0f);
        ImGui::SliderInt("側面のライン分割", &surface.sideLineDivisions, 1, 8);
        stagesurface::Sanitize(surface);
        const char* stageDebugViews[] = {"エンジン設定に従う", "最終表示",       "Scene Color",  "Bloom Only", "線形深度",
                                         "Depth Edge",         "深度からの法線", "法線バッファ", "SSAO",       "SSR",
                                         "SSR Mask",           "粗さ",           "金属度",       "AO材質",     "材質分類"};
        int stageDebugView = world_.developerView->developerStageSurfaceDebugView + 1;
        if (ImGui::Combo("ステージ診断表示", &stageDebugView, stageDebugViews, IM_ARRAYSIZE(stageDebugViews))) {
            world_.developerView.Edit().developerStageSurfaceDebugView = stageDebugView - 1;
        }
        const char* resolveModes[] = {"エンジン設定", "OFF", "ON"};
        int ao = world_.developerView->developerStageSurfaceSSAO + 1, ssr = world_.developerView->developerStageSurfaceSSR + 1;
        if (ImGui::Combo("SSAO 比較", &ao, resolveModes, IM_ARRAYSIZE(resolveModes))) {
            world_.developerView.Edit().developerStageSurfaceSSAO = ao - 1;
        }
        if (ImGui::Combo("SSR 比較", &ssr, resolveModes, IM_ARRAYSIZE(resolveModes))) {
            world_.developerView.Edit().developerStageSurfaceSSR = ssr - 1;
        }
        ImGui::TextDisabled("衝突・移動・弾道を保持。傾斜視点は開発比較専用。保存は上の見た目設定ボタン。");
    }
}

void GameplayEditor::DrawNeonLook()
{
    if (ImGui::CollapsingHeader("ネオングリッド", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("背景グリッドを表示", &world_.visuals.Edit().showNeonGrid);
        ImGui::Checkbox("キャラ周辺グリッドを表示", &world_.visuals.Edit().showActorLocalGrid);
        ImGui::Checkbox("グリッドにポストエフェクト", &world_.visuals.Edit().enableNeonGridPostEffect);
        ImGui::DragFloat("背景グリッド間隔", &world_.visuals.Edit().worldGridSpacing, 0.05f, 0.25f, 8.0f);
        ImGui::DragFloat("背景グリッド線幅", &world_.visuals.Edit().worldGridLineWidth, 0.005f, 0.005f, 0.5f);
        ImGui::ColorEdit4("背景グリッド色", &world_.visuals.Edit().worldGridColor.x);
        ImGui::DragFloat("キャラ周辺グリッド半径", &world_.visuals.Edit().actorGridRadius, 0.05f, 0.5f, 16.0f);
        ImGui::DragFloat("キャラ周辺グリッド間隔", &world_.visuals.Edit().actorGridSpacing, 0.025f, 0.2f, 3.0f);
        ImGui::DragFloat("キャラ周辺グリッド線幅", &world_.visuals.Edit().actorGridLineWidth, 0.005f, 0.005f, 0.5f);
        ImGui::DragFloat("ネオンライン外縁フェード", &world_.visuals.Edit().neonLineSoftEdgeRatio, 0.01f, 0.0f, 0.95f);
        ImGui::DragFloat("ネオンライン芯の明るさ", &world_.visuals.Edit().neonLineCoreIntensity, 0.01f, 0.0f, 3.0f);
        ImGui::SeparatorText("ネオン三角形パーティクル");
        const char* triangleEffectModes[] = {"枠線ネオン", "旧モデル粒子", "ハイブリッド"};
        if (ImGui::Combo("三角形演出方式", &world_.visuals.Edit().neonTriangleEffectMode, triangleEffectModes,
                         IM_ARRAYSIZE(triangleEffectModes))) {
            myEngine::ParticleManager::GetInstance()->SetNeonTriangleEffectMode(
                static_cast<myEngine::ParticleManager::NeonTriangleEffectMode>(world_.visuals->neonTriangleEffectMode));
        }
        bool useGpuParticleUpdate = myEngine::ParticleManager::GetInstance()->IsUseGpuUpdate();
        if (ImGui::Checkbox("GPUパーティクル更新", &useGpuParticleUpdate)) {
            myEngine::ParticleManager::GetInstance()->SetUseGpuUpdate(useGpuParticleUpdate);
        }
        ImGui::TextDisabled("OFF: 旧CPU行列生成（枠線比較用）");
        ImGui::DragFloat("三角形 外光幅倍率", &world_.visuals.Edit().neonParticleTriangleGlowWidthScale, 0.05f, 1.0f, 8.0f);
        ImGui::DragFloat("三角形 白芯幅倍率", &world_.visuals.Edit().neonParticleTriangleCoreWidthScale, 0.01f, 0.01f, 1.0f);
        ImGui::DragFloat("三角形 発光強度", &world_.visuals.Edit().neonParticleTriangleBrightness, 0.05f, 0.0f, 5.0f);
        ImGui::DragInt("三角形 残像数", &world_.visuals.Edit().neonParticleTriangleTrailCopies, 1.0f, 0, 8);
        ImGui::DragFloat("三角形 残像間隔", &world_.visuals.Edit().neonParticleTriangleTrailSpacing, 0.01f, 0.0f, 2.0f);
        ImGui::DragFloat("三角形 出現時サイズ", &world_.visuals.Edit().neonParticleTriangleBirthScale, 0.01f, 0.05f, 1.0f);
        ImGui::ColorEdit4("プレイヤーグリッド色", &world_.visuals.Edit().playerGridColor.x);
        ImGui::ColorEdit4("ボスグリッド色", &world_.visuals.Edit().enemyGridColor.x);
        ImGui::ColorEdit4("経験値敵グリッド色", &world_.visuals.Edit().expEnemyGridColor.x);
        ImGui::Checkbox("画面外の周辺グリッドを省略", &world_.visuals.Edit().cullActorLocalGrid);
        ImGui::DragInt("経験値敵グリッド最大数", &world_.visuals.Edit().maxExpEnemyLocalGrids, 1.0f, 0, 60);
        ImGui::SeparatorText("ステージブロック枠線");
        ImGui::Checkbox("通常ブロックに3Dネオン枠線", &world_.visuals.Edit().showStageBlockNeonOutlines);
        ImGui::Checkbox("通常ブロック本体を表示", &world_.visuals.Edit().showStageNormalBlockBodies);
        ImGui::DragFloat("共通ブロック枠線幅", &world_.visuals.Edit().stageBlockNeonLineWidth, 0.005f, 0.005f, 0.5f);
        ImGui::DragFloat("共通ブロック枠線の深度オフセット", &world_.visuals.Edit().stageBlockNeonDepthBias, 0.001f, 0.0f, 0.2f);
        ImGui::ColorEdit4("通常ブロック枠線色", &world_.visuals.Edit().stageBlockNeonColor.x);
        ImGui::Checkbox("ダメージブロックに3Dネオン枠線", &world_.visuals.Edit().showStageDamageBlockNeonOutlines);
        ImGui::ColorEdit4("ダメージブロック枠線色", &world_.visuals.Edit().stageDamageBlockNeonColor.x);
        ImGui::DragFloat("ダメージブロック点滅速度", &world_.visuals.Edit().stageDamageBlockPulseSpeed, 0.1f, 0.0f, 30.0f);
        ImGui::DragFloatRange2("ダメージブロック点滅輝度", &world_.visuals.Edit().stageDamageBlockPulseMin,
                               &world_.visuals.Edit().stageDamageBlockPulseMax, 0.01f, 0.0f, 4.0f, "最小 %.2f", "最大 %.2f");
        ImGui::SeparatorText("経験値敵ネオン表示");
        const char* expEnemyNeonModes[] = {"3Dモデル", "ビルボード枠線", "3D枠線", "黒塗り+3D枠線"};
        ImGui::Combo("経験値敵の表示", &world_.visuals.Edit().expEnemyNeonRenderMode, expEnemyNeonModes,
                     IM_ARRAYSIZE(expEnemyNeonModes));
        ImGui::DragFloat("四角敵ネオンサイズ", &world_.visuals.Edit().expEnemyNeonSquareSize, 0.025f, 0.2f, 4.0f);
        ImGui::DragFloat("三角敵ネオン半径", &world_.visuals.Edit().expEnemyNeonTriangleRadius, 0.025f, 0.2f, 4.0f);
        ImGui::DragFloat("五角敵ネオン半径", &world_.visuals.Edit().expEnemyNeonPentagonRadius, 0.025f, 0.2f, 4.0f);
        ImGui::DragFloat("射撃敵ネオン半径", &world_.visuals.Edit().expEnemyNeonShooterRadius, 0.025f, 0.2f, 4.0f);
        ImGui::DragFloat("敵ネオン線幅", &world_.visuals.Edit().expEnemyNeonLineWidth, 0.005f, 0.01f, 0.5f);
        ImGui::SeparatorText("プレイヤー / ボス ネオン表示");
        const char* actorNeonModes[] = {"3Dモデル", "ビルボード枠線"};
        ImGui::Combo("プレイヤー表示", &world_.visuals.Edit().playerNeonRenderMode, actorNeonModes, IM_ARRAYSIZE(actorNeonModes));
        ImGui::Combo("ボス表示", &world_.visuals.Edit().bossNeonRenderMode, actorNeonModes, IM_ARRAYSIZE(actorNeonModes));
        ImGui::DragFloat("プレイヤー板ポリ半径", &world_.visuals.Edit().playerNeonBillboardRadius, 0.025f, 0.2f, 4.0f);
        ImGui::DragFloat("ボス板ポリ半径", &world_.visuals.Edit().bossNeonBillboardRadius, 0.025f, 0.2f, 5.0f);
        ImGui::DragFloat("プレイヤー/ボス線幅", &world_.visuals.Edit().actorNeonBillboardLineWidth, 0.005f, 0.01f, 0.5f);
        ImGui::SeparatorText("ボス砲塔位置");
        ImGui::DragFloat("ボス砲塔 前後位置", &world_.visuals.Edit().bossNeonBarrelForwardOffset, 0.01f, -2.0f, 3.0f);
        ImGui::DragFloat("ボス砲塔 横位置", &world_.visuals.Edit().bossNeonBarrelSideOffset, 0.01f, -2.0f, 2.0f);
        ImGui::DragFloat("ボス砲塔 長さ", &world_.visuals.Edit().bossNeonBarrelLengthScale, 0.01f, 0.1f, 4.0f);
        ImGui::DragFloat("ボス砲塔 太さ", &world_.visuals.Edit().bossNeonBarrelWidthScale, 0.01f, 0.05f, 2.0f);
        ImGui::DragFloat("ボス砲塔 角度補正", &world_.visuals.Edit().bossNeonBarrelAngleDeg, 0.25f, -180.0f, 180.0f);
        ImGui::SeparatorText("板ポリ本体の塗り");
        ImGui::Checkbox("プレイヤー/ボス本体を暗く塗る", &world_.visuals.Edit().fillActorNeonBodies);
        ImGui::ColorEdit4("本体の塗り色", &world_.visuals.Edit().actorNeonBodyFillColor.x, ImGuiColorEditFlags_Float);
        ImGui::SliderFloat("ダッシュ中の本体濃度", &world_.visuals.Edit().playerDashCurrentAlpha, 0.05f, 1.0f);
        ImGui::SliderFloat("残像の濃度", &world_.visuals.Edit().playerAfterimageAlpha, 0.05f, 1.0f);
        ImGui::DragFloat("残像の生成間隔", &world_.visuals.Edit().playerAfterimageInterval, 0.005f, 0.01f, 0.25f);
        ImGui::DragFloat("残像の寿命", &world_.visuals.Edit().playerAfterimageLifetime, 0.01f, 0.05f, 1.0f);
        ImGui::SeparatorText("ネオン三角形デモ");
        ImGui::Checkbox("ネオン三角形デモを表示", &world_.visuals.Edit().showNeonTriangleDemo);
        ImGui::DragFloat3("ネオン三角形 位置", &world_.visuals.Edit().neonTriangleDemoCenter.x, 0.05f);
        ImGui::DragFloat("ネオン三角形 半径", &world_.visuals.Edit().neonTriangleDemoRadius, 0.05f, 0.1f, 12.0f);
        ImGui::DragFloat("ネオン三角形 線幅", &world_.visuals.Edit().neonTriangleDemoLineWidth, 0.005f, 0.005f, 1.0f);
        ImGui::DragFloat("ネオン三角形 回転速度", &world_.visuals.Edit().neonTriangleDemoRotateSpeed, 0.01f, -5.0f, 5.0f);
        ImGui::ColorEdit4("ネオン三角形 色", &world_.visuals.Edit().neonTriangleDemoColor.x);
    }
}

void GameplayEditor::DrawBulletTrailLook()
{
    if (ImGui::CollapsingHeader("弾の軌跡", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("弾軌跡にポストエフェクト", &world_.visuals.Edit().enableBulletTrailPostEffect);
        BulletTrailSettings bulletTrail = world_.resources.bulletManager_->GetTrailSettings();
        ImGui::DragFloat("プレイヤー軌跡半幅", &bulletTrail.playerHalfWidth, 0.01f, 0.01f, 1.5f);
        ImGui::DragFloat("敵軌跡半幅", &bulletTrail.enemyHalfWidth, 0.01f, 0.01f, 1.5f);
        ImGui::DragFloat("軌跡の寿命", &bulletTrail.lifetime, 0.01f, 0.02f, 1.5f);
        ImGui::DragInt("軌跡の最大点数", &bulletTrail.maxPoints, 1.0f, 2, 80);
        ImGui::DragInt("軌跡の補間数", &bulletTrail.interpolationSteps, 1.0f, 1, 12);
        ImGui::DragFloat("先端の太さ倍率", &bulletTrail.headWidthScale, 0.01f, 0.0f, 4.0f);
        ImGui::DragFloat("末端の太さ倍率", &bulletTrail.tailWidthScale, 0.01f, 0.0f, 4.0f);
        ImGui::DragFloat("太さの減衰カーブ", &bulletTrail.widthCurvePower, 0.01f, 0.05f, 6.0f);
        ImGui::DragFloat("色の減衰カーブ", &bulletTrail.colorCurvePower, 0.01f, 0.05f, 6.0f);
        ImGui::Checkbox("弾の色を軌跡に使う", &bulletTrail.useObjectColorForTrail);
        ImGui::ColorEdit4("プレイヤー弾色", &bulletTrail.playerObjectColor.x);
        ImGui::ColorEdit4("敵弾色", &bulletTrail.enemyObjectColor.x);
        ImGui::ColorEdit4("反射弾色", &bulletTrail.reflectableObjectColor.x);
        if (bulletTrail.useObjectColorForTrail) {
            ImGui::DragFloat("軌跡先端の発光倍率", &bulletTrail.trailHeadIntensity, 0.01f, 0.0f, 5.0f);
            ImGui::DragFloat("軌跡末端の発光倍率", &bulletTrail.trailTailIntensity, 0.01f, 0.0f, 5.0f);
            ImGui::DragFloat("軌跡先端の透明度", &bulletTrail.trailHeadAlpha, 0.01f, 0.0f, 1.0f);
            ImGui::DragFloat("軌跡末端の透明度", &bulletTrail.trailTailAlpha, 0.01f, 0.0f, 1.0f);
        } else {
            ImGui::ColorEdit4("軌跡開始色", &bulletTrail.startColor.x);
            ImGui::ColorEdit4("プレイヤー軌跡終了色", &bulletTrail.playerEndColor.x);
            ImGui::ColorEdit4("敵軌跡終了色", &bulletTrail.enemyEndColor.x);
            ImGui::ColorEdit4("反射弾軌跡終了色", &bulletTrail.reflectableEndColor.x);
        }
        world_.resources.bulletManager_->SetTrailSettings(bulletTrail);
    }
}

void GameplayEditor::DrawPostTab()
{
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    DrawBloomComparison();
#endif
    if (ImGui::Button("ポスト設定を保存")) {
        if (world_.gameplaySettings->SaveGamePostEffectConfig()) {
            world_.presentation.postEffectConfigStatus_ = "ポスト設定を保存しました: resources/configs/gamePostEffects.json";
        } else {
            world_.presentation.postEffectConfigStatus_ = "ポスト設定の保存に失敗しました。";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("ポスト設定を再読み込み")) {
        world_.gameplaySettings->LoadGamePostEffectConfig();
    }
    if (!world_.presentation.postEffectConfigStatus_.empty()) {
        ImGui::TextWrapped("%s", world_.presentation.postEffectConfigStatus_.c_str());
    }
    ImGui::Separator();
    if (ImGui::Button("全ポスト有効")) {
        world_.visuals.Edit().enableNeonGridPostEffect = true;
        world_.visuals.Edit().enableStagePostEffect = true;
        world_.visuals.Edit().enableBulletTrailPostEffect = true;
        world_.visuals.Edit().enableParticlePostEffect = true;
        world_.visuals.Edit().enablePlayerPostEffect = true;
        world_.visuals.Edit().enableEnemyPostEffect = true;
        world_.visuals.Edit().enableExpEnemyPostEffect = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("全ポスト無効")) {
        world_.visuals.Edit().enableNeonGridPostEffect = false;
        world_.visuals.Edit().enableStagePostEffect = false;
        world_.visuals.Edit().enableBulletTrailPostEffect = false;
        world_.visuals.Edit().enableParticlePostEffect = false;
        world_.visuals.Edit().enablePlayerPostEffect = false;
        world_.visuals.Edit().enableEnemyPostEffect = false;
        world_.visuals.Edit().enableExpEnemyPostEffect = false;
    }
    if (ImGui::CollapsingHeader("プレイヤー", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("プレイヤーポストを有効", &world_.visuals.Edit().enablePlayerPostEffect);
        world_.gameplaySettings->DrawPostEffectParamControls("Player", world_.resources.playerPostEffect_->GetParam());
    }
    if (ImGui::CollapsingHeader("ボス敵")) {
        ImGui::Checkbox("ボス敵ポストを有効", &world_.visuals.Edit().enableEnemyPostEffect);
        world_.gameplaySettings->DrawPostEffectParamControls("Enemy", world_.resources.enemyPostEffect_->GetParam());
    }
    if (ImGui::CollapsingHeader("経験値敵")) {
        ImGui::Checkbox("経験値敵ポストを有効", &world_.visuals.Edit().enableExpEnemyPostEffect);
        world_.gameplaySettings->DrawPostEffectParamControls("ExpEnemy", world_.resources.expEnemyPostEffect_->GetParam());
        ImGui::DragFloat("ポスト省略範囲 半幅", &world_.visuals.Edit().expEnemyPostVisibleHalfWidth, 0.5f, 10.0f, 80.0f);
        ImGui::DragFloat("ポスト省略範囲 半高さ", &world_.visuals.Edit().expEnemyPostVisibleHalfHeight, 0.5f, 10.0f, 60.0f);
    }
    if (ImGui::CollapsingHeader("ステージ")) {
        ImGui::Checkbox("ステージポストを有効", &world_.visuals.Edit().enableStagePostEffect);
        world_.gameplaySettings->DrawPostEffectParamControls("Stage", world_.resources.stagePostEffect_->GetParam());
        ImGui::Text("ステージは軽量化のためブルーム加算のみを使います。");
    }
    if (ImGui::CollapsingHeader("共有オブジェクト発光")) {
        world_.gameplaySettings->DrawPostEffectParamControls("SharedObjectBloom",
                                                             world_.resources.sharedObjectBloomPostEffect_->GetParam());
        ImGui::TextWrapped("プレイヤー、敵、経験値敵、ステージなどの単体発光をまとめる共通パスです。");
    }
    DrawGridAndTrailPost();
    DrawDeathPulsePost();
    DrawSlowMotionPost();
}

#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
void GameplayEditor::DrawBloomComparison()
{
    const char* bloomModes[] = {"Engine setting", "Bloom OFF", "Legacy Bloom", "Quality Bloom", "Light Bloom"};
    int bloomSelection = world_.developerView->developerBloomComparisonMode + 1;
    ImGui::BeginDisabled(myEngine::RuntimeProfiler::Get().IsCaptureActive());
    if (ImGui::Combo("Developer Bloom comparison", &bloomSelection, bloomModes, 5)) {
        world_.developerView.Edit().developerBloomComparisonMode = bloomSelection - 1;
    }
    const char* toneModes[] = {"Engine tone mapping", "Legacy ACES", "Hue-preserving shoulder"};
    int toneSelection = world_.developerView->developerToneMappingMode < 0 ? 0 : world_.developerView->developerToneMappingMode;
    if (ImGui::Combo("Developer tone mapping", &toneSelection, toneModes, 3)) {
        world_.developerView.Edit().developerToneMappingMode = toneSelection == 0 ? -1 : toneSelection;
    }
    ImGui::Checkbox("Freeze game for Bloom comparison", &world_.developerView.Edit().developerBloomFreeze);
    ImGui::EndDisabled();
    ImGui::TextWrapped(
        "Developer-only temporary comparison. OFF/Legacy/Quality/Light affects local object and global Bloom; source cores, camera and gameplay remain unchanged. Text glow uses its own display-safe additive route after tone mapping. Engine setting restores the normal configuration.");
    ImGui::BeginDisabled(world_.presentation.developerGameCapture_.IsBusy() || world_.gameplayQueries->IsNeonShowcaseActive() ||
                         myEngine::RuntimeProfiler::Get().IsCaptureActive());
    ImGui::InputText("Game capture label", world_.presentation.developerGameCaptureLabel_,
                     sizeof(world_.presentation.developerGameCaptureLabel_));
    if (ImGui::Button("Save game clean PNG + metadata")) {
        if (world_.presentation.developerGameCaptureDirectory_.empty()) {
            world_.presentation.developerGameCaptureDirectory_ =
                "generated/neon_bloom_presentation/game_" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                                                                               std::chrono::system_clock::now().time_since_epoch())
                                                                               .count());
        }
        char name[96]{};
        std::snprintf(name, sizeof(name), "%03u_%s", world_.presentation.developerGameCaptureNumber_++,
                      world_.presentation.developerGameCaptureLabel_);
        world_.presentation.developerGameCapture_.Request(world_.presentation.developerGameCaptureDirectory_, name, {});
    }
    ImGui::EndDisabled();
    ImGui::TextWrapped("%s", world_.presentation.developerGameCapture_.GetStatus().c_str());
    if (!world_.presentation.developerGameCaptureDirectory_.empty()) {
        ImGui::TextWrapped("Game captures: %s", world_.presentation.developerGameCaptureDirectory_.c_str());
    }
    ImGui::TextWrapped(
        "Manual comparison: freeze once, keep camera/tone/appearance unchanged, and capture OFF/Legacy/Quality individually. Unfrozen captures are labelled live gameplay, not identical-frame A/B. Sharp projectile capture is full-resolution in Quality/OFF; Legacy intentionally retains its old half-resolution source.");
    ImGui::Separator();
}
#endif

void GameplayEditor::DrawGridAndTrailPost()
{
    if (ImGui::CollapsingHeader("グリッド / 弾軌跡 / パーティクル")) {
        ImGui::Checkbox("グリッドポストを有効", &world_.visuals.Edit().enableNeonGridPostEffect);
        myEngine::BloomParam& gridPost = world_.resources.neonGridPostEffect_->GetParam();
        ImGui::DragFloat("グリッド発光強度", &gridPost.intensity, 0.01f, 0.0f, 6.0f);
        ImGui::DragFloat("グリッドQuality Gain", &gridPost.bloomGain, 0.01f, 0.0f, 2.0f);
        ImGui::DragFloat("グリッド発光しきい値", &gridPost.threshold, 0.01f, 0.0f, 2.0f);
        ImGui::Checkbox("弾軌跡ポストを有効", &world_.visuals.Edit().enableBulletTrailPostEffect);
        myEngine::BloomParam& bulletTrailPost = world_.resources.bulletTrailPostEffect_->GetParam();
        ImGui::DragFloat("弾軌跡発光強度", &bulletTrailPost.intensity, 0.01f, 0.0f, 8.0f);
        ImGui::DragFloat("弾軌跡Quality Gain", &bulletTrailPost.bloomGain, 0.01f, 0.0f, 2.0f);
        ImGui::DragFloat("弾軌跡発光しきい値", &bulletTrailPost.threshold, 0.01f, 0.0f, 2.0f);
        auto head = world_.resources.neonProjectileRenderer_->GetParams();
        bool changed = ImGui::Checkbox("Neon Projectile Heads", &head.enabled);
        changed |= ImGui::DragFloat("Head Length", &head.headLength, 0.01f, 0.05f, 3.0f);
        changed |= ImGui::DragFloat("Head Width", &head.headWidth, 0.01f, 0.03f, 1.5f);
        changed |= ImGui::DragFloat("Head Emission", &head.headIntensity, 0.05f, 0.0f, 8.0f);
        changed |= ImGui::DragFloat("Pale Core Emission", &head.coreIntensity, 0.05f, 0.0f, 12.0f);
        changed |= ImGui::DragFloat("Head Halo Alpha", &head.haloAlpha, 0.01f, 0.0f, 0.4f);
        if (changed) {
            world_.resources.neonProjectileRenderer_->SetParams(head);
        }
        ImGui::TextWrapped("Head controls are session-only. Bullet movement and collision are unchanged.");
        ImGui::Checkbox("三角パーティクルポストを有効", &world_.visuals.Edit().enableParticlePostEffect);
        myEngine::BloomParam& particlePost = world_.resources.particlePostEffect_->GetParam();
        ImGui::DragFloat("三角パーティクル発光強度", &particlePost.intensity, 0.01f, 0.0f, 8.0f);
        ImGui::DragFloat("パーティクルQuality Gain", &particlePost.bloomGain, 0.01f, 0.0f, 2.0f);
        ImGui::DragFloat("三角パーティクル発光しきい値", &particlePost.threshold, 0.01f, 0.0f, 2.0f);
    }
}

void GameplayEditor::DrawDeathPulsePost()
{
    if (ImGui::CollapsingHeader("死亡チャージ / 衝撃波")) {
        ImGui::Checkbox("死亡時の画面衝撃波を有効", &world_.visuals.Edit().enableDeathPostPulse);
        ImGui::DragFloat("衝撃波の時間", &world_.visuals.Edit().deathPostPulseDuration, 0.01f, 0.1f, 2.0f);
        ImGui::DragFloat("死亡時ブルーム増幅", &world_.visuals.Edit().deathPostBloomBoost, 0.05f, 0.0f, 6.0f);
        ImGui::DragFloat("死亡時色収差", &world_.visuals.Edit().deathPostChromAbAmount, 0.001f, 0.0f, 0.2f);
        ImGui::DragFloat("衝撃波の歪み", &world_.visuals.Edit().deathPostShockwaveStrength, 0.001f, 0.0f, 0.15f);
        ImGui::DragFloat("衝撃波リング幅", &world_.visuals.Edit().deathPostShockwaveWidth, 0.001f, 0.005f, 0.25f);
        ImGui::DragFloat("衝撃波の到達半径", &world_.visuals.Edit().deathPostShockwaveMaxRadius, 0.01f, 0.1f, 1.5f);
    }
}

void GameplayEditor::DrawSlowMotionPost()
{
    if (ImGui::CollapsingHeader("スローモーション")) {
        ImGui::Text("スロー中: %s", world_.presentation.slowMotionPostActive_ ? "はい" : "いいえ");
        ImGui::Checkbox("スロー中もプレイヤー色を維持", &world_.visuals.Edit().keepPlayerColorDuringSlow);
        ImGui::DragFloat("スロー時 プレイヤー色収差", &world_.visuals.Edit().slowPlayerChromAbAmount, 0.001f, 0.0f, 0.2f);
        ImGui::DragFloat("スロー時 プレイヤー歪み", &world_.visuals.Edit().slowPlayerDistortionAmount, 0.001f, 0.0f, 0.2f);
        ImGui::DragFloat("スロー時 プレイヤーグリッチ", &world_.visuals.Edit().slowPlayerGlitchAmount, 0.001f, 0.0f, 0.2f);
    }
}

void GameplayEditor::DrawToolsTab()
{
    ImGui::Checkbox("パーティクルエディタを開く", &world_.developerView.Edit().showParticleEditor);
    ImGui::Separator();
    ImGui::Text("弾耐久デバッグ");
    ImGui::Checkbox("画面上ラベル", &world_.developerView.Edit().showBulletStatusDebugOverlay);
    ImGui::Checkbox("ライブ表", &world_.developerView.Edit().showBulletStatusDebugTable);
    ImGui::DragInt("画面上ラベル最大数", &world_.developerView.Edit().bulletStatusDebugMaxLabels, 1.0f, 1, 200);
    DrawBulletStatusDebugTable();
    ImGui::Separator();
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    if (world_.resources.neonSkinnedPreview_) {
        world_.resources.neonSkinnedPreview_->DrawImGui();
    }
    ImGui::Separator();
#endif
}
#endif
} // namespace gameplay
