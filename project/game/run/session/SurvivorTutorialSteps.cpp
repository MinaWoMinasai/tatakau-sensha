#include "game/run/session/SurvivorTutorialSteps.h"
#include "game/run/session/SurvivorPickups.h"
#include "game/run/session/SurvivorTutorial.h"
#include "game/session/GameplaySystems.h"
#include "game/settings/UserSettings.h"
#include <algorithm>
#include <array>
#include <cmath>

// はじめての説明の段（State Pattern）：動く → 狙う → 拾う → えらぶ → 必殺技。1段1クラスで、次の段は段が自分で決める。

namespace gameplay {
namespace {
constexpr float kUnit = 34.0f; // 絵の大きさ（論理座標）。
// 操作の絵を、自機の中心からどれだけ上に出すか。
constexpr float kGuideLift = 3.3f * kUnit;
constexpr float kPi = 3.14159265f;
// 動く段で通る2つの輪（段が始まったときの自機からの位置）。
constexpr std::array<std::array<float, 2>, 2> kMarks{{{7.5f, 2.5f}, {-5.5f, -3.5f}}};
// 狙う段の止まった四角（段が始まったときの自機からの位置）。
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

SurvivorTutorialChange Stay()
{
    return {};
}

SurvivorTutorialChange GoTo(std::unique_ptr<SurvivorTutorialStep> next)
{
    return {SurvivorTutorialChange::Kind::Next, std::move(next)};
}

SurvivorTutorialChange Finish()
{
    return {SurvivorTutorialChange::Kind::Finish, nullptr};
}

myEngine::Vector3 PlayerPosition(const SurvivorTutorialScene& scene)
{
    return scene.world.resources.player_->GetWorldPosition();
}

/// @brief 必殺技：まわりの敵を、満タンの Q でまとめて倒すと、説明が終わる。
class UltimateStep final : public SurvivorTutorialStep {
public:
    int GetIndex() const override
    {
        return 4;
    }
    int GetProgress() const override
    {
        return used_ ? 1 : 0;
    }
    std::string GetTitle(bool pad) const override
    {
        return pad ? "矢印の輪が必殺技のゲージ。満タンなので B で使おう" : "矢印の輪が必殺技のゲージ。満タンなので Q で使おう";
    }
    bool AllowsUltimate() const override
    {
        return true;
    }
    bool WantsUltimateHighlight() const override
    {
        return !used_;
    }

    void Enter(SurvivorTutorialScene& scene) override
    {
        scene.host.SetTutorialUltimate(true);
        const myEngine::Vector3 self = PlayerPosition(scene);
        for (int i = 0; i < 10; ++i) {
            const float angle = static_cast<float>(i) * 2.0f * kPi / 10.0f;
            scene.host.SpawnTutorialEnemy(static_cast<size_t>(i % 3), self + myEngine::Vector3{std::cos(angle) * 12.0f, std::sin(angle) * 8.5f, 0.0f}, 0.4f, 1);
        }
    }

    SurvivorTutorialChange Update(SurvivorTutorialScene& scene, float) override
    {
        if (scene.host.IsTutorialUltimateActive()) {
            used_ = true;
        } else if (used_) {
            return Finish();
        } else {
            // 使うまでは満タンのまま。
            scene.host.SetTutorialUltimate(true);
        }
        return Stay();
    }

    void Queue(SurvivorTutorialScene& scene, const SurvivorTutorialFrame& frame) const override
    {
        if (used_) {
            return;
        }
        scene.kit.Ring({frame.self.x, frame.self.y}, (2.1f + 0.2f * frame.pulse) * frame.unit, 2.4f, menucolor::Core(menucolor::kGold), menucolor::kGold, 0.4f + 0.6f * frame.pulse, 30.0f);
        Cap(scene.kit, frame.self.x, frame.self.y - kGuideLift, 1.35f * kUnit, frame.pad ? "B" : "Q", frame.pulse > 0.5f, frame.pad);
    }

private:
    bool used_ = false;
};

/// @brief えらぶ：レベルが上がり、強化の画面で1つ選ぶ。絵は強化の画面の側に添える（SurvivorTutorial::QueueCardHints）。
class ChooseStep final : public SurvivorTutorialStep {
public:
    int GetIndex() const override
    {
        return 3;
    }
    std::string GetTitle(bool) const override
    {
        return "レベルが上がった。強化を1つ選ぼう";
    }

    void Enter(SurvivorTutorialScene& scene) override
    {
        scene.host.StartTutorialLevelUp();
    }

    SurvivorTutorialChange Update(SurvivorTutorialScene& scene, float) override
    {
        // 選び終わったら次へ（画面が開くまでの間は待つ）。
        return scene.host.IsTutorialLevelUpDone() ? GoTo(std::make_unique<UltimateStep>()) : Stay();
    }

    void Queue(SurvivorTutorialScene&, const SurvivorTutorialFrame&) const override {}
};

/// @brief 拾う：倒した四角の場所に落ちた欠片を、全部拾う。
class CollectStep final : public SurvivorTutorialStep {
public:
    explicit CollectStep(std::vector<myEngine::Vector3> places) : places_(std::move(places)) {}

    int GetIndex() const override
    {
        return 2;
    }
    int GetProgress() const override
    {
        return collected_;
    }
    std::string GetTitle(bool) const override
    {
        return "欠片を拾おう（経験値になる）";
    }

    void Enter(SurvivorTutorialScene& scene) override
    {
        scene.host.DropTutorialShards(places_);
    }

    SurvivorTutorialChange Update(SurvivorTutorialScene& scene, float dt) override
    {
        SurvivorPickups& pickups = scene.host.TutorialPickups();
        const size_t before = pickups.GetCount();
        pickups.Update(dt, PlayerPosition(scene), 0.5f, false);
        const int picked = static_cast<int>(before - pickups.GetCount());
        if (picked > 0) {
            collected_ += picked;
            scene.host.SetTutorialExp((std::min)(3, collected_));
            scene.host.PlayTutorialSound("pickup");
        }
        return pickups.GetCount() == 0 ? GoTo(std::make_unique<ChooseStep>()) : Stay();
    }

    void Queue(SurvivorTutorialScene& scene, const SurvivorTutorialFrame& frame) const override
    {
        for (const myEngine::Vector3& shard : scene.host.TutorialPickups().GetPositions()) {
            const myEngine::Vector2 at = scene.world.gameplayHud->WorldToScreen(shard);
            Arrow(scene.kit, at.x, at.y - (1.2f + 0.2f * frame.pulse) * kUnit, kPi * 0.5f, menucolor::kCyan);
            EdgeArrow(scene.kit, frame.self, at, menucolor::kCyan);
        }
    }

    bool FindGoal(SurvivorTutorialScene& scene, myEngine::Vector3& at) const override
    {
        return scene.host.TutorialPickups().FindNearest(PlayerPosition(scene), 1000.0f, at);
    }

private:
    std::vector<myEngine::Vector3> places_;
    int collected_ = 0;
};

/// @brief 狙う：止まった四角を全部倒す。
class AimStep final : public SurvivorTutorialStep {
public:
    int GetIndex() const override
    {
        return 1;
    }
    std::string GetTitle(bool) const override
    {
        return "四角を撃って倒そう";
    }

    void Enter(SurvivorTutorialScene& scene) override
    {
        const myEngine::Vector3 self = PlayerPosition(scene);
        const int hp = (std::max)(2, static_cast<int>(scene.world.resources.player_->GetStats().bulletDamage * 2.0f));
        for (const auto& [x, y] : kTargets) {
            places_.push_back(self + myEngine::Vector3{x, y, 0.0f});
            scene.host.SpawnTutorialEnemy(0, places_.back(), 0.0f, hp);
        }
    }

    SurvivorTutorialChange Update(SurvivorTutorialScene& scene, float) override
    {
        // 倒した四角の場所に、欠片を1つずつ落とす。
        return scene.host.CountTutorialEnemies() == 0 ? GoTo(std::make_unique<CollectStep>(std::move(places_))) : Stay();
    }

    void Queue(SurvivorTutorialScene& scene, const SurvivorTutorialFrame& frame) const override
    {
        auto& input = *scene.world.resources.input_;
        const myEngine::Vector2 self = frame.self;
        const float x = frame.self.x, y = frame.self.y - kGuideLift;
        myEngine::Vector2 nearest{};
        float best = 1.0e9f;
        for (const ExpEnemy* enemy : scene.world.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead()) {
                continue;
            }
            const myEngine::Vector2 at = scene.world.gameplayHud->WorldToScreen(enemy->GetWorldPosition());
            scene.kit.Ring(at, (1.9f + 0.15f * frame.pulse) * frame.unit, 2.0f, menucolor::Core(menucolor::kGreen), menucolor::kGreen, 0.6f, 16.0f);
            if (const float d = std::hypot(at.x - self.x, at.y - self.y); d < best) {
                best = d;
                nearest = at;
            }
        }
        if (best < 1.0e8f) {
            EdgeArrow(scene.kit, self, nearest, menucolor::kGreen);
        }
        const bool manual = !usersettings::Get().autoFire;
        if (frame.pad) {
            myEngine::Vector2 aim{};
            const bool used = input.TryGetGamepadAim(aim);
            Stick(scene.kit, x, y, "R", aim.x, aim.y, used, scene.time);
            if (manual) {
                Cap(scene.kit, x + 2.2f * kUnit, y, kUnit, "RT", input.GetCurrentGamepadState().Gamepad.bRightTrigger > 60, true);
            }
        } else {
            QueueMouse(scene, frame, manual);
        }
    }

private:
    static void QueueMouse(SurvivorTutorialScene& scene, const SurvivorTutorialFrame& frame, bool manual)
    {
        const float x = frame.self.x, y = frame.self.y - kGuideLift;
        // マウスの絵（左右にゆれる）。自分で撃つ設定なら、左ボタンが光る。
        const float mx = x + std::sin(scene.time * 2.0f) * 0.3f * kUnit, r = 0.55f * kUnit;
        const auto core = menucolor::Core(kGrey, 0.6f);
        scene.kit.Rect(mx - r * 0.8f, y - 0.8f * kUnit, r * 1.6f, 1.6f * kUnit, kPlate);
        scene.kit.Ring({mx, y - 0.38f * kUnit}, r, 2.0f, core, kGrey, 0.0f, 0.0f, 0.75f, 1.25f);
        scene.kit.Ring({mx, y + 0.38f * kUnit}, r, 2.0f, core, kGrey, 0.0f, 0.0f, 0.25f, 0.75f);
        scene.kit.Tube({mx - r, y - 0.38f * kUnit}, {mx - r, y + 0.38f * kUnit}, 2.0f, core, kGrey, 0.0f, 0.0f);
        scene.kit.Tube({mx + r, y - 0.38f * kUnit}, {mx + r, y + 0.38f * kUnit}, 2.0f, core, kGrey, 0.0f, 0.0f);
        const float bx = manual ? mx - r * 0.45f : mx;
        scene.kit.Tube({bx, y - 0.62f * kUnit}, {bx, y - 0.24f * kUnit}, manual ? 4.0f + 2.0f * frame.pulse : 3.0f, menucolor::Core(menucolor::kGreen),
                       menucolor::kGreen, 1.0f, 14.0f);
        Arrow(scene.kit, mx + 1.25f * kUnit, y, 0.0f, menucolor::kGreen);
        Arrow(scene.kit, mx - 1.25f * kUnit, y, kPi, menucolor::kGreen);
    }

    std::vector<myEngine::Vector3> places_;
};

/// @brief 動く：光る輪を2つ通る。撃たない。
class MoveStep final : public SurvivorTutorialStep {
public:
    int GetIndex() const override
    {
        return 0;
    }
    int GetProgress() const override
    {
        return static_cast<int>(passed_);
    }
    std::string GetTitle(bool) const override
    {
        return "光る輪まで動こう";
    }
    bool AllowsFiring() const override
    {
        return false;
    }

    void Enter(SurvivorTutorialScene& scene) override
    {
        origin_ = PlayerPosition(scene);
    }

    SurvivorTutorialChange Update(SurvivorTutorialScene& scene, float) override
    {
        const myEngine::Vector3 self = PlayerPosition(scene), mark = GetMark();
        if (std::hypot(mark.x - self.x, mark.y - self.y) < 1.6f) {
            scene.host.PlayTutorialSound("ui_click");
            if (++passed_ >= kMarks.size()) {
                return GoTo(std::make_unique<AimStep>());
            }
        }
        return Stay();
    }

    void Queue(SurvivorTutorialScene& scene, const SurvivorTutorialFrame& frame) const override
    {
        auto& input = *scene.world.resources.input_;
        auto down = [&](int code) {
            return (input.GetKey()[static_cast<size_t>(code)] & 0x80) != 0;
        };
        const myEngine::Vector2 self = frame.self;
        const float unit = frame.unit;
        const float x = frame.self.x, y = frame.self.y - kGuideLift;
        // 光る輪と、そこへ向かう点線。
        const myEngine::Vector2 mark = scene.world.gameplayHud->WorldToScreen(GetMark());
        const float radius = (0.7f + 0.15f * frame.pulse) * unit;
        scene.kit.Ring(mark, radius, 3.0f, menucolor::Core(menucolor::kGreen), menucolor::kGreen, 1.0f, 26.0f);
        const float dx = mark.x - self.x, dy = mark.y - self.y, distance = std::hypot(dx, dy);
        const int count = static_cast<int>(distance / (0.9f * unit));
        for (int i = 2; i < count; ++i) {
            const float k = (static_cast<float>(i) + std::fmod(scene.time * 2.0f, 1.0f)) / static_cast<float>(count);
            const float cx = self.x + dx * k, cy = self.y + dy * k, ux = dx / distance * 4.5f, uy = dy / distance * 4.5f;
            scene.kit.Tube({cx - ux, cy - uy}, {cx + ux, cy + uy}, 2.4f, menucolor::Alpha(menucolor::Core(menucolor::kGreen), 0.7f), menucolor::kGreen, 0.3f,
                           10.0f);
        }
        if (frame.pad) {
            const myEngine::Vector2 stick = input.GetLeftStick();
            Stick(scene.kit, x, y, "L", stick.x, stick.y, std::hypot(stick.x, stick.y) > 0.2f, scene.time);
        } else {
            Cap(scene.kit, x, y - 1.15f * kUnit, kUnit, "W", down(DIK_W), false);
            Cap(scene.kit, x - 1.15f * kUnit, y, kUnit, "A", down(DIK_A), false);
            Cap(scene.kit, x, y, kUnit, "S", down(DIK_S), false);
            Cap(scene.kit, x + 1.15f * kUnit, y, kUnit, "D", down(DIK_D), false);
        }
    }

    bool FindGoal(SurvivorTutorialScene&, myEngine::Vector3& at) const override
    {
        at = GetMark();
        return true;
    }

private:
    /// @brief 次に通る輪の位置。
    myEngine::Vector3 GetMark() const
    {
        const auto& mark = kMarks[(std::min)(passed_, kMarks.size() - 1)];
        return origin_ + myEngine::Vector3{mark[0], mark[1], 0.0f};
    }

    myEngine::Vector3 origin_{};
    size_t passed_ = 0;
};
} // namespace

std::unique_ptr<SurvivorTutorialStep> MakeFirstTutorialStep()
{
    return std::make_unique<MoveStep>();
}

} // namespace gameplay
