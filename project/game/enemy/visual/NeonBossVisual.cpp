#include "NeonBossVisual.h"
#include "game/render/neon/NeonCharacterStyle.h"
#include "game/debug/NeonPreviewAnimations.h"
#include "RuntimeProfiler.h"
#include "StartupTrace.h"
#include "externals/nlohmann/json.hpp"
#include <fstream>
#include <limits>
#include <stdexcept>

namespace {
constexpr const char* kModelPath = "resources/models/neon_hologram/AvatarSample_B.glb";

// 元データのアルファ情報を1回だけ読む。BLENDは既存のプレビューの
// アルファ切り抜き近似を使い、別のマテリアルや描画経路は追加しない。
void ConfigureAlphaCutout(const myEngine::SkinnedModel& model, std::vector<myEngine::NeonSkinnedSubmeshParams>& surfaces)
{
    std::ifstream stream(kModelPath, std::ios::binary);
    uint32_t header[5]{};
    if (!stream.read(reinterpret_cast<char*>(header), sizeof(header)) || header[0] != 0x46546c67 || header[1] != 2 ||
        header[4] != 0x4e4f534a || header[3] > 8 * 1024 * 1024) {
        throw std::runtime_error("Neon boss GLB alpha metadata is invalid.");
    }
    std::string text(header[3], '\0');
    if (!stream.read(text.data(), static_cast<std::streamsize>(text.size()))) {
        throw std::runtime_error("Neon boss GLB metadata is truncated.");
    }
    const auto metadata = nlohmann::json::parse(text);
    for (size_t index = 0; index < surfaces.size(); ++index) {
        for (const auto& material : metadata.at("materials")) {
            if (material.value("name", "") != model.GetSubmesh(index).materialName) {
                continue;
            }
            const auto mode = material.value("alphaMode", "OPAQUE");
            surfaces[index].alphaCutoff = mode == "MASK" ? material.value("alphaCutoff", 0.5f) : mode == "BLEND" ? 0.03f : 0.0f;
            break;
        }
    }
}
} // namespace

NeonBossVisual::~NeonBossVisual()
{
    // シーンの破棄は、最後に送信したフレームの完了後に行われる。
    ReleaseResources();
}

void NeonBossVisual::Initialize(myEngine::Camera* camera, myEngine::DebugCamera* debugCamera)
{
    camera_ = camera;
    debugCamera_ = debugCamera;
}

void NeonBossVisual::ResetEncounter()
{
    ReleaseResources();
    state_.Reset();
    loadAttempted_ = encounterActive_ = false;
    lastAliveRadius_ = 2.0f;
    params_ = myEngine::NeonSkinnedParams{};
    status_.clear();
}

bool NeonBossVisual::EnsureResources()
{
    if (HasResources()) {
        return true;
    }
    if (loadAttempted_ || !camera_ || !debugCamera_) {
        return false;
    }
    loadAttempted_ = true;
    try {
        myEngine::StartupTrace::Scope scope("NeonBossVisual.Load");
        auto* common = myEngine::Object3dCommon::GetInstance();
        model_ = std::make_unique<myEngine::SkinnedModel>();
        model_->Initialize(common->GetDxCommon(), common->GetSrvManager(), kModelPath);
        std::string animationError;
        if (!model_->RegisterAnimations(neonpreview::CreateAnimations(model_->GetSkeleton()), &animationError)) {
            throw std::runtime_error("Neon boss animation registration failed: " + animationError);
        }

        float lowX = 0, highX = 0, lowY = 0, highY = 0, lowZ = 0, highZ = 0;
        if (!myEngine::ComputeNeonSkinnedProjectionBounds(*model_, {1, 0, 0}, lowX, highX) ||
            !myEngine::ComputeNeonSkinnedProjectionBounds(*model_, {0, 1, 0}, lowY, highY) ||
            !myEngine::ComputeNeonSkinnedProjectionBounds(*model_, {0, 0, 1}, lowZ, highZ)) {
            throw std::runtime_error("Neon boss has invalid skinned model bounds.");
        }
        modelCenter_ = {(lowX + highX) * 0.5f, (lowY + highY) * 0.5f, (lowZ + highZ) * 0.5f};
        modelHeight_ = (std::max)(0.01f, highY - lowY);

        std::vector<myEngine::NeonSkinnedSubmeshParams> surfaces(model_->GetSubmeshCount());
        ConfigureAlphaCutout(*model_, surfaces);
        myEngine::ApplyRecommendedNeonCharacterStyle(params_, model_.get(), surfaces);
        object_ = std::make_unique<myEngine::Object3d>();
        object_->Initialize();
        object_->SetCamera(camera_);
        object_->SetDebugCamera(debugCamera_);
        renderer_ = std::make_unique<myEngine::NeonSkinnedRenderer>();
        renderer_->Initialize(common->GetDxCommon(), common->GetSrvManager(), false);
        renderer_->SetSubmeshParams(surfaces);
        ++stats_.resourceCreates;
        status_ = "AvatarSample_B / Recommended Line Art / shared Preview_Idle + Preview_Attack";
        myEngine::StartupTrace::Count("neon_boss.resource_creates");
        return true;
    }
    catch (const std::exception& error) {
        status_ = error.what();
        ReleaseResources();
        return false;
    }
}

void NeonBossVisual::ReleaseResources()
{
    const bool hadResources = HasResources();
    // リソースを破棄する前に、インスタンス用の2つのSRVを解放する。キャッシュした
    // 埋め込みテクスチャはTextureManagerが所有し、以降の戦闘でも共有する。
    if (renderer_) {
        renderer_->ReleaseGpuResources();
    }
    if (model_) {
        model_->ReleaseGpuResources();
    }
    renderer_.reset();
    object_.reset();
    model_.reset();
    if (hadResources) {
        ++stats_.resourceReleases;
        myEngine::StartupTrace::Count("neon_boss.resource_releases");
    }
}

void NeonBossVisual::UpdatePlacement(const NeonBossVisualInput& input)
{
    if (!myEngine::IsFiniteNeonPosition(input.position)) {
        return;
    }
    const float radius = std::isfinite(input.radius) ? (std::clamp)(input.radius, 0.5f, 10.0f) : 2.0f;
    const float scale = radius * 2.2f / modelHeight_;
    const float aim = std::isfinite(input.aimAngleRadians) ? input.aimAngleRadians : 0.0f;
    // ゲームはXY平面を使い、負のZ方向から見る。実際のモデルの境界を
    // 正となるコライダーの上に中央揃えし、頭を照準方向へ向け、
    // 既存のカメラで立体感が出るよう見た目だけを前傾させる。
    const auto centered = myEngine::MakeTranslateMatrix({-modelCenter_.x, -modelCenter_.y, -modelCenter_.z});
    if (upright_) {
        // 立ち姿に見せる置き方：照準の向きに頭を回さず、頭を常に画面の上（+Y）へ向けてカメラに顔を向ける。
        // 真上からのカメラでは、照準へ頭を向けると横向きに寝て見えるため。
        const float tall = scale * uprightHeightScale_;
        const auto placed = myEngine::MakeAffineMatrix(myEngine::Vector3{tall, tall, tall}, myEngine::Vector3{0.35f, 0.0f, 0.0f},
                                                       myEngine::Vector3{input.position.x, input.position.y, input.position.z - 0.45f});
        world_ = myEngine::Multiply(centered, placed);
        return;
    }
    const auto placed =
        myEngine::MakeAffineMatrix(myEngine::Vector3{scale, scale, scale}, myEngine::Vector3{0.35f, 0.0f, aim - myEngine::kPi * 0.5f},
                                   myEngine::Vector3{input.position.x, input.position.y, input.position.z - 0.45f});
    world_ = myEngine::Multiply(centered, placed);
}

myEngine::Matrix4x4 NeonBossVisual::GetCameraWorld() const
{
    return myEngine::Object3dCommon::GetInstance()->GetIsDebugCamera() ? myEngine::Inverse(debugCamera_->GetViewMatrix())
                                                                       : camera_->GetWorldMatrix();
}

myEngine::Vector3 NeonBossVisual::GetCameraPosition() const
{
    return myEngine::Object3dCommon::GetInstance()->GetIsDebugCamera() ? debugCamera_->GetEyePosition() : camera_->GetTranslate();
}

void NeonBossVisual::StartDeath()
{
    model_->SetAnimationPlaying(false); // 死亡用のクリップが無いので、現在のスキンポーズをそのまま保つ。
    auto dissolve = params_.dissolve;
    std::string error;
    if (!myEngine::MakeNeonDissolveDirection(world_, GetCameraWorld(), myEngine::NeonDissolveDirection::UpperLeftToLowerRight,
                                             dissolve.direction, &error) ||
        !myEngine::ComputeNeonSkinnedProjectionBounds(*model_, dissolve.direction, dissolve.scanMin, dissolve.scanMax)) {
        // デバッグカメラが不正でも、モデル軸に沿った有限のスキャンなら結果は決定的なまま。
        dissolve.direction = {1, 0, 0};
        if (!myEngine::ComputeNeonSkinnedProjectionBounds(*model_, dissolve.direction, dissolve.scanMin, dissolve.scanMax)) {
            status_ = "Neon boss dissolve bounds invalid; death will hide and release the visual at its terminal time.";
            dissolve.enabled = 0;
            params_.dissolve = dissolve;
            return;
        }
    }
    dissolve.enabled = 1;
    dissolve.progress = 0.0f;
    dissolve.edgeColor = params_.emissiveColor;
    params_.dissolve = myEngine::SanitizeNeonDissolveParams(dissolve);
    myEngine::StartupTrace::Count("neon_boss.deaths");
}

void NeonBossVisual::UpdateAnimation(float deltaTime)
{
    const auto& mapping = state_.GetMapping();
    if (state_.DidAnimationChange()) {
        const char* name = mapping.motion == NeonBossMotion::Attack ? "Preview_Attack" : "Preview_Idle";
        // 別のクリップに入るときは、エンジンの既存のポーズブレンドをちょうど1回使う。
        // ゲームプレイの入力が続いても、このアニメーションが毎フレームリセットされることはない。
        if (model_->TransitionToAnimation(name, 0.2f)) {
            ++stats_.animationSelections;
        }
    }
    if (state_.DidActionChange()) {
        model_->SetAnimationLoop(mapping.loop);
        model_->SetAnimationPlaybackSpeed(mapping.speed);
        model_->SetAnimationPlaying(true);
        const float entryPose = NeonBossEntryPoseTime(state_.GetAction(), true, model_->GetCurrentAnimationTime());
        if (entryPose >= 0.0f) {
            model_->SeekCurrentAnimation(entryPose);
            model_->SetAnimationPlaying(false);
        }
    }
    model_->Update(std::isfinite(deltaTime) && deltaTime > 0 ? deltaTime : 0.0f);
    if (state_.GetAction() == NeonBossAction::Telegraph && model_->GetCurrentAnimationTime() >= 0.50f) {
        model_->SetAnimationPlaying(false); // 既存のAttackの引き絞りポーズ。Attackはここから再開する。
    }
    ++stats_.modelUpdates;
}

void NeonBossVisual::Update(const NeonBossVisualInput& input, float deltaTime)
{
    encounterActive_ = input.encounterActive;
    state_.Update(input.encounterActive, input.alive, input.hp, input.maxHp, input.action, deltaTime);
    if (state_.GetLife() == NeonBossVisualLife::Dormant || state_.GetLife() == NeonBossVisualLife::Finished) {
        if (state_.ShouldReleaseResources()) {
            ReleaseResources();
        }
        return;
    }
    const bool hadResources = HasResources();
    if (!EnsureResources()) {
        return;
    }
    if (!hadResources) {
        UpdatePlacement(input);
    }
    renderer_->BeginFrame();
    if (state_.GetLife() == NeonBossVisualLife::Alive && input.encounterActive) {
        if (std::isfinite(input.radius) && input.radius > 0.0f) {
            lastAliveRadius_ = input.radius;
        }
        UpdatePlacement(input);
        UpdateAnimation(deltaTime);
        const float danger = 1.0f - state_.GetHpRatio();
        const float damage = std::isfinite(input.damageFeedback) ? (std::clamp)(input.damageFeedback, 0.0f, 1.0f) : 0;
        // HP、フェーズ、ダメージで変わるのは局所的なマテリアルだけ。通常のシーンBloomと
        // 元になるEnemyのHP、フェーズ、タイミングが正のまま。
        params_.emissiveColor = {1.0f, 0.025f + danger * 0.18f + (input.phaseTwo ? 0.06f : 0.0f), 0.35f * (1.0f - danger * 0.7f)};
        params_.bodyColor = {0.018f + damage * 0.10f, 0.0025f + damage * 0.015f, 0.012f, 1.0f};
    } else if (state_.DidDeathStart()) {
        // 致死の衝突はこのフレームの移動後に起こりうる。その最終的な正しい位置と照準を使い、
        // Dieで衝突半径が0になった後も生存時のスケールを保つ。
        // そのうえで初めて、消滅演出のためにWorldを固定する。
        auto deathInput = input;
        deathInput.radius = lastAliveRadius_;
        UpdatePlacement(deathInput);
        StartDeath();
    }
    params_.dissolve.progress = state_.GetDissolveProgress();
    object_->UpdateWithWorldMatrix(world_);
    renderer_->SetParams(params_);
}

bool NeonBossVisual::IsVisible() const
{
    return enabled_ && HasResources() &&
           (state_.GetLife() == NeonBossVisualLife::Dying || (state_.GetLife() == NeonBossVisualLife::Alive && encounterActive_));
}

void NeonBossVisual::Draw()
{
    if (!IsVisible()) {
        return;
    }
    myEngine::RuntimeProfiler::GpuScope scope("Neon Boss");
    renderer_->Draw(*model_, object_->GetTransformationAddress(), GetCameraPosition());
    myEngine::Object3dCommon::GetInstance()->PreDraw(myEngine::BlendMode::Normal);
    ++stats_.draws;
}

std::string NeonBossVisual::GetAnimationName() const
{
    return model_ ? model_->GetAnimation().name : "Released";
}

float NeonBossVisual::GetAnimationTime() const
{
    return model_ ? model_->GetCurrentAnimationTime() : 0.0f;
}
