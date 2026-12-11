#include "game/run/session/SurvivorCinematic.h"
#include "game/run/session/SurvivorCinematicPhases.h"
#include "game/session/GameplaySystems.h"
#include "game/settings/UserSettings.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include <algorithm>
#include <cmath>

// 育つ戦車の試作の演出：宿敵の登場（止めて寄る）・宿敵の撃破（スローで寄る）・自機の撃破（寄る）。
// 宿敵との戦闘中は、ふだんの追従と同じカメラ。傾きは hud.cinematicTilt の倍率を掛ける（既定 0 で真上から）。

namespace gameplay {
SurvivorCinematic::SurvivorCinematic(GameWorld& world) : world_(world), phase_(MakeIdlePhase()) {}

SurvivorCinematic::~SurvivorCinematic() = default;

SurvivorCinematic::Mode SurvivorCinematic::GetMode() const
{
    return phase_->GetMode();
}

void SurvivorCinematic::ChangePhase(std::unique_ptr<SurvivorCinematicPhase> phase)
{
    phase_ = std::move(phase);
    time_ = 0.0f;
}

void SurvivorCinematic::CreateUi()
{
    auto bar = [] {
        auto sprite = std::make_unique<myEngine::Sprite>();
        sprite->Initialize(myEngine::SpriteCommon::GetInstance(), "resources/white512x512.png");
        sprite->SetPosition({0.0f, 0.0f});
        sprite->SetSize({0.0f, 0.0f});
        sprite->SetColor({0.0f, 0.0f, 0.0f, 0.92f});
        sprite->Update();
        return sprite;
    };
    barTop_ = bar();
    barBottom_ = bar();
    // 題字は文字ごとに1つ作り、遊んでいる間は文字を変えない。
    myEngine::TextStyle style{};
    style.fontFamily = "Meiryo";
    style.fontSize = 40;
    style.color = {1.0f, 0.55f, 0.45f, 1.0f};
    style.outlineThickness = 0;
    style.padding = 4;
    auto title = [&](const char* text) {
        auto label = std::make_unique<myEngine::TextLabel>();
        label->Initialize(myEngine::SpriteCommon::GetInstance(), text, style);
        label->SetAnchorPoint({0.5f, 0.5f});
        label->SetPosition({static_cast<float>(myEngine::WinApp::kClientWidth) * 0.5f, static_cast<float>(myEngine::WinApp::kClientHeight) - 43.0f});
        return label;
    };
    titleIntro_ = title("宿敵　出現");
    titleDefeat_ = title("宿敵　撃破");
}

void SurvivorCinematic::StartRivalIntro()
{
    ChangePhase(MakeRivalIntroPhase());
}

void SurvivorCinematic::StartRivalDefeat(const myEngine::Vector3& position)
{
    ChangePhase(MakeRivalDefeatPhase());
    anchor_ = position;
}

SurvivorCinematic::Event SurvivorCinematic::Update(float dt, const Frame& frame, std::mt19937& random)
{
    const auto& player = *world_.resources.player_;
    const GameFlowState state = world_.combat.combatFlow_.GetState();
    // 自機が倒れたら、結果画面が出るまで自機へ寄る。結果画面では演出を終える。
    if (state == GameFlowState::GameOver && !frame.resultVisible && GetMode() != Mode::PlayerDown) {
        ChangePhase(MakePlayerDownPhase());
        anchor_ = player.GetWorldPosition();
    }
    if ((frame.resultVisible || state == GameFlowState::StageClear) && GetMode() != Mode::None) {
        ChangePhase(MakeIdlePhase());
    }
    time_ += dt;

    // 目標の値。演出が無ければ、追従カメラと同じく自機（部屋の枠で止める）を真上から見る。
    Shot target;
    target.focus = player.GetWorldPosition();
    SurvivorCinematicScene scene{world_, frame, random, time_, anchor_};
    SurvivorCinematicPhase::Result result = phase_->Update(scene, target);
    if (result.next) {
        ChangePhase(std::move(result.next));
    }
    // 傾きは設定の倍率を掛ける（計画書 p12 の E2。平たい戦車では傾けると床と戦車がつぶれて見えるので、既定は 0 で真上から）。
    target.tilt *= frame.tiltScale;
    // 演出の無いときと戦闘中は、追従カメラと同じく部屋の枠の内側で止める（演出が終わったときに跳ばないように）。
    if (phase_->StaysInsideRoom()) {
        float minX = 0, minY = 0, maxX = 0, maxY = 0;
        if (arenacamera::ArenaBounds(world_.resources.stage_->GetBlocks(), minX, minY, maxX, maxY)) {
            const float half = arenacamera::HalfViewHeight() * target.distance;
            target.focus.x = arenacamera::ClampFocus(target.focus.x, minX, maxX, half * arenacamera::kAspect);
            target.focus.y = arenacamera::ClampFocus(target.focus.y, minY, maxY, half);
        }
    }

    // なめらかに寄せる（約0.25秒で目標の6割）。最初は今の目標から始める。
    if (!shotReady_) {
        shot_.focus = target.focus;
        shotReady_ = true;
    }
    const float follow = 1.0f - std::exp(-dt * 4.0f);
    shot_.focus = shot_.focus + (target.focus - shot_.focus) * follow;
    shot_.distance += (target.distance - shot_.distance) * follow;
    shot_.tilt += (target.tilt - shot_.tilt) * follow;
    shot_.letterbox += (target.letterbox - shot_.letterbox) * (1.0f - std::exp(-dt * 6.0f));
    return result.event;
}

bool SurvivorCinematic::IsCameraActive() const
{
    return shotReady_ && (GetMode() != Mode::None || shot_.tilt > 0.2f || std::abs(shot_.distance - 1.0f) > 0.01f);
}

void SurvivorCinematic::ApplyCamera()
{
    auto& camera = *world_.resources.camera;
    auto& player = *world_.resources.player_;
    if (!IsCameraActive()) {
        if (cameraTilted_) {
            camera.SetRotate(cameraBaseRotation_);
            player.SetNeonDepthAimEnabled(false);
            cameraTilted_ = false;
        }
        return;
    }
    if (!cameraTilted_) {
        cameraBaseRotation_ = camera.GetRotate();
        cameraTilted_ = true;
    }
    // 床の注視点を画面の中央に置いたまま、手前へ傾けて引く（開発用のステージの傾きと同じ置き方）。
    const float distance = arenacamera::Distance() * shot_.distance;
    const float angle = shot_.tilt * 3.14159265f / 180.0f;
    myEngine::Vector3 eye{shot_.focus.x, shot_.focus.y + std::sin(angle) * distance, -std::cos(angle) * distance};
    // 画面の揺れ（残り時間は追従カメラの処理が減らしている）。
    const auto& presentation = world_.presentation;
    if (presentation.cameraShakeTimer_ > 0.0f && presentation.cameraShakeDuration_ > 0.0f) {
        const float t = (std::clamp)(presentation.cameraShakeTimer_ / presentation.cameraShakeDuration_, 0.0f, 1.0f);
        const float power = presentation.cameraShakePower_ * t * t * usersettings::ShakeScale();
        eye.x += myEngine::Rand(-power, power);
        eye.y += myEngine::Rand(-power, power);
    }
    myEngine::Vector3 rotation = cameraBaseRotation_;
    rotation.x = cameraBaseRotation_.x + angle;
    camera.SetTranslate(eye);
    camera.SetRotate(rotation);
    // 傾いたカメラでは、照準を床の平面とのレイで求める。
    player.SetNeonDepthAimEnabled(true);
}

float SurvivorCinematic::RivalIntroProgress() const
{
    return GetMode() == Mode::RivalIntro ? phase_->GetProgress(time_) : -1.0f;
}

float SurvivorCinematic::RivalDefeatProgress() const
{
    return GetMode() == Mode::RivalDefeat ? phase_->GetProgress(time_) : -1.0f;
}

void SurvivorCinematic::Draw()
{
    if (shot_.letterbox < 0.01f || !barTop_ || !barBottom_ || !titleIntro_ || !titleDefeat_) {
        return;
    }
    const float width = static_cast<float>(myEngine::WinApp::kClientWidth);
    const float height = static_cast<float>(myEngine::WinApp::kClientHeight);
    const float bar = 86.0f * shot_.letterbox;
    myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::kNormal);
    barTop_->SetPosition({0.0f, 0.0f});
    barTop_->SetSize({width, bar});
    barTop_->Update();
    barBottom_->SetPosition({0.0f, height - bar});
    barBottom_->SetSize({width, bar});
    barBottom_->Update();
    barTop_->Draw();
    barBottom_->Draw();
    // 題字は文字を変えずに2つ持つ。描画の途中で SetText すると文字の画像を作り直し、GPU が使用中の画像を解放して落ちるため。
    myEngine::TextLabel* title = GetMode() == Mode::RivalIntro    ? titleIntro_.get()
                                 : GetMode() == Mode::RivalDefeat ? titleDefeat_.get()
                                                              : nullptr;
    if (title) {
        title->SetAlpha(shot_.letterbox);
        title->Draw();
    }
}

} // namespace gameplay
