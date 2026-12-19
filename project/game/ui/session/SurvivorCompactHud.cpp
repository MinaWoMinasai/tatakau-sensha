#include "game/ui/session/SurvivorCompactHud.h"
#include "WinApp.h"
#include "game/render/neon/RainbowColor.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace gameplay {

namespace {
using Color = myEngine::Vector4;

/// @brief 管の空いた所の色：中身と同じ色を暗くした色（黒だと、どこまでが満タンか分かりにくい。計画書 p12 の U1）。
Color Track(const Color& color)
{
    constexpr float kTrack = 0.3f;
    return {color.x * kTrack, color.y * kTrack, color.z * kTrack, 1.0f};
}

// HP が減ったときの、管の光と揺れの長さ（秒）と揺れの幅・速さ。
constexpr float kHurtFlashSeconds = 0.3f;
constexpr float kHurtShake = 3.0f;
constexpr float kHurtShakeSpeed = 70.0f;
// 上の経験値のバー：画面の端からの間・縦の位置・太さ、レベルの数字の大きさ。
constexpr float kTopBarMargin = 40.0f;
constexpr float kTopBarY = 17.0f;
constexpr float kTopBarLine = 5.5f;
constexpr float kLevelDigitSize = 26.0f;
constexpr float kLevelLabelSize = 15.0f;
// レベルが上がった後、虹色に流れる秒と、色が流れる速さ（1秒に何周）・画面の幅で何周するか。
constexpr float kRainbowSeconds = 1.4f;
constexpr float kRainbowSpeed = 0.8f;
constexpr float kRainbowWaves = 1.5f;
// 虹色のときは、バーを短い区切りに分けて1つずつ色を変える。
constexpr int kRainbowSegments = 40;
// 上のバーがあるときの、残り時間の数字の縦の位置（バーと重ならないように下げる）。
constexpr float kTopYWithBar = 62.0f;
constexpr float kTopYDefault = 46.0f;
} // namespace

void SurvivorCompactHud::Initialize()
{
    kit_.Initialize(400);
    // 数字の画像は始めに作っておく（遊んでいる途中で止まらないように）。
    for (int i = 0; i < 10; ++i) {
        kit_.MeasureText(std::to_string(i), 38.0f, true);
        kit_.MeasureText(std::to_string(i), kLevelDigitSize, true);
    }
    kit_.MeasureText("LV", kLevelLabelSize);
    kit_.MeasureText(":", 38.0f, true);
}

void SurvivorCompactHud::Update(float dt, const State& state)
{
    time_ += dt;
    const float expRatio = (std::clamp)(state.expRatio, 0.0f, 1.0f);
    if (lastLevel_ >= 0 && state.level > lastLevel_) {
        levelFlash_ = 0.6f;
        rainbow_ = state.levelUpRainbow ? kRainbowSeconds : 0.0f;
        shownExp_ = 0.0f;
    } else if (lastLevel_ >= 0 && expRatio > lastExp_ + 0.0001f) {
        gainFlash_ = 0.18f;
    }
    lastLevel_ = state.level;
    lastExp_ = expRatio;
    if (lastHp_ >= 0.0f && state.hpRatio < lastHp_ - 0.0001f) {
        hurtFlash_ = kHurtFlashSeconds;
    }
    lastHp_ = state.hpRatio;
    hurtFlash_ = (std::max)(0.0f, hurtFlash_ - dt);
    gainFlash_ = (std::max)(0.0f, gainFlash_ - dt);
    levelFlash_ = (std::max)(0.0f, levelFlash_ - dt);
    rainbow_ = (std::max)(0.0f, rainbow_ - dt);
    shownExp_ += (expRatio - shownExp_) * (1.0f - std::exp(-dt * 14.0f));
    const float levelGlow = (std::min)(1.0f, levelFlash_ / 0.4f);

    kit_.Begin();
    // 横の管1本：暗い溝と、光る中身。
    auto tube = [&](float left, float y, float width, float line, float ratio, const Color& track, const Color& color, float glow, float white) {
        kit_.Tube({left, y}, {left + width, y}, line, track, track, 0.0f, 0.0f);
        const float filled = width * (std::clamp)(ratio, 0.0f, 1.0f);
        if (filled > 0.5f) {
            kit_.Tube({left, y}, {left + filled, y}, line, menucolor::Core(color, white), color, glow, 11.0f);
        }
    };

    // 自機の下：HP・経験値の管と、右に Q の輪（モックの大きさ。1ワールド単位＝32）。
    const float s = state.scale;
    const float width = 96.0f * s;
    const float hurt = hurtFlash_ / kHurtFlashSeconds;
    const float shake = kHurtShake * hurt * std::sin(time_ * kHurtShakeSpeed);
    const myEngine::Vector2 anchor{std::round(state.anchor.x + shake), std::round(state.anchor.y)};
    const float left = anchor.x - width * 0.5f;
    const float hpY = anchor.y + state.offset + 4.0f * s;
    const float expY = hpY + 10.0f * s;
    const float danger = state.hpRatio < 0.3f ? 0.5f + 0.5f * std::sin(time_ * 10.0f) : 0.0f;
    // HP は緑（計画書 p12 の U1。少なくなったら点滅するのは今までどおり）。
    tube(left, hpY, width, 3.2f * s, state.hpRatio, Track(menucolor::kGreen), menucolor::kGreen, 0.55f + 0.6f * danger + 0.8f * hurt,
         0.80f + 0.2f * hurt);
    const float wound = width * (std::clamp)(state.woundRatio, 0.0f, 1.0f);
    if (wound > 1.0f) {
        const Color grey{0.5f, 0.5f, 0.56f, 1.0f};
        kit_.Tube({left + width - wound, hpY}, {left + width, hpY}, 3.2f * s, grey, grey, 0.0f, 0.0f);
    }
    if (!state.topExpBar) {
        tube(left, expY, width, 2.6f * s, shownExp_, Track(menucolor::kCyan), menucolor::kCyan,
             0.45f + 0.8f * (std::max)(gainFlash_ / 0.18f * 0.6f, levelGlow), 0.80f + 0.2f * levelGlow);
    } else {
        QueueTopExpBar(state.level);
    }
    if (state.ultimateRatio >= 0.0f) {
        const bool full = state.ultimateRatio >= 1.0f;
        const myEngine::Vector2 center{left + width + 24.0f * s, (hpY + expY) * 0.5f};
        const float radius = 13.4f * s;
        const Color track = Track(menucolor::kGold);
        kit_.Ring(center, radius, 2.2f * s, track, track, 0.0f, 0.0f);
        // チュートリアル：外側の点滅する輪と、上から指す矢印で、この輪が必殺技のゲージだと示す。
        if (state.highlightUltimate) {
            const float pulse = 0.5f + 0.5f * std::sin(time_ * 6.0f);
            kit_.Ring(center, radius + (6.0f + 3.0f * pulse) * s, 2.0f * s, menucolor::Core(menucolor::kGold), menucolor::kGold, 0.4f + 0.6f * pulse, 18.0f);
            const float tipY = center.y - radius - (12.0f + 4.0f * pulse) * s;
            const Color arrow = menucolor::Core(menucolor::kGold);
            kit_.Tube({center.x, tipY - 18.0f * s}, {center.x, tipY}, 2.4f * s, arrow, menucolor::kGold, 0.6f, 10.0f);
            kit_.Tube({center.x - 6.0f * s, tipY - 7.0f * s}, {center.x, tipY}, 2.4f * s, arrow, menucolor::kGold, 0.6f, 10.0f);
            kit_.Tube({center.x + 6.0f * s, tipY - 7.0f * s}, {center.x, tipY}, 2.4f * s, arrow, menucolor::kGold, 0.6f, 10.0f);
        }
        if (full) {
            kit_.Ring(center, radius, 2.6f * s, menucolor::Core(menucolor::kGold), menucolor::kGold, 1.0f + 0.5f * std::sin(time_ * 6.0f), 14.0f);
        } else if (state.ultimateRatio > 0.01f) {
            kit_.Ring(center, radius, 2.6f * s, menucolor::Core(menucolor::kGold, 0.75f), menucolor::kGold, 0.35f, 5.0f, 0.0f, state.ultimateRatio);
        }
    }

    // 上の真ん中：残り時間の数字とボスの印。ボスがいる間は、印と HP の管。
    const float topX = static_cast<float>(myEngine::WinApp::kClientWidth) * 0.5f;
    const float kTopY = state.topExpBar ? kTopYWithBar : kTopYDefault;
    auto mark = [&](float x, float y) {
        std::array<myEngine::Vector2, 5> points{};
        for (size_t i = 0; i < points.size(); ++i) {
            const float angle = -myEngine::kHalfPi + myEngine::kTwoPi * static_cast<float>(i) / 5.0f;
            points[i] = {x + std::cos(angle) * 14.0f, y + std::sin(angle) * 14.0f};
        }
        for (size_t i = 0; i < points.size(); ++i) {
            kit_.Tube(points[i], points[(i + 1) % points.size()], 2.2f, menucolor::Core(menucolor::kRed), menucolor::kRed, 0.6f, 10.0f);
        }
    };
    if (state.bossRatio >= 0.0f) {
        constexpr float kBossWidth = 320.0f;
        mark(topX - kBossWidth * 0.5f - 34.0f, kTopY);
        tube(topX - kBossWidth * 0.5f, kTopY, kBossWidth, 5.0f, state.bossRatio, Track(menucolor::kRed), menucolor::kRed, 0.7f, 0.80f);
    } else if (state.secondsLeft >= 0.0f) {
        const int total = static_cast<int>(state.secondsLeft);
        const std::string seconds = std::to_string(total % 60);
        const std::string text = std::to_string(total / 60) + ":" + (seconds.size() < 2 ? "0" : "") + seconds;
        // 数字は1文字ずつ、幅をそろえて並べる（減っていく時間が左右に揺れず、文字の画像も増えない）。
        constexpr float kSize = 38.0f, kDigit = 21.0f, kColon = 12.0f;
        float all = 0.0f;
        for (char c : text) {
            all += c == ':' ? kColon : kDigit;
        }
        float x = topX - all * 0.5f;
        for (char c : text) {
            const float step = c == ':' ? kColon : kDigit;
            kit_.Text(std::string(1, c), kSize, x + step * 0.5f, kTopY, 0.5f, menucolor::kWhite, true);
            x += step;
        }
        mark(topX + all * 0.5f + 40.0f, kTopY - 1.0f);
    }
    kit_.End();
}

void SurvivorCompactHud::QueueTopExpBar(int level)
{
    const float screenWidth = static_cast<float>(myEngine::WinApp::kClientWidth);
    const float left = kTopBarMargin;
    const float width = screenWidth - kTopBarMargin * 2.0f;
    const float levelGlow = (std::min)(1.0f, levelFlash_ / 0.4f);
    const float glow = 0.5f + 0.8f * (std::max)(gainFlash_ / 0.18f * 0.6f, levelGlow);
    const Color track = Track(menucolor::kCyan);
    kit_.Tube({left, kTopBarY}, {left + width, kTopBarY}, kTopBarLine, track, track, 0.0f, 0.0f);

    const float filled = width * (std::clamp)(shownExp_, 0.0f, 1.0f);
    // 虹色の強さ（上がった直後は 1、だんだん元の水色へ戻る）。
    const float rainbow = rainbow_ / kRainbowSeconds;
    if (rainbow > 0.0f) {
        // 上がった直後は、空のバーの代わりに満タンの虹を流し、それが消えていく。
        const float span = (std::max)(filled, width * rainbow);
        for (int i = 0; i < kRainbowSegments; ++i) {
            const float from = left + span * static_cast<float>(i) / kRainbowSegments;
            const float to = left + span * static_cast<float>(i + 1) / kRainbowSegments;
            const float hue = (from - left) / width * kRainbowWaves - time_ * kRainbowSpeed;
            const myEngine::Vector3 rgb = RainbowColor(hue, 1.0f);
            const Color pure{rgb.x, rgb.y, rgb.z, 1.0f};
            const Color color{menucolor::kCyan.x + (pure.x - menucolor::kCyan.x) * rainbow,
                              menucolor::kCyan.y + (pure.y - menucolor::kCyan.y) * rainbow,
                              menucolor::kCyan.z + (pure.z - menucolor::kCyan.z) * rainbow, 1.0f};
            kit_.Tube({from, kTopBarY}, {to, kTopBarY}, kTopBarLine, menucolor::Core(color, 0.6f), color, glow, 11.0f);
        }
    } else if (filled > 0.5f) {
        kit_.Tube({left, kTopBarY}, {left + filled, kTopBarY}, kTopBarLine, menucolor::Core(menucolor::kCyan, 0.8f), menucolor::kCyan, glow,
                  11.0f);
    }
    // 中身の先の光る点（増えた所が分かるように）。
    if (filled > 1.0f) {
        const float spark = 0.6f + 0.4f * std::sin(time_ * 8.0f);
        kit_.Tube({left + filled - 1.5f, kTopBarY}, {left + filled, kTopBarY}, kTopBarLine * 1.6f, menucolor::kWhite, menucolor::kCyan,
                  0.8f * spark + glow * 0.5f, 14.0f);
    }

    // 右の下にレベル（「LV」と数字）。上がった直後は数字が金色に光り、少し下から跳ね上がる
    // （文字の大きさを変えると文字の画像が増えるので、大きさは変えない）。
    const float right = screenWidth - kTopBarMargin - 2.0f;
    const float numberY = kTopBarY + 22.0f - 6.0f * levelGlow * levelGlow;
    const Color numberColor{1.0f + (menucolor::kGold.x - 1.0f) * levelGlow, 1.0f + (menucolor::kGold.y - 1.0f) * levelGlow,
                            1.0f + (menucolor::kGold.z - 1.0f) * levelGlow, 1.0f};
    const float numberWidth = kit_.Text(std::to_string(level), kLevelDigitSize, right, numberY, 1.0f, numberColor, true);
    kit_.Text("LV", kLevelLabelSize, right - numberWidth - 6.0f, numberY + 3.0f, 1.0f, menucolor::kDim);
}

void SurvivorCompactHud::Draw()
{
    kit_.Draw();
}

} // namespace gameplay
