#include "game/ui/session/SurvivorCinematicOverlay.h"
#include "WinApp.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace gameplay {

namespace {
using Color = myEngine::Vector4;

constexpr float kWidth = static_cast<float>(myEngine::WinApp::kClientWidth);
constexpr float kHeight = static_cast<float>(myEngine::WinApp::kClientHeight);

// 名前の文字（1文字ずつ出すので、文字ごとに分けて持つ）。
constexpr std::array<const char*, 5> kIntroName{"宿", "敵", "　", "出", "現"};
constexpr std::array<const char*, 5> kDefeatName{"宿", "敵", "　", "撃", "破"};
constexpr const char* kWarning = "WARNING";

// 名前：文字の大きさ・文字の間・1文字ずつ出す間（秒）・現れるのにかける秒・横から滑り込む距離。
constexpr float kNameSize = 44.0f;
constexpr float kNameSpacing = 52.0f;
constexpr float kLetterDelay = 0.09f;
constexpr float kLetterFade = 0.18f;
constexpr float kLetterSlide = 36.0f;
// 登場で名前を出し始める秒と、撃破で出し始める秒。
constexpr float kIntroNameStart = 1.15f;
constexpr float kDefeatNameStart = 0.3f;

// WARNING：出している間（秒）・点滅の周期と、そのうち見えている割合・文字の大きさ・横の線の長さ。
constexpr float kWarningFrom = 0.1f;
constexpr float kWarningTo = 1.45f;
constexpr float kBlinkPeriod = 0.34f;
constexpr float kBlinkOn = 0.7f;
constexpr float kWarningSize = 72.0f;
constexpr float kWarningLine = 220.0f;

// しま模様：間隔・傾き・太さ・流れる速さ（1秒に何ピクセル）・帯の縁からの余白。
constexpr float kStripeGap = 46.0f;
constexpr float kStripeSlant = 26.0f;
constexpr float kStripeWidth = 7.0f;
constexpr float kStripeSpeed = 120.0f;
constexpr float kStripeMargin = 10.0f;
// しま模様を出す、帯の高さの最小。下の帯では、名前のまわり（真ん中からこの幅）にしま模様を引かない。
constexpr float kStripeMinBar = 30.0f;
constexpr float kNameClearHalfWidth = 190.0f;

// 撃破の閃光：長さ（秒）と最初の濃さ。
constexpr float kFlashSeconds = 0.3f;
constexpr float kFlashAlpha = 0.55f;

constexpr Color kAlarmRed{1.0f, 0.18f, 0.25f, 1.0f};
constexpr Color kDefeatGold{1.0f, 0.82f, 0.3f, 1.0f};

Color Fade(const Color& color, float alpha)
{
    return {color.x, color.y, color.z, color.w * (std::clamp)(alpha, 0.0f, 1.0f)};
}

float EaseOut(float t)
{
    const float r = 1.0f - (std::clamp)(t, 0.0f, 1.0f);
    return 1.0f - r * r * r;
}
} // namespace

void SurvivorCinematicOverlay::Initialize()
{
    kit_.Initialize(1400);
    for (const char* letter : kIntroName) {
        kit_.MeasureText(letter, kNameSize);
    }
    for (const char* letter : kDefeatName) {
        kit_.MeasureText(letter, kNameSize);
    }
    kit_.MeasureText(kWarning, kWarningSize, true);
}

void SurvivorCinematicOverlay::Update(Scene scene, float time, float bar, float alpha)
{
    active_ = scene != Scene::None && alpha > 0.01f;
    if (!active_) {
        return;
    }
    kit_.Begin(alpha);
    const float nameY = kHeight - bar * 0.5f;
    if (scene == Scene::RivalIntro) {
        QueueStripes(bar, time);
        QueueBarEdges(bar, kAlarmRed, 0.7f + 0.4f * std::sin(time * 12.0f));
        QueueWarning(time);
        QueueName(kIntroName.data(), kIntroName.size(), time, kIntroNameStart, nameY, kAlarmRed);
    } else {
        QueueFlash(time);
        QueueBarEdges(bar, kDefeatGold, 0.9f);
        QueueName(kDefeatName.data(), kDefeatName.size(), time, kDefeatNameStart, nameY, kDefeatGold);
    }
    kit_.End();
}

void SurvivorCinematicOverlay::QueueBarEdges(float bar, const Color& color, float glow)
{
    const Color core = menucolor::Core(color, 0.5f);
    kit_.Tube({0.0f, bar}, {kWidth, bar}, 2.0f, core, color, glow, 12.0f);
    kit_.Tube({0.0f, kHeight - bar}, {kWidth, kHeight - bar}, 2.0f, core, color, glow, 12.0f);
}

void SurvivorCinematicOverlay::QueueStripes(float bar, float time)
{
    if (bar < kStripeMinBar) {
        return;
    }
    const float top = kStripeMargin, bottom = bar - kStripeMargin;
    const float shift = std::fmod(time * kStripeSpeed, kStripeGap);
    const Color color = Fade(kAlarmRed, 0.55f);
    const Color core = Fade(menucolor::Core(kAlarmRed, 0.3f), 0.55f);
    // 上の帯は右へ、下の帯は左へ流す。
    for (float x = -kStripeGap; x < kWidth + kStripeGap; x += kStripeGap) {
        const float upper = x + shift;
        kit_.Tube({upper, bottom}, {upper + kStripeSlant, top}, kStripeWidth, core, color, 0.35f, 8.0f);
        const float lower = x - shift;
        if (std::abs(lower + kStripeSlant * 0.5f - kWidth * 0.5f) < kNameClearHalfWidth) {
            continue;
        }
        kit_.Tube({lower, kHeight - top}, {lower + kStripeSlant, kHeight - bottom}, kStripeWidth, core, color, 0.35f, 8.0f);
    }
}

void SurvivorCinematicOverlay::QueueWarning(float time)
{
    if (time < kWarningFrom || time > kWarningTo) {
        return;
    }
    if (std::fmod(time - kWarningFrom, kBlinkPeriod) > kBlinkPeriod * kBlinkOn) {
        return;
    }
    const float centerY = kHeight * 0.5f;
    const float width =
        kit_.GlowText(kWarning, kWarningSize, kWidth * 0.5f, centerY, 0.5f, menucolor::Core(kAlarmRed, 0.4f), kAlarmRed, 1.2f);
    // 文字の左右に、外へ延びる線。
    const float gap = width * 0.5f + 24.0f;
    const Color core = menucolor::Core(kAlarmRed, 0.4f);
    kit_.Tube({kWidth * 0.5f - gap - kWarningLine, centerY}, {kWidth * 0.5f - gap, centerY}, 3.0f, core, kAlarmRed, 0.9f, 12.0f);
    kit_.Tube({kWidth * 0.5f + gap, centerY}, {kWidth * 0.5f + gap + kWarningLine, centerY}, 3.0f, core, kAlarmRed, 0.9f, 12.0f);
}

void SurvivorCinematicOverlay::QueueName(const char* const* letters, size_t count, float time, float start, float y, const Color& color)
{
    const float left = kWidth * 0.5f - kNameSpacing * static_cast<float>(count - 1) * 0.5f;
    for (size_t i = 0; i < count; ++i) {
        const float t = (time - start - kLetterDelay * static_cast<float>(i)) / kLetterFade;
        if (t <= 0.0f) {
            continue;
        }
        const float shown = EaseOut(t);
        const float x = left + kNameSpacing * static_cast<float>(i) + kLetterSlide * (1.0f - shown);
        // 現れた瞬間は白く強く光り、だんだん元の色へ落ち着く。
        const float flare = (std::max)(0.0f, 1.0f - t * 0.5f);
        kit_.GlowText(letters[i], kNameSize, x, y, 0.5f, Fade(menucolor::Core(color, 0.35f + 0.5f * flare), shown), color,
                      (0.8f + flare) * shown);
    }
}

void SurvivorCinematicOverlay::QueueFlash(float time)
{
    if (time >= kFlashSeconds) {
        return;
    }
    const float strength = kFlashAlpha * (1.0f - time / kFlashSeconds);
    kit_.Rect(0.0f, 0.0f, kWidth, kHeight, {1.0f, 0.95f, 0.85f, strength});
}

void SurvivorCinematicOverlay::Draw()
{
    if (active_) {
        kit_.Draw();
    }
}

} // namespace gameplay
