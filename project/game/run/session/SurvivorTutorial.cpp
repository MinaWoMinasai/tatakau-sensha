#include "game/run/session/SurvivorTutorial.h"
#include "game/run/session/SurvivorPickups.h"
#include "game/session/GameplaySystems.h"
#include "game/settings/UserSettings.h"
#include <algorithm>
#include <array>
#include <cmath>

// はじめての説明（計画書 p11 の R3）。文を読ませず、動く → 狙う → 拾う → えらぶ → Q を、実際にやると進む。
// 途中で倒れない・時間は進まない。終わったら、そのまま本番が始まる。絵は管の線で、自機の上に出す。

namespace gameplay {

namespace {
constexpr float kUnit = 34.0f; // 絵の大きさ（論理座標）。
// 操作の絵を、自機の中心からどれだけ上に出すか。
constexpr float kGuideLift = 3.3f * kUnit;
constexpr float kPi = 3.14159265f;
constexpr float kSkipSeconds = 0.9f;
// 説明の後に、ゲームの目的を出す秒数。
constexpr float kGoalSeconds = 2.6f;
// 1段目で通る2つの輪（始めの自機からの位置）。
constexpr std::array<std::array<float, 2>, 2> kMarks{{{7.5f, 2.5f}, {-5.5f, -3.5f}}};
// 2段目の止まった四角（段が始まったときの自機からの位置）。
constexpr std::array<std::array<float, 2>, 3> kTargets{{{9.0f, 3.0f}, {-8.0f, 4.5f}, {3.0f, -6.5f}}};
const myEngine::Vector4 kGrey{0.588f, 0.627f, 0.667f, 1.0f};
const myEngine::Vector4 kPlate{0.031f, 0.031f, 0.047f, 0.96f};

/// @brief キーやボタンの絵。押している間は光る。
void Cap(NeonMenuKit& kit, float x, float y, float size, const std::string& label, bool lit, bool round)
{
    const auto color = lit ? menucolor::kGreen : kGrey;
    const auto core = menucolor::Core(color, lit ? 0.86f : 0.5f);
    const float glow = lit ? 1.0f : 0.25f, line = 2.0f, h = size * 0.5f;
    if (round) {
        kit.Tube({x - 0.1f, y}, {x + 0.1f, y}, size * 1.1f, kPlate, kPlate, 0.0f, 0.0f);
        kit.Ring({x, y}, size * 0.55f, line, core, color, glow, 14.0f);
    } else {
        kit.Rect(x - h, y - h, size, size, kPlate);
        kit.Tube({x - h, y - h}, {x + h, y - h}, line, core, color, glow, 14.0f);
        kit.Tube({x - h, y + h}, {x + h, y + h}, line, core, color, glow, 14.0f);
        kit.Tube({x - h, y - h}, {x - h, y + h}, line, core, color, glow, 14.0f);
        kit.Tube({x + h, y - h}, {x + h, y + h}, line, core, color, glow, 14.0f);
    }
    kit.Text(label, size * 0.55f, x, y, 0.5f, lit ? menucolor::kWhite : myEngine::Vector4{0.784f, 0.816f, 0.831f, 1.0f}, true);
}

/// @brief スティックの絵（輪の中で、倒した向きへ丸が動く）。倒していなければ、ゆっくり回して見せる。
void Stick(NeonMenuKit& kit, float x, float y, const std::string& label, float sx, float sy, bool used, float time)
{
    kit.Ring({x, y}, kUnit, 2.0f, menucolor::Core(kGrey, 0.5f), kGrey, 0.25f, 12.0f);
    const float dx = used ? sx * 0.5f : std::cos(time * 2.0f) * 0.35f, dy = used ? -sy * 0.5f : std::sin(time * 2.0f) * 0.35f;
    Cap(kit, x + dx * kUnit, y + dy * kUnit, kUnit * 1.1f, label, used, true);
}

/// @brief 向きの矢印。
void Arrow(NeonMenuKit& kit, float x, float y, float angle, const myEngine::Vector4& color)
{
    const float c = std::cos(angle), s = std::sin(angle);
    auto at = [&](float u, float v) {
        return myEngine::Vector2{x + (u * c - v * s) * kUnit, y + (u * s + v * c) * kUnit};
    };
    kit.Tube(at(-0.5f, -0.45f), at(0.35f, 0.0f), 3.0f, menucolor::Core(color), color, 0.9f, 16.0f);
    kit.Tube(at(0.35f, 0.0f), at(-0.5f, 0.45f), 3.0f, menucolor::Core(color), color, 0.9f, 16.0f);
}

/// @brief 画面の外にある物の向きを、画面の端に出す。
void EdgeArrow(NeonMenuKit& kit, const myEngine::Vector2& self, const myEngine::Vector2& target, const myEngine::Vector4& color)
{
    constexpr float kMarginX = 70.0f, kMarginY = 64.0f;
    const float dx = target.x - self.x, dy = target.y - self.y;
    if (target.x > kMarginX && target.x < 1280.0f - kMarginX && target.y > kMarginY && target.y < 720.0f - kMarginY) {
        return;
    }
    const float roomX = dx > 0.0f ? 1280.0f - kMarginX - self.x : self.x - kMarginX;
    const float roomY = dy > 0.0f ? 720.0f - kMarginY - self.y : self.y - kMarginY;
    const float k = (std::min)(roomX / (std::max)(0.01f, std::abs(dx)), roomY / (std::max)(0.01f, std::abs(dy)));
    Arrow(kit, self.x + dx * k, self.y + dy * k, std::atan2(dy, dx), color);
}

/// @brief 説明の1行を、真ん中の暗い板の上に積む。
void GuideLine(NeonMenuKit& kit, const std::string& text, float y, float size, float alpha)
{
    // 背景から読めるよう、文字の後ろに暗い板を敷く。
    const float width = kit.MeasureText(text, size);
    const myEngine::Vector4 plate{kPlate.x, kPlate.y, kPlate.z, kPlate.w * 0.85f * alpha};
    kit.Rect(640.0f - width * 0.5f - 22.0f, y - size * 0.95f, width + 44.0f, size * 1.9f, plate);
    kit.Text(text, size, 640.0f, y, 0.5f, menucolor::Alpha(menucolor::kWhite, alpha));
}
} // namespace

void SurvivorTutorial::Start()
{
    kit_.Initialize(900);
    step_ = kMove;
    stage_ = 0;
    time_ = 0.0f;
    skip_ = 0.0f;
    origin_ = world_.resources.player_->GetWorldPosition();
    noDamageBefore_ = world_.presentation.debugPlayerNoDamage_;
    world_.presentation.debugPlayerNoDamage_ = true;
}

void SurvivorTutorial::NextStep()
{
    ++step_;
    stage_ = 0;
    const myEngine::Vector3 self = world_.resources.player_->GetWorldPosition();
    origin_ = self;
    host_.PlayTutorialSound("ui_drop");
    switch (step_) {
    case kAim: {
        const int hp = (std::max)(2, static_cast<int>(world_.resources.player_->GetStats().bulletDamage * 2.0f));
        for (const auto& [x, y] : kTargets) {
            host_.SpawnTutorialEnemy(0, self + myEngine::Vector3{x, y, 0.0f}, 0.0f, hp);
        }
        break;
    }
    case kCollect:
        // 倒した四角の場所に、欠片を1つずつ。
        host_.DropTutorialShards(drops_);
        break;
    case kChoose:
        host_.StartTutorialLevelUp();
        break;
    case kUltimate:
        host_.SetTutorialUltimate(true);
        for (int i = 0; i < 10; ++i) {
            const float angle = static_cast<float>(i) * 2.0f * kPi / 10.0f;
            host_.SpawnTutorialEnemy(static_cast<size_t>(i % 3), self + myEngine::Vector3{std::cos(angle) * 12.0f, std::sin(angle) * 8.5f, 0.0f}, 0.4f, 1);
        }
        break;
    default:
        End();
        break;
    }
}

void SurvivorTutorial::End()
{
    step_ = -1;
    // そのまま本番へ（レベルと選んだ強化は残る）。
    host_.StartMainRun();
    world_.presentation.debugPlayerNoDamage_ = noDamageBefore_;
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
    auto& input = *world_.resources.input_;
    time_ += dt;
    const myEngine::Vector3 self = world_.resources.player_->GetWorldPosition();
    // ながおしで飛ばす（Esc／Start）。
    const bool held = (input.GetKey()[DIK_ESCAPE] & 0x80) != 0 || input.IsGamepadButtonPress(XINPUT_GAMEPAD_START);
    skip_ = held ? skip_ + dt : 0.0f;
    if (skip_ >= kSkipSeconds) {
        world_.resources.enemyManager_->ClearRunActors();
        End();
        return;
    }
    if (step_ < kUltimate) {
        host_.SetTutorialUltimate(false);
    }
    switch (step_) {
    case kMove: {
        const myEngine::Vector3 mark = GetMark();
        if (std::hypot(mark.x - self.x, mark.y - self.y) < 1.6f) {
            host_.PlayTutorialSound("ui_click");
            if (++stage_ > 1) {
                NextStep();
            }
        }
        break;
    }
    case kAim: {
        drops_.clear();
        for (const auto& [x, y] : kTargets) {
            drops_.push_back(origin_ + myEngine::Vector3{x, y, 0.0f});
        }
        if (host_.CountTutorialEnemies() == 0) {
            NextStep();
        }
        break;
    }
    case kCollect: {
        SurvivorPickups& pickups = host_.TutorialPickups();
        const size_t before = pickups.GetCount();
        pickups.Update(dt, self, 0.5f, false);
        const int picked = static_cast<int>(before - pickups.GetCount());
        if (picked > 0) {
            stage_ += picked;
            host_.SetTutorialExp((std::min)(3, stage_));
            host_.PlayTutorialSound("pickup");
        }
        if (pickups.GetCount() == 0) {
            NextStep();
        }
        break;
    }
    case kChoose:
        // 選び終わったら次へ（画面が開くまでの間は待つ）。
        if (host_.IsTutorialLevelUpDone()) {
            NextStep();
        }
        break;
    case kUltimate:
        if (host_.IsTutorialUltimateActive()) {
            stage_ = 1;
        } else if (stage_ == 1) {
            NextStep();
        } else {
            host_.SetTutorialUltimate(true);
        }
        break;
    default:
        break;
    }
}

myEngine::Vector3 SurvivorTutorial::GetMark() const
{
    const auto& mark = kMarks[static_cast<size_t>((std::clamp)(stage_, 0, 1))];
    return origin_ + myEngine::Vector3{mark[0], mark[1], 0.0f};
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
    GuideFrame frame;
    const myEngine::Vector3 player = world_.resources.player_->GetWorldPosition();
    frame.self = world_.gameplayHud->WorldToScreen(player);
    frame.unit = world_.gameplayHud->WorldToScreen(player + myEngine::Vector3{1.0f, 0.0f, 0.0f}).x - frame.self.x;
    frame.pulse = 0.5f + 0.5f * std::sin(time_ * 5.0f);
    frame.pad = world_.resources.input_->IsGamepadActive();
    QueueProgress(frame);
    if (step_ == kMove) {
        QueueMoveStep(frame);
    } else if (step_ == kAim) {
        QueueAimStep(frame);
    } else if (step_ == kCollect) {
        QueueCollectStep(frame);
    } else if (WantsUltimateHighlight()) {
        kit_.Ring({frame.self.x, frame.self.y}, (2.1f + 0.2f * frame.pulse) * frame.unit, 2.4f, menucolor::Core(menucolor::kGold), menucolor::kGold, 0.4f + 0.6f * frame.pulse, 30.0f);
        Cap(kit_, frame.self.x, frame.self.y - kGuideLift, 1.35f * kUnit, frame.pad ? "B" : "Q", frame.pulse > 0.5f, frame.pad);
    }
    QueueSkip(frame);
    kit_.End();
}

void SurvivorTutorial::DrawGuide()
{
    kit_.Draw();
}

void SurvivorTutorial::QueueProgress(const GuideFrame& frame)
{
    // 上の5本の管：進み具合。
    for (int i = 0; i < 5; ++i) {
        const float cx = 640.0f + (static_cast<float>(i) - 2.0f) * 51.2f;
        const bool on = i < step_, current = i == step_;
        const float blink = current ? 0.35f + 0.65f * std::sin(time_ * 5.0f) * std::sin(time_ * 5.0f) : 1.0f;
        const myEngine::Vector4 dim{0.235f, 0.259f, 0.306f, 1.0f};
        auto core = on || current ? menucolor::Core(menucolor::kGreen) : dim;
        if (current) {
            core = {core.x * blink, core.y * blink, core.z * blink, 1.0f};
        }
        kit_.Tube({cx - 16.0f, 43.5f}, {cx + 16.0f, 43.5f}, 3.2f, core, menucolor::kGreen, on ? 0.5f : current ? blink : 0.0f, 16.0f);
    }
    // 管の下：今の段の見出し（何をするか・なぜするか。計画書 p12 の T1）。
    static constexpr std::array<const char*, 5> kTitles{"光る輪まで動こう", "四角を撃って倒そう", "欠片を拾おう（経験値になる）",
                                                       "レベルが上がった。強化を1つ選ぼう", "矢印の輪が必殺技のゲージ。満タンなので Q で使おう"};
    if (step_ < static_cast<int>(kTitles.size())) {
        GuideLine(kit_, step_ == kUltimate && frame.pad ? std::string("矢印の輪が必殺技のゲージ。満タンなので B で使おう") : std::string(kTitles[static_cast<size_t>(step_)]), 86.0f, 26.0f, 1.0f);
    }
}

void SurvivorTutorial::QueueMoveStep(const GuideFrame& frame)
{
    auto& input = *world_.resources.input_;
    auto down = [&](int code) {
        return (input.GetKey()[static_cast<size_t>(code)] & 0x80) != 0;
    };
    const myEngine::Vector2 self = frame.self;
    const float unit = frame.unit;
    const float x = frame.self.x, y = frame.self.y - kGuideLift;
    // 光る輪と、そこへ向かう点線。
    const myEngine::Vector2 mark = world_.gameplayHud->WorldToScreen(GetMark());
    const float radius = (0.7f + 0.15f * frame.pulse) * unit;
    kit_.Ring(mark, radius, 3.0f, menucolor::Core(menucolor::kGreen), menucolor::kGreen, 1.0f, 26.0f);
    const float dx = mark.x - self.x, dy = mark.y - self.y, distance = std::hypot(dx, dy);
    const int count = static_cast<int>(distance / (0.9f * unit));
    for (int i = 2; i < count; ++i) {
        const float k = (static_cast<float>(i) + std::fmod(time_ * 2.0f, 1.0f)) / static_cast<float>(count);
        const float cx = self.x + dx * k, cy = self.y + dy * k, ux = dx / distance * 4.5f, uy = dy / distance * 4.5f;
        kit_.Tube({cx - ux, cy - uy}, {cx + ux, cy + uy}, 2.4f, menucolor::Alpha(menucolor::Core(menucolor::kGreen), 0.7f), menucolor::kGreen, 0.3f,
                       10.0f);
    }
    if (frame.pad) {
        const myEngine::Vector2 stick = input.GetLeftStick();
        Stick(kit_, x, y, "L", stick.x, stick.y, std::hypot(stick.x, stick.y) > 0.2f, time_);
    } else {
        Cap(kit_, x, y - 1.15f * kUnit, kUnit, "W", down(DIK_W), false);
        Cap(kit_, x - 1.15f * kUnit, y, kUnit, "A", down(DIK_A), false);
        Cap(kit_, x, y, kUnit, "S", down(DIK_S), false);
        Cap(kit_, x + 1.15f * kUnit, y, kUnit, "D", down(DIK_D), false);
    }
}

void SurvivorTutorial::QueueAimStep(const GuideFrame& frame)
{
    auto& input = *world_.resources.input_;
    const myEngine::Vector2 self = frame.self;
    const float x = frame.self.x, y = frame.self.y - kGuideLift;
    myEngine::Vector2 nearest{};
    float best = 1.0e9f;
    for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (!enemy || enemy->IsDead()) {
            continue;
        }
        const myEngine::Vector2 at = world_.gameplayHud->WorldToScreen(enemy->GetWorldPosition());
        kit_.Ring(at, (1.9f + 0.15f * frame.pulse) * frame.unit, 2.0f, menucolor::Core(menucolor::kGreen), menucolor::kGreen, 0.6f, 16.0f);
        if (const float d = std::hypot(at.x - self.x, at.y - self.y); d < best) {
            best = d;
            nearest = at;
        }
    }
    if (best < 1.0e8f) {
        EdgeArrow(kit_, self, nearest, menucolor::kGreen);
    }
    const bool manual = !usersettings::Get().autoFire;
    if (frame.pad) {
        myEngine::Vector2 aim{};
        const bool used = input.TryGetGamepadAim(aim);
        Stick(kit_, x, y, "R", aim.x, aim.y, used, time_);
        if (manual) {
            Cap(kit_, x + 2.2f * kUnit, y, kUnit, "RT", input.GetCurrentGamepadState().Gamepad.bRightTrigger > 60, true);
        }
    } else {
        QueueAimMouse(frame, manual);
    }
}

void SurvivorTutorial::QueueAimMouse(const GuideFrame& frame, bool manual)
{
    const float x = frame.self.x, y = frame.self.y - kGuideLift;
    // マウスの絵（左右にゆれる）。自分で撃つ設定なら、左ボタンが光る。
    const float mx = x + std::sin(time_ * 2.0f) * 0.3f * kUnit, r = 0.55f * kUnit;
    const auto core = menucolor::Core(kGrey, 0.6f);
    kit_.Rect(mx - r * 0.8f, y - 0.8f * kUnit, r * 1.6f, 1.6f * kUnit, kPlate);
    kit_.Ring({mx, y - 0.38f * kUnit}, r, 2.0f, core, kGrey, 0.0f, 0.0f, 0.75f, 1.25f);
    kit_.Ring({mx, y + 0.38f * kUnit}, r, 2.0f, core, kGrey, 0.0f, 0.0f, 0.25f, 0.75f);
    kit_.Tube({mx - r, y - 0.38f * kUnit}, {mx - r, y + 0.38f * kUnit}, 2.0f, core, kGrey, 0.0f, 0.0f);
    kit_.Tube({mx + r, y - 0.38f * kUnit}, {mx + r, y + 0.38f * kUnit}, 2.0f, core, kGrey, 0.0f, 0.0f);
    const float bx = manual ? mx - r * 0.45f : mx;
    kit_.Tube({bx, y - 0.62f * kUnit}, {bx, y - 0.24f * kUnit}, manual ? 4.0f + 2.0f * frame.pulse : 3.0f, menucolor::Core(menucolor::kGreen),
                   menucolor::kGreen, 1.0f, 14.0f);
    Arrow(kit_, mx + 1.25f * kUnit, y, 0.0f, menucolor::kGreen);
    Arrow(kit_, mx - 1.25f * kUnit, y, kPi, menucolor::kGreen);
}

void SurvivorTutorial::QueueCollectStep(const GuideFrame& frame)
{
    for (const myEngine::Vector3& shard : host_.TutorialPickups().GetPositions()) {
        const myEngine::Vector2 at = world_.gameplayHud->WorldToScreen(shard);
        Arrow(kit_, at.x, at.y - (1.2f + 0.2f * frame.pulse) * kUnit, kPi * 0.5f, menucolor::kCyan);
        EdgeArrow(kit_, frame.self, at, menucolor::kCyan);
    }
}

void SurvivorTutorial::QueueSkip(const GuideFrame& frame)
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
    time_ += dt;
    // 初めての強化の画面に、キーの絵と見出しを添える（見出しは、強化の画面に隠れないよう、こちらにも出す）。
    kit.Begin();
    GuideLine(kit, "レベルが上がった。強化を1つ選ぼう", 52.0f, 24.0f, 1.0f);
    const bool pad = world_.resources.input_->IsGamepadActive();
    const myEngine::Vector4 key{0.875f, 0.902f, 0.910f, 1.0f};
    const float pulse = 0.5f + 0.5f * std::sin(time_ * 5.0f);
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
