#include "game/run/session/SurvivorTutorial.h"
#include "game/session/GameplaySystems.h"
#include "game/settings/UserSettings.h"
#include <algorithm>
#include <array>
#include <cmath>

// はじめての説明。文を読ませず、動く → 狙う → 拾う → えらぶ → Q を、実際にやると進む。
// 途中で倒れない・時間は進まない。終わったら、そのまま本番が始まる。絵は管の線で、自機の上に出す。
// 段ごとの動きと絵は SurvivorTutorialSteps.cpp。ここは、今の段を動かす・飛ばす・共通の絵を出すところ。

namespace gameplay {

namespace {
constexpr float kSkipSeconds = 0.9f;
// 説明の後に、ゲームの目的を出す秒数。
constexpr float kGoalSeconds = 2.6f;
const myEngine::Vector4 kGrey{0.588f, 0.627f, 0.667f, 1.0f};
const myEngine::Vector4 kPlate{0.031f, 0.031f, 0.047f, 0.96f};

/// @brief 説明の1行を、真ん中の暗い板の上に積む。
void GuideLine(NeonMenuKit& kit, const std::string& text, float y, float size, float alpha)
{
    // 背景から読めるよう、文字の後ろに暗い板を敷く。
    const float width = kit.MeasureText(text, size);
    const myEngine::Vector4 plate{kPlate.x, kPlate.y, kPlate.z, kPlate.w * 0.85f * alpha};
    kit.Rect(640.0f - width * 0.5f - 22.0f, y - size * 0.95f, width + 44.0f, size * 1.9f, plate);
    kit.Text(text, size, 640.0f, y, 0.5f, myEngine::WithAlpha(menucolor::kWhite, alpha));
}
} // namespace

SurvivorTutorial::SurvivorTutorial(GameWorld& world, SurvivorTutorialHost& host) : world_(world), host_(host), scene_{world, host, kit_} {}

SurvivorTutorial::~SurvivorTutorial() = default;

void SurvivorTutorial::Start()
{
    kit_.Initialize(900);
    scene_.time = 0.0f;
    skip_ = 0.0f;
    noDamageBefore_ = world_.resources.player_->GetVitality().IsDebugNoDamage();
    world_.resources.player_->GetVitality().SetDebugNoDamage(true);
    step_ = MakeFirstTutorialStep();
    step_->Enter(scene_);
}

void SurvivorTutorial::End()
{
    step_.reset();
    // そのまま本番へ（レベルと選んだ強化は残る）。
    host_.StartMainRun();
    world_.resources.player_->GetVitality().SetDebugNoDamage(noDamageBefore_);
    usersettings::Get().tutorialDone = true;
    usersettings::Save();
    goalTimer_ = kGoalSeconds;
}

void SurvivorTutorial::UpdateGoal(float dt)
{
    if (goalTimer_ > 0.0f) {
        goalTimer_ = (std::max)(0.0f, goalTimer_ - dt);
    }
}

void SurvivorTutorial::Update(float dt)
{
    if (!step_) {
        return;
    }
    auto& input = *world_.resources.input_;
    scene_.time += dt;
    // ながおしで飛ばす（Esc／Start）。
    const bool held = (input.GetKey()[DIK_ESCAPE] & 0x80) != 0 || input.IsGamepadButtonPress(XINPUT_GAMEPAD_START);
    skip_ = held ? skip_ + dt : 0.0f;
    if (skip_ >= kSkipSeconds) {
        world_.resources.enemyManager_->ClearRunActors();
        End();
        return;
    }
    if (!step_->AllowsUltimate()) {
        host_.SetTutorialUltimate(false);
    }
    SurvivorTutorialChange change = step_->Update(scene_, dt);
    if (change.kind == SurvivorTutorialChange::Kind::Stay) {
        return;
    }
    host_.PlayTutorialSound("ui_drop");
    if (change.kind == SurvivorTutorialChange::Kind::Finish) {
        End();
        return;
    }
    step_ = std::move(change.next);
    step_->Enter(scene_);
}

bool SurvivorTutorial::FindGoal(myEngine::Vector3& at)
{
    return step_ && step_->FindGoal(scene_, at);
}

void SurvivorTutorial::QueueGuide()
{
    kit_.Begin();
    // 説明の後：本番の始めに、ゲームの目的を出す（計画書 p12 の T1）。
    if (!IsActive()) {
        if (goalTimer_ > 0.0f) {
            const float alpha = (std::min)(1.0f, (std::min)(goalTimer_, kGoalSeconds - goalTimer_) / 0.3f);
            GuideLine(kit_, "4分生き延びて、出てくるボスを倒そう", 200.0f, 30.0f, alpha);
        }
        kit_.End();
        return;
    }
    SurvivorTutorialFrame frame;
    const myEngine::Vector3 player = world_.resources.player_->GetWorldPosition();
    frame.self = world_.gameplayHud->WorldToScreen(player);
    frame.unit = world_.gameplayHud->WorldToScreen(player + myEngine::Vector3{1.0f, 0.0f, 0.0f}).x - frame.self.x;
    frame.pulse = 0.5f + 0.5f * std::sin(scene_.time * 5.0f);
    frame.pad = world_.resources.input_->IsGamepadActive();
    QueueProgress(frame);
    step_->Queue(scene_, frame);
    QueueSkip(frame);
    kit_.End();
}

void SurvivorTutorial::DrawGuide()
{
    kit_.Draw();
}

void SurvivorTutorial::QueueProgress(const SurvivorTutorialFrame& frame)
{
    // 上の5本の管：進み具合。
    const int step = step_->GetIndex();
    for (int i = 0; i < kSurvivorTutorialStepCount; ++i) {
        const float cx = 640.0f + (static_cast<float>(i) - 2.0f) * 51.2f;
        const bool on = i < step, current = i == step;
        const float blink = current ? 0.35f + 0.65f * std::sin(scene_.time * 5.0f) * std::sin(scene_.time * 5.0f) : 1.0f;
        const myEngine::Vector4 dim{0.235f, 0.259f, 0.306f, 1.0f};
        auto core = on || current ? menucolor::Core(menucolor::kGreen) : dim;
        if (current) {
            core = {core.x * blink, core.y * blink, core.z * blink, 1.0f};
        }
        kit_.Tube({cx - 16.0f, 43.5f}, {cx + 16.0f, 43.5f}, 3.2f, core, menucolor::kGreen, on ? 0.5f : current ? blink : 0.0f, 16.0f);
    }
    // 管の下：今の段の見出し（何をするか・なぜするか）。
    GuideLine(kit_, step_->GetTitle(frame.pad), 86.0f, 26.0f, 1.0f);
}

void SurvivorTutorial::QueueSkip(const SurvivorTutorialFrame& frame)
{
    const bool pad = frame.pad;
    // 右下：ながおしで飛ばす。
    const myEngine::Vector4 key{0.875f, 0.902f, 0.910f, 1.0f};
    const std::string text = "ながおしで飛ばす";
    const float textWidth = kit_.MeasureText(text, 17.0f);
    const float right = 1241.0f, keyX = right - textWidth - (pad ? 62.0f : 52.0f);
    const float keyWidth = kit_.Key(pad ? "Start" : "Esc", keyX, 669.0f, pad, key, pad ? 0.9f : 1.0f);
    kit_.Text(text, 17.0f, right, 669.0f, 1.0f, menucolor::kDim);
    if (skip_ > 0.02f) {
        kit_.Ring({keyX + keyWidth * 0.5f, 669.0f}, keyWidth * 0.5f + 9.0f, 3.0f, menucolor::Core(menucolor::kGreen), menucolor::kGreen, 0.8f, 14.0f, 0.0f,
                       (std::min)(1.0f, skip_ / kSkipSeconds));
    }
}

void SurvivorTutorial::QueueCardHints(NeonMenuKit& kit, float dt)
{
    scene_.time += dt;
    // 初めての強化の画面に、キーの絵と見出しを添える（見出しは、強化の画面に隠れないよう、こちらにも出す）。
    kit.Begin();
    GuideLine(kit, step_->GetTitle(false), 52.0f, 24.0f, 1.0f);
    const bool pad = world_.resources.input_->IsGamepadActive();
    const myEngine::Vector4 key{0.875f, 0.902f, 0.910f, 1.0f};
    const float pulse = 0.5f + 0.5f * std::sin(scene_.time * 5.0f);
    const float y = 650.0f;
    float x = 660.0f;
    if (pad) {
        x += kit.Key("L", x, y, true, key, 1.2f) + 10.0f;
        x += kit.Text("えらぶ", 19.0f, x, y, 0.0f, menucolor::kInk) + 26.0f;
        const float at = x;
        x += kit.Key("A", x, y, true, key, 1.2f) + 10.0f;
        kit.Ring({at + 15.0f, y}, 20.0f, 2.4f, menucolor::Core(menucolor::kGreen), menucolor::kGreen, 0.3f + 0.7f * pulse, 14.0f);
        kit.Text("きめる", 19.0f, x + 8.0f, y, 0.0f, menucolor::kInk);
    } else {
        const float at = x;
        for (const char* name : {"1", "2", "3"}) {
            x += kit.Key(name, x, y, false, key, 1.2f) + 8.0f;
        }
        kit.Tube({at + 4.0f, y + 24.0f}, {x - 12.0f, y + 24.0f}, 3.0f, menucolor::Core(menucolor::kGreen), menucolor::kGreen, 0.3f + 0.7f * pulse, 14.0f);
        // マウスの絵（左ボタン）。
        const float mx = x + 28.0f, r = 12.0f;
        const auto core = menucolor::Core(kGrey, 0.6f);
        kit.Ring({mx, y - 8.0f}, r, 2.0f, core, kGrey, 0.0f, 0.0f, 0.75f, 1.25f);
        kit.Ring({mx, y + 8.0f}, r, 2.0f, core, kGrey, 0.0f, 0.0f, 0.25f, 0.75f);
        kit.Tube({mx - r, y - 8.0f}, {mx - r, y + 8.0f}, 2.0f, core, kGrey, 0.0f, 0.0f);
        kit.Tube({mx + r, y - 8.0f}, {mx + r, y + 8.0f}, 2.0f, core, kGrey, 0.0f, 0.0f);
        kit.Tube({mx - 5.0f, y - 12.0f}, {mx - 5.0f, y - 4.0f}, 4.0f, menucolor::Core(menucolor::kGreen), menucolor::kGreen, 0.3f + 0.7f * pulse, 12.0f);
    }
    kit.End();
}

} // namespace gameplay
