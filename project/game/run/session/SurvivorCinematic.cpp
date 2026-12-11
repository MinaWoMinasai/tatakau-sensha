#include "game/run/session/SurvivorCinematic.h"
#include "game/session/GameplaySystems.h"
#include "game/settings/UserSettings.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include <algorithm>
#include <array>
#include <cmath>

// 育つ戦車の試作の演出：宿敵の登場（止めて寄る）・宿敵の撃破（スローで寄る）・自機の撃破（寄る）。
// 宿敵との戦闘中は、ふだんの追従と同じカメラ。傾きは hud.cinematicTilt の倍率を掛ける（既定 0 で真上から）。

namespace gameplay {
namespace {
// 登場は止めて見せる秒数、撃破はスローの間の秒数（どちらも実時間）。
constexpr float kIntroSeconds = 2.6f;
constexpr float kDefeatSeconds = 2.4f;
// 撃破の演出で、追加の爆発を起こす時刻。
constexpr std::array<float, 3> kDefeatBurstSeconds{0.35f, 0.8f, 1.3f};
} // namespace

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
    mode_ = Mode::RivalIntro;
    time_ = 0.0f;
}

void SurvivorCinematic::StartRivalDefeat(const myEngine::Vector3& position)
{
    mode_ = Mode::RivalDefeat;
    time_ = 0.0f;
    bursts_ = 0;
    anchor_ = position;
}

SurvivorCinematic::Event SurvivorCinematic::Update(float dt, const Frame& frame, std::mt19937& random)
{
    const auto& player = *world_.resources.player_;
    const GameFlowState state = world_.combat.combatFlow_.GetState();
    // 自機が倒れたら、結果画面が出るまで自機へ寄る。結果画面では演出を終える。
    if (state == GameFlowState::GameOver && !frame.resultVisible && mode_ != Mode::PlayerDown) {
        mode_ = Mode::PlayerDown;
        time_ = 0.0f;
        anchor_ = player.GetWorldPosition();
    }
    if (frame.resultVisible || state == GameFlowState::StageClear) {
        mode_ = Mode::None;
    }
    time_ += dt;

    // 目標の値。演出が無ければ、追従カメラと同じく自機（部屋の枠で止める）を真上から見る。
    Shot target;
    target.focus = player.GetWorldPosition();
    const Event event = UpdateMode(frame, random, target);
    // 傾きは設定の倍率を掛ける（計画書 p12 の E2。平たい戦車では傾けると床と戦車がつぶれて見えるので、既定は 0 で真上から）。
    target.tilt *= frame.tiltScale;
    // 演出の無いときと戦闘中は、追従カメラと同じく部屋の枠の内側で止める（演出が終わったときに跳ばないように）。
    if (mode_ == Mode::None || mode_ == Mode::RivalFight) {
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
    return event;
}

SurvivorCinematic::Event SurvivorCinematic::UpdateMode(const Frame& frame, std::mt19937& random, Shot& shot)
{
    switch (mode_) {
    case Mode::RivalIntro:
        // 宿敵へ寄り、白く光った姿から赤に戻りながら現れるのを見せる（傾きは後で設定の倍率を掛ける）。
        if (world_.resources.enemy_) {
            shot.focus = world_.resources.enemy_->GetWorldPosition();
        }
        shot.distance = 0.55f;
        shot.tilt = 28.0f;
        shot.letterbox = 1.0f;
        if (time_ >= kIntroSeconds) {
            mode_ = Mode::RivalFight;
            time_ = 0.0f;
            return Event::FightStarted;
        }
        break;
    case Mode::RivalFight:
        if (!frame.rivalActive) {
            mode_ = Mode::None;
            break;
        }
        // 戦闘中は、ふだんの追従と同じく自機の中心を同じ距離で見る（視野を広げない。計画書 p12 の E2b）。
        // 傾きの設定（hud.cinematicTilt）を上げたときだけ、少し傾ける。
        shot.tilt = 14.0f;
        break;
    case Mode::RivalDefeat:
        // 倒れた位置へ寄り、スローの間に爆発を重ねる。終わったら片付けて出口を開く。
        shot.focus = anchor_;
        shot.distance = 0.6f;
        shot.tilt = 24.0f;
        shot.letterbox = 1.0f;
        FireDefeatBursts(random);
        if (time_ >= kDefeatSeconds) {
            mode_ = Mode::None;
            return Event::DefeatFinished;
        }
        break;
    case Mode::PlayerDown:
        shot.focus = anchor_;
        shot.distance = 0.5f;
        shot.tilt = 22.0f;
        shot.letterbox = 1.0f;
        break;
    case Mode::None:
        break;
    }
    return Event::None;
}

void SurvivorCinematic::FireDefeatBursts(std::mt19937& random)
{
    while (bursts_ < static_cast<int>(kDefeatBurstSeconds.size()) && time_ >= kDefeatBurstSeconds[static_cast<size_t>(bursts_)]) {
        std::uniform_real_distribution<float> offset(-2.5f, 2.5f);
        world_.combatEffects->TriggerDeathPostPulse(anchor_ + myEngine::Vector3{offset(random), offset(random), 0.0f},
                                                    1.1f + 0.2f * static_cast<float>(bursts_));
        world_.presentation.cameraShakeDuration_ = 0.3f;
        world_.presentation.cameraShakeTimer_ = world_.presentation.cameraShakeDuration_;
        world_.presentation.cameraShakePower_ = 0.5f;
        ++bursts_;
    }
}

bool SurvivorCinematic::IsCameraActive() const
{
    return shotReady_ && (mode_ != Mode::None || shot_.tilt > 0.2f || std::abs(shot_.distance - 1.0f) > 0.01f);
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
    return mode_ == Mode::RivalIntro ? (std::clamp)(time_ / kIntroSeconds, 0.0f, 1.0f) : -1.0f;
}

float SurvivorCinematic::RivalDefeatProgress() const
{
    return mode_ == Mode::RivalDefeat ? (std::clamp)(time_ / kDefeatSeconds, 0.0f, 1.0f) : -1.0f;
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
    myEngine::TextLabel* title = mode_ == Mode::RivalIntro    ? titleIntro_.get()
                                 : mode_ == Mode::RivalDefeat ? titleDefeat_.get()
                                                              : nullptr;
    if (title) {
        title->SetAlpha(shot_.letterbox);
        title->Draw();
    }
}

} // namespace gameplay
