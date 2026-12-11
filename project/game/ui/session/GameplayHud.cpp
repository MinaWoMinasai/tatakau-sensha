#include "game/ui/session/GameplayHud.h"
#include "game/session/GameplaySystems.h"
#include "game/weapon/CombatTypes.h"
#include "RuntimeProfiler.h"
#include "StartupTrace.h"
#include "game/ui/TankCombatNeonGeometry.h"
#include "game/effects/TankSpecialNeonGeometry.h"
#include "CollisionConfig.h"
#include "LogWrite.h"
#include "TextLabel.h"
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

namespace {

// 戦闘の画面の文字の形と文（レビュー2回目の R6）。
constexpr const char* kCombatTextPath = "resources/configs/combatText.json";

/// @brief kCombatTextPath の labels から id の文字を読み、TextLabel を作る。
/// @note 読めないときはログに書き、空の文と既定の形で作る（後で使う所が nullptr を踏まないように）。
std::unique_ptr<myEngine::TextLabel> MakeCombatTextLabel(const std::string& id)
{
    auto label = std::make_unique<myEngine::TextLabel>();
    if (!label->InitializeFromJson(myEngine::SpriteCommon::GetInstance(), kCombatTextPath, id)) {
        myEngine::LogWrite().Log("[GameplayHud] Missing text label '" + id + "' in " + kCombatTextPath + "\n");
        label->Initialize(myEngine::SpriteCommon::GetInstance(), "", myEngine::TextStyle{});
    }
    return label;
}

} // namespace

void GameplayHud::InitializeCombatTextUi()
{
    flowBannerText_ = MakeCombatTextLabel("flowBanner");

    bloomViewText_ = MakeCombatTextLabel("bloomView");
    eventCalloutText_ = MakeCombatTextLabel("eventCallout");
}

void GameplayHud::ApplyGameTextAppearance()
{
    myEngine::TextFontOverride fontOverride{};
    fontOverride.enabled = true;
    if (world_.visuals->gameTextFontMode == 0) {
        fontOverride.fontFamily = "Meiryo";
        fontOverride.fontWeight = 400;
    } else {
        fontOverride.fontFamily = "Zen Maru Gothic";
        fontOverride.fontPath = "resources/fonts/ZenMaruGothic-Bold.ttf";
        fontOverride.fontWeight = 700;
        fontOverride.overrideOutline = true;
        fontOverride.outlineColor =
            world_.visuals->gameTextOutlineEnabled ? world_.visuals->gameTextOutlineColor : myEngine::Vector4{0.0f, 0.0f, 0.0f, 0.0f};
        fontOverride.outlineThickness = world_.visuals->gameTextOutlineEnabled ? world_.visuals->gameTextOutlineThickness : 0.0f;
    }
    myEngine::TextRenderer::GetInstance()->SetFontOverride(fontOverride);

    world_.visuals.Edit().gameTextNeonStyle.enabled = world_.visuals->gameTextNeonEnabled;
    if (gameTextNeonEffect_) {
        gameTextNeonEffect_->SetStyle(world_.visuals->gameTextNeonStyle);
    }
}

void GameplayHud::DrawGameTextBloom()
{
    if (!world_.visuals->gameTextNeonEnabled || !gameTextNeonEffect_ || !world_.resources.player_) {
        return;
    }

    std::vector<myEngine::TextLabel*> labels;
    labels.reserve(32);
    if (eventCalloutTimer_ > 0.0f && eventCalloutText_) {
        labels.push_back(eventCalloutText_.get());
    }
    if (world_.combatFlow->GetState() != GameFlowState::Playing && flowBannerText_) {
        labels.push_back(flowBannerText_.get());
    }
    auto glow = world_.visuals->gameTextNeonStyle;
    if (eventCalloutTimer_ > 0 && eventCalloutText_ &&
        (eventCalloutText_->GetText() == "ダメージ" || eventCalloutText_->GetText() == "戦闘不能")) {
        glow.glowColor = {1, 0.08f, 0.025f, 1};
    }
    gameTextNeonEffect_->SetStyle(glow);
    gameTextNeonEffect_->DrawBloom(labels);
    gameTextNeonEffect_->SetStyle(world_.visuals->gameTextNeonStyle);
}

void GameplayHud::DrawSprite()
{
    if (world_.gameplayQueries->IsNeonShowcaseActive()) {
        return;
    }
    for (auto& vertices : hpBarBackgroundVertices_) {
        vertices.clear();
    }
    for (auto& vertices : hpBarFillVertices_) {
        vertices.clear();
    }
    staminaBarFillVertices_.clear();
    for (auto& vertices : hpBarOutlineVertices_) {
        vertices.clear();
    }
    if (world_.visuals->showFollowHpBars) {
        // ネオン表示のプレイヤーは、代わりにHP/スタミナを本体を囲む分割された弧で描く。
        const bool playerArcs = world_.visuals->playerNeonRenderMode == 1;
        if (!playerArcs && !world_.resources.player_->IsDead()) {
            DrawFollowHpBar(world_.resources.player_.get(), world_.resources.player_->GetWorldPosition(), world_.resources.player_->GetHp(),
                            world_.resources.player_->GetMaxHp(), 58.0f, -1.65f);
            if (world_.visuals->showPlayerStaminaBar) {
                const Player::PlayerStats& stats = world_.resources.player_->GetStats();
                DrawFollowStaminaBar(world_.resources.player_->GetWorldPosition(), stats.stamina, stats.maxStamina, 54.0f, -2.35f);
            }
        }
        if (world_.gameplayQueries->IsRunRivalActive() && !world_.resources.enemy_->IsDead()) {
            DrawFollowHpBar(world_.resources.enemy_.get(), world_.resources.enemy_->GetWorldPosition(), world_.resources.enemy_->GetHp(),
                            world_.resources.enemy_->GetMaxHp(), 92.0f, -3.25f);
        }
        // 小さい敵の HP バーは消せる（計画書 p9 の H2）。中ボスや大きい敵（大きさ1.4倍より上）はいつも出す。
        const bool smallBars = world_.runLook->smallEnemyHpBars;
        for (ExpEnemy* expEnemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (expEnemy && !expEnemy->IsDead() && (smallBars || expEnemy->GetSizeScale() > 1.4f)) {
                DrawFollowHpBar(expEnemy, expEnemy->GetWorldPosition(), expEnemy->GetHp(), expEnemy->GetMaxHp(), 36.0f, -1.05f);
            }
        }
    }
    DrawHpBarBatches();
    myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::kNormal);
    if (bloomViewText_ &&
        (world_.combatFramePipeline->GetBloomView() != 0 || world_.combatFramePipeline->IsBloomViewFrozen() || bloomViewLabelTimer_ > 0.0f)) {
        bloomViewText_->SetPosition({myEngine::WinApp::kClientWidth * 0.5f, myEngine::WinApp::kClientHeight - 40.0f});
        bloomViewText_->Draw();
    }
#if defined(USE_IMGUI) && !defined(NDEBUG)
    if (world_.developerView->showPostProfileOverlay && postProfileText_) {
        postProfileText_->Draw();
    }
    world_.gameplayEditor->DrawBulletStatusDebugOverlay();
#endif // defined(USE_IMGUI) && !defined(NDEBUG)
    if (eventCalloutTimer_ > 0.0f && eventCalloutText_) {
        eventCalloutText_->SetPosition(
            {myEngine::WinApp::kClientWidth * 0.5f, 112.0f});
        eventCalloutText_->Draw();
    }
    if (flowBannerText_ && world_.combatFlow->GetState() != GameFlowState::Playing && !(world_.survivorRunController->UsesResultScreen())) {
        flowBannerText_->Draw();
    }
    if (world_.combatFlow->GetPhase() != Phase::kFadeIn) {
        world_.survivorRunController->DrawUi();
        world_.combatFlow->DrawFade();
    }
}

void GameplayHud::InitializeFollowHpBarBatch()
{
    myEngine::TextureManager::GetInstance()->LoadTexture("resources/hpBarOutlineMask.png");
    myEngine::TextureManager::GetInstance()->LoadTexture("resources/hpBarFillMask.png");

    const uint32_t kMaxHpBarVertices = 4096;
    hpBarVertexResource_ =
        myEngine::Object3dCommon::GetInstance()->GetDxCommon()->CreateBufferResource(sizeof(myEngine::VertexData) * kMaxHpBarVertices);
    hpBarVertexBufferView_.BufferLocation = hpBarVertexResource_->GetGPUVirtualAddress();
    hpBarVertexBufferView_.SizeInBytes = sizeof(myEngine::VertexData) * kMaxHpBarVertices;
    hpBarVertexBufferView_.StrideInBytes = sizeof(myEngine::VertexData);
    hpBarVertexResource_->Map(0, nullptr, reinterpret_cast<void**>(&hpBarVertexData_));

    for (HpBarMaterialBuffer& material : hpBarMaterials_) {
        material.resource = myEngine::Object3dCommon::GetInstance()->GetDxCommon()->CreateBufferResource(sizeof(myEngine::Material));
        material.resource->Map(0, nullptr, reinterpret_cast<void**>(&material.data));
        *material.data = myEngine::MakeDefaultMaterial();
        material.data->shininess = 1.0f;
    }
    for (size_t i = 0; i < 4; ++i) {
        const float alpha = static_cast<float>(i + 1) / 4.0f;
        hpBarMaterials_[i * 3 + 0].data->color = {0.0f, 0.0f, 0.0f, 0.94f * alpha};
        hpBarMaterials_[i * 3 + 1].data->color = {0.46f, 1.0f, 0.56f, alpha};
        hpBarMaterials_[i * 3 + 2].data->color = {0.92f, 1.0f, 0.94f, 0.98f * alpha};
    }
    hpBarMaterials_[12].data->color = {1.0f, 0.82f, 0.12f, 1};

    hpBarTransformResource_ =
        myEngine::Object3dCommon::GetInstance()->GetDxCommon()->CreateBufferResource(sizeof(myEngine::TransformationMatrixWithShadow));
    hpBarTransformResource_->Map(0, nullptr, reinterpret_cast<void**>(&hpBarTransformData_));
    hpBarTransformData_->World = myEngine::MakeIdentity4x4();
    hpBarTransformData_->WorldInverseTranspose = myEngine::MakeIdentity4x4();
    hpBarTransformData_->LightWVP = myEngine::MakeIdentity4x4();
    hpBarTransformData_->WVP = myEngine::MakeOrthographicMatrix(0.0f, 0.0f, float(myEngine::WinApp::kClientWidth),
                                                                              float(myEngine::WinApp::kClientHeight), 0.0f, 100.0f);
}

void GameplayHud::DrawFollowHpBar(const void* ownerKey, const myEngine::Vector3& worldPos, int hp, int maxHp, float width, float yOffset)
{
    if (maxHp <= 0 || hp <= 0) {
        return;
    }

    HpBarVisibility& visibility = hpBarVisibility_[ownerKey];
    if (visibility.lastHp < 0) {
        visibility.lastHp = hp;
        visibility.lastMaxHp = maxHp;
    }
    const bool hpChanged = hp != visibility.lastHp || maxHp != visibility.lastMaxHp;
    if (hpChanged) {
        visibility.visibleTimer = 1.2f;
    } else if (visibility.lastHp < visibility.lastMaxHp && hp >= maxHp) {
        visibility.visibleTimer = 0.35f;
    }
    visibility.lastHp = hp;
    visibility.lastMaxHp = maxHp;

    const float targetAlpha = ownerKey == world_.resources.player_.get() || hp < maxHp || visibility.visibleTimer > 0.0f ? 1.0f : 0.0f;
    if (ownerKey == world_.resources.player_.get()) {
        visibility.alpha = 1.0f;
    }
    const float fadeSpeed = targetAlpha > visibility.alpha ? 10.0f : 4.0f;
    if (visibility.alpha < targetAlpha) {
        visibility.alpha = (std::min)(targetAlpha, visibility.alpha + world_.combatFramePipeline->GetDeltaTime() * fadeSpeed);
    } else if (visibility.alpha > targetAlpha) {
        visibility.alpha = (std::max)(targetAlpha, visibility.alpha - world_.combatFramePipeline->GetDeltaTime() * fadeSpeed);
    }
    visibility.visibleTimer = (std::max)(0.0f, visibility.visibleTimer - world_.combatFramePipeline->GetDeltaTime());

    if (visibility.alpha <= 0.0f) {
        return;
    }
    const float alpha = visibility.alpha;

    const float ratio = (std::clamp)(static_cast<float>(hp) / static_cast<float>(maxHp), 0.0f, 1.0f);
    const float height = (std::max)(9.0f, width * 0.18f);
    const myEngine::Vector2 screenPos = WorldToScreen(worldPos + myEngine::Vector3{0.0f, yOffset, 0.0f});
    const float kCullMargin = 80.0f;
    if (screenPos.x < -kCullMargin || screenPos.x > myEngine::WinApp::kClientWidth + kCullMargin || screenPos.y < -kCullMargin ||
        screenPos.y > myEngine::WinApp::kClientHeight + kCullMargin) {
        return;
    }

    const float inset = 3.0f;
    const float innerWidth = (std::max)(1.0f, width - inset * 2.0f);
    const float innerHeight = (std::max)(1.0f, height - inset * 2.0f);
    const float fillWidth = (std::max)(1.0f, innerWidth * ratio);
    const size_t alphaBucket = static_cast<size_t>((std::clamp)(static_cast<int>(std::ceil(alpha * 4.0f)) - 1, 0, 3));

    QueueHpBarQuad(hpBarBackgroundVertices_[alphaBucket], screenPos, {innerWidth, innerHeight});
    QueueHpBarQuad(hpBarFillVertices_[alphaBucket], {screenPos.x - innerWidth * 0.5f + fillWidth * 0.5f, screenPos.y},
                   {fillWidth, innerHeight});
    QueueHpBarQuad(hpBarOutlineVertices_[alphaBucket], screenPos, {width, height});
}

void GameplayHud::DrawFollowStaminaBar(const myEngine::Vector3& worldPos, float stamina, float maxStamina, float width, float yOffset)
{
    if (maxStamina <= 0.0f) {
        return;
    }
    const float ratio = (std::clamp)(stamina / maxStamina, 0.0f, 1.0f);
    const myEngine::Vector2 screenPos = WorldToScreen(worldPos + myEngine::Vector3{0.0f, yOffset, 0.0f});
    const float kCullMargin = 80.0f;
    if (screenPos.x < -kCullMargin || screenPos.x > myEngine::WinApp::kClientWidth + kCullMargin || screenPos.y < -kCullMargin ||
        screenPos.y > myEngine::WinApp::kClientHeight + kCullMargin) {
        return;
    }

    const float height = 7.0f;
    const float inset = 2.0f;
    const float innerWidth = (std::max)(1.0f, width - inset * 2.0f);
    const float innerHeight = (std::max)(1.0f, height - inset * 2.0f);
    const float fillWidth = innerWidth * ratio;
    constexpr size_t kOpaqueBucket = 3;
    QueueHpBarQuad(hpBarBackgroundVertices_[kOpaqueBucket], screenPos, {innerWidth, innerHeight});
    if (fillWidth > 0.0f) {
        QueueHpBarQuad(staminaBarFillVertices_, {screenPos.x - innerWidth * 0.5f + fillWidth * 0.5f, screenPos.y},
                       {fillWidth, innerHeight});
    }
    QueueHpBarQuad(hpBarOutlineVertices_[kOpaqueBucket], screenPos, {width, height});
}

void GameplayHud::QueueHpBarQuad(std::vector<myEngine::VertexData>& vertices, const myEngine::Vector2& center,
                                 const myEngine::Vector2& size)
{
    const float left = center.x - size.x * 0.5f;
    const float right = center.x + size.x * 0.5f;
    const float top = center.y - size.y * 0.5f;
    const float bottom = center.y + size.y * 0.5f;

    vertices.push_back({{left, bottom, 0.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f, -1.0f}});
    vertices.push_back({{left, top, 0.0f, 1.0f}, {0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}});
    vertices.push_back({{right, bottom, 0.0f, 1.0f}, {1.0f, 1.0f}, {0.0f, 0.0f, -1.0f}});
    vertices.push_back({{left, top, 0.0f, 1.0f}, {0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}});
    vertices.push_back({{right, top, 0.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}});
    vertices.push_back({{right, bottom, 0.0f, 1.0f}, {1.0f, 1.0f}, {0.0f, 0.0f, -1.0f}});
}

void GameplayHud::DrawHpBarBatch(uint32_t startVertex, uint32_t vertexCount, const std::string& textureFilePath,
                                 const HpBarMaterialBuffer& material)
{
    if (vertexCount == 0 || !hpBarVertexData_) {
        return;
    }

    auto* dxCommon = myEngine::Object3dCommon::GetInstance()->GetDxCommon();
    auto* commandList = dxCommon->GetList().Get();
    commandList->IASetVertexBuffers(0, 1, &hpBarVertexBufferView_);
    commandList->SetGraphicsRootConstantBufferView(0, material.resource->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(1, hpBarTransformResource_->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(10, material.resource->GetGPUVirtualAddress());
    commandList->SetGraphicsRootDescriptorTable(2, myEngine::TextureManager::GetInstance()->GetSrvHandleGPU(textureFilePath));
    commandList->DrawInstanced(vertexCount, 1, startVertex, 0);
}

void GameplayHud::DrawHpBarBatches()
{
    /// @brief HPバーの一括描画へ渡す位置・サイズ・色を表す。
    struct HpBarDrawCommand {
        uint32_t startVertex = 0;
        uint32_t vertexCount = 0;
        const char* textureFilePath = nullptr;
        const HpBarMaterialBuffer* material = nullptr;
    };

    std::array<HpBarDrawCommand, 13> drawCommands{};
    uint32_t currentVertex = 0;
    auto appendVertices = [&](const std::vector<myEngine::VertexData>& vertices, const char* textureFilePath,
                              const HpBarMaterialBuffer& material, size_t commandIndex) {
        if (vertices.empty() || currentVertex >= 4096u) {
            return;
        }
        const uint32_t count = (std::min)(static_cast<uint32_t>(vertices.size()), 4096u - currentVertex);
        std::copy_n(vertices.data(), count, hpBarVertexData_ + currentVertex);
        drawCommands[commandIndex] = {currentVertex, count, textureFilePath, &material};
        currentVertex += count;
    };

    for (size_t i = 0; i < hpBarBackgroundVertices_.size(); ++i) {
        appendVertices(hpBarBackgroundVertices_[i], "resources/hpBarFillMask.png", hpBarMaterials_[i * 3 + 0],
                       i * 3 + 0);
        appendVertices(hpBarFillVertices_[i], "resources/hpBarFillMask.png", hpBarMaterials_[i * 3 + 1],
                       i * 3 + 1);
        appendVertices(hpBarOutlineVertices_[i], "resources/hpBarOutlineMask.png", hpBarMaterials_[i * 3 + 2],
                       i * 3 + 2);
    }
    appendVertices(staminaBarFillVertices_, "resources/hpBarFillMask.png", hpBarMaterials_[12], 12);
    if (currentVertex == 0) {
        return;
    }

    hpBarTransformData_->WVP = myEngine::MakeOrthographicMatrix(0.0f, 0.0f, float(myEngine::WinApp::kClientWidth),
                                                                              float(myEngine::WinApp::kClientHeight), 0.0f, 100.0f);
    myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::kNormal);
    for (const HpBarDrawCommand& command : drawCommands) {
        if (command.vertexCount == 0) {
            continue;
        }
        DrawHpBarBatch(command.startVertex, command.vertexCount, command.textureFilePath, *command.material);
    }
}

myEngine::Vector2 GameplayHud::WorldToScreen(const myEngine::Vector3& worldPos) const
{
    myEngine::Matrix4x4 matVP = myEngine::Object3dCommon::GetInstance()->GetIsDebugCamera()
                                    ? world_.resources.debugCamera->GetViewMatrix() * world_.resources.debugCamera->GetProjectionMatrix()
                                    : world_.resources.camera->GetViewMatrix() * world_.resources.camera->GetProjectionMatrix();
    myEngine::Vector3 ndcPos = myEngine::TransformMatrix(worldPos, matVP);

    float screenX = (ndcPos.x + 1.0f) * 0.5f * myEngine::WinApp::kClientWidth;
    float screenY = (1.0f - ndcPos.y) * 0.5f * myEngine::WinApp::kClientHeight;
    return {screenX, screenY};
}

void GameplayHud::InitializePostProfileText()
{
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    myEngine::TextStyle style{};
    style.fontFamily = "Meiryo";
    style.fontSize = 18.0f;
    style.color = {0.75f, 0.95f, 1.0f, 1.0f};
    style.outlineColor = {0.0f, 0.0f, 0.0f, 0.88f};
    style.outlineThickness = 2.0f;
    style.padding = 5.0f;
    postProfileText_ = std::make_unique<myEngine::TextLabel>();
    postProfileText_->Initialize(myEngine::SpriteCommon::GetInstance(), "Post Profile  F8:hide  F9:mode", style);
    postProfileText_->SetPosition({16.0f, 46.0f});
#endif
}

void GameplayHud::InitializeGameTextNeon()
{
    auto* common = myEngine::Object3dCommon::GetInstance();
    gameTextNeonEffect_ = std::make_unique<NeonTextEffect>();
    gameTextNeonEffect_->Initialize(common->GetDxCommon(), common->GetSrvManager());
}

void GameplayHud::ShowCallout(const std::string& text, float duration)
{
    if (eventCalloutText_) {
        eventCalloutText_->SetText(text);
        auto style = eventCalloutText_->GetStyle();
        style.color =
            (text == "ダメージ" || text == "戦闘不能") ? myEngine::Vector4{1, 0.23f, 0.16f, 1} : myEngine::Vector4{0.68f, 1, 0.88f, 1};
        eventCalloutText_->SetStyle(style);
    }
    eventCalloutTimer_ = (std::max)(0.0f, duration);
}

void GameplayHud::UpdateCallout(float dt)
{
    eventCalloutTimer_ = (std::max)(0.0f, eventCalloutTimer_ - dt);
}

void GameplayHud::SetFlowBanner(const std::string& text)
{
    if (flowBannerText_) {
        flowBannerText_->SetText(text);
    }
}

void GameplayHud::ShowBloomCaption(const std::string& text)
{
    if (bloomViewText_) {
        bloomViewText_->SetText(text);
        bloomViewLabelTimer_ = 2.5f;
    }
}

void GameplayHud::UpdateBloomCaption(float dt)
{
    bloomViewLabelTimer_ = (std::max)(0.0f, bloomViewLabelTimer_ - dt);
}

} // namespace gameplay
