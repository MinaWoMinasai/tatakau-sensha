#include "game/run/session/SurvivorResultScreen.h"
#include "game/run/session/SurvivorAudio.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/session/GameplaySystems.h"
#include "game/settings/UserSettings.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace gameplay {

namespace {
/// @brief 倒れた瞬間の連打で、すぐに次へ進まないようにする秒。
constexpr float kLockSeconds = 0.6f;
constexpr float kMenuTop = 553.0f;
constexpr float kGearTop = 122.0f;
// 進み具合の管：左端・右端・高さ・太さ・伸びる秒。
constexpr float kTubeLeft = 99.3f;
constexpr float kTubeRight = 1180.5f;
constexpr float kTubeY = 396.8f;
constexpr float kTubeWidth = 5.4f;
constexpr float kGrowSeconds = 0.7f;
constexpr myEngine::Vector4 kTrackColor{0.149f, 0.169f, 0.204f, 1.0f};
constexpr myEngine::Vector4 kFutureTickColor{0.227f, 0.255f, 0.314f, 1.0f};
// 数字の列の高さ・間・アイコンの大きさ。
constexpr float kNumberY = 500.0f;
constexpr float kNumberGap = 52.0f;
constexpr float kNumberSize = 38.0f;
constexpr float kIconSize = 52.0f;

/// @brief 倒された相手の名前に入っている言葉と、その絵。上から順に見る。弾など、形の無い物は点。
struct KillerIcon {
    const char* word;
    const char* icon;
};

constexpr std::array<KillerIcon, 5> kKillerIcons{
    {{"地雷", "sub_mine"}, {"三角", "pv_triangle"}, {"五角", "pv_pentagon"}, {"四角", "pv_square"}, {"ボス", "pv_hexagon"}}};

const char* FindKillerIcon(const std::string& killer)
{
    const auto found = std::find_if(kKillerIcons.begin(), kKillerIcons.end(), [&killer](const KillerIcon& entry) {
        return killer.find(entry.word) != std::string::npos;
    });
    return found != kKillerIcons.end() ? found->icon : "pv_dot";
}
} // namespace

void SurvivorResultScreen::Open()
{
    open_ = true;
    age_ = 0.0f;
    best_ = usersettings::Get().bestSeconds;
    if (state_.elapsed > best_) {
        usersettings::Get().bestSeconds = state_.elapsed;
        usersettings::Save();
    }
    mouse_ = world_.resources.input_->GetMousePosition();
    menu_.Open({{"もう1回", ""}, {"タイトルへ", ""}}, kMenuTop);
}

void SurvivorResultScreen::Update(float dt)
{
    if (!open_) {
        Open();
    }
    age_ += dt;
    const MenuInput in = ReadMenuInput(*world_.resources.input_, mouse_);
    if (age_ > kLockSeconds) {
        const int picked = menu_.Update(dt, in);
        if (menu_.Moved()) {
            audio_.Play("ui_click");
        }
        if (picked >= 0 || world_.resources.input_->IsKeyTriggered(DIK_R)) {
            audio_.Play("ui_drop");
            leave_((std::max)(0, picked));
        }
    }
    Queue();
}

void SurvivorResultScreen::Queue()
{
    const myEngine::Vector4 color = state_.cleared ? menucolor::kGold : menucolor::kGreen;
    kit_.Begin((std::min)(1.0f, 0.25f + age_ / 0.25f));
    kit_.Darken(NeonMenuKit::Shade::Full);
    QueueTime(color);
    QueueProgress(color);
    QueueNumbers();
    cards_.QueueGear(kit_, kGearTop, true);
    menu_.Queue(kit_);
    kit_.End();
}

void SurvivorResultScreen::QueueTime(const myEngine::Vector4& color)
{
    const int total = static_cast<int>(state_.elapsed);
    const std::string seconds = std::to_string(total % 60);
    kit_.GlowText(std::to_string(total / 60) + ":" + (seconds.size() < 2 ? "0" : "") + seconds, 154.0f, 74.0f, 230.0f, 0.0f,
                  menucolor::kWhite, color, 1.0f);
}

void SurvivorResultScreen::QueueProgress(const myEngine::Vector4& color)
{
    const float whole = (std::max)(1.0f, config_.exitOpenSeconds);
    const auto at = [whole](float second) {
        return kTubeLeft + (kTubeRight - kTubeLeft) * (std::clamp)(second / whole, 0.0f, 1.0f);
    };
    kit_.Tube({kTubeLeft, kTubeY}, {kTubeRight, kTubeY}, kTubeWidth, kTrackColor, kTrackColor, 0.0f, 0.0f);
    // 始めに、管が左から伸びる。
    const float grow = 1.0f - std::pow(1.0f - (std::min)(1.0f, age_ / kGrowSeconds), 3.0f);
    if (const float end = at(state_.elapsed * grow); end > kTubeLeft + 1.0f) {
        kit_.Tube({kTubeLeft, kTubeY}, {end, kTubeY}, kTubeWidth, menucolor::kWhite, color, 1.0f, 26.0f);
    }
    for (const auto& event : config_.timeline) {
        if (event.kind == "surge") {
            continue;
        }
        const float x = at(event.at);
        const myEngine::Vector4 tick = event.at <= state_.elapsed ? color : kFutureTickColor;
        kit_.Tube({x, kTubeY - 18.0f}, {x, kTubeY + 18.0f}, 2.0f, tick, tick, 0.0f, 0.0f);
    }
    if (best_ > 0.5f) {
        const float x = at(best_);
        kit_.Tube({x, kTubeY - 30.0f}, {x, kTubeY - 18.0f}, 4.0f, menucolor::kWhite, menucolor::kWhite, 0.4f, 10.0f);
    }
}

void SurvivorResultScreen::QueueNumbers()
{
    float x = 76.8f;
    kit_.Icon("pv_square", x + 21.0f, kNumberY, kIconSize, menucolor::kGold);
    x += 54.0f;
    for (const std::string& text : {std::to_string(world_.combatFlow->GetDefeatedEnemies()), "Lv " + std::to_string(state_.level)}) {
        x += kit_.Text(text, kNumberSize, x, kNumberY, 0.0f, menucolor::kInk, true) + kNumberGap;
    }
    if (!state_.cleared) {
        kit_.Icon(FindKillerIcon(world_.resources.player_->GetVitality().GetRecords().lastHit), x + kIconSize * 0.5f, kNumberY, kIconSize,
                  menucolor::kRed);
    }
}

} // namespace gameplay
