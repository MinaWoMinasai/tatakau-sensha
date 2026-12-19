#include "Fade.h"
#include "FixedTimestep.h"
#include "SpriteCommon.h"
#include "WinApp.h"
#include <algorithm>
#include <cmath>

namespace {
using myEngine::Vector2;
using myEngine::Vector4;

// 電源を切る動きの区切り（進み 0〜1 のどこで次の段に移るか）。
// 0〜kSqueezeEnd：上下から押しつぶす。〜kLineEnd：横線が縮む。〜1：点が消える。
constexpr float kSqueezeEnd = 0.55f;
constexpr float kLineEnd = 0.85f;
// 横線の芯の太さと、点の大きさ（論理座標 1280×720）。
constexpr float kLineHeight = 3.0f;
constexpr float kDotWidth = 8.0f;
// 横線のまわりの光：2枚の太さと濃さ。
// 光はぼかした丸の画像を横へ伸ばすので、線の真ん中ほど明るく、端と上下へなめらかに消える。
constexpr float kGlowNearHeight = 26.0f;
constexpr float kGlowNearAlpha = 0.9f;
constexpr float kGlowWideHeight = 120.0f;
constexpr float kGlowWideAlpha = 0.45f;
// 押しつぶしている間に、残っている画面を明るくする強さ（ブラウン管の、消える直前のまぶしさ）。
constexpr float kBandBrightness = 0.12f;
// 光の色（少し青みのある白）。
constexpr Vector4 kLightColor{0.75f, 0.92f, 1.0f, 1.0f};

float EaseIn(float t)
{
    return t * t * t;
}

float EaseOut(float t)
{
    const float r = 1.0f - t;
    return 1.0f - r * r * r;
}

Vector4 Light(float alpha)
{
    return {kLightColor.x, kLightColor.y, kLightColor.z, std::clamp(alpha, 0.0f, 1.0f)};
}
} // namespace

void Fade::Initialize()
{
    for (size_t i = 0; i < kLayerCount; ++i) {
        const bool black = i == kBlack || i == kTop || i == kBottom;
        const bool soft = i == kGlowWide || i == kGlowNear;
        sprites_[i] = std::make_unique<myEngine::Sprite>();
        sprites_[i]->Initialize(myEngine::SpriteCommon::GetInstance(), black  ? "resources/fade.png"
                                                                       : soft ? "resources/ui/soft_glow.png"
                                                                              : "resources/white512x512.png");
        sprites_[i]->SetAnchorPoint({0.0f, 0.0f});
    }
}

float Fade::OffProgress() const
{
    const float t = duration_ > 0.0f ? std::clamp(counter_ / duration_, 0.0f, 1.0f) : 1.0f;
    return status_ == Status::FadeIn ? 1.0f - t : t;
}

void Fade::Layout(float u)
{
    const float width = static_cast<float>(myEngine::WinApp::kClientWidth);
    const float height = static_cast<float>(myEngine::WinApp::kClientHeight);
    const float centerY = height * 0.5f;
    visible_.fill(false);
    auto place = [this](Layer layer, float left, float top, float w, float h, const Vector4& color) {
        sprites_[layer]->SetPosition({left, top});
        sprites_[layer]->SetSize({(std::max)(w, 0.0f), (std::max)(h, 0.0f)});
        sprites_[layer]->SetColor(color);
        visible_[layer] = w > 0.0f && h > 0.0f && color.w > 0.0f;
    };
    // 横線とその光を、幅 lineWidth・濃さ strength で、画面の真ん中に置く。
    auto line = [&](float lineWidth, float strength) {
        const float left = (width - lineWidth) * 0.5f;
        place(kGlowWide, left - kGlowWideHeight, centerY - kGlowWideHeight * 0.5f, lineWidth + kGlowWideHeight * 2.0f, kGlowWideHeight,
              Light(kGlowWideAlpha * strength));
        place(kGlowNear, left - kGlowNearHeight, centerY - kGlowNearHeight * 0.5f, lineWidth + kGlowNearHeight * 2.0f, kGlowNearHeight,
              Light(kGlowNearAlpha * strength));
        place(kCore, left, centerY - kLineHeight * 0.5f, lineWidth, kLineHeight, Light(strength));
    };

    if (u <= 0.0f) {
        return;
    }
    if (u < kSqueezeEnd) {
        // 上下から押しつぶす：残る帯の高さが縮み、帯は明るくなっていく。
        const float s = EaseIn(u / kSqueezeEnd);
        const float band = kLineHeight + (height - kLineHeight) * (1.0f - s);
        const float cover = (height - band) * 0.5f;
        const Vector4 black{1.0f, 1.0f, 1.0f, 1.0f};
        place(kTop, 0.0f, 0.0f, width, cover, black);
        place(kBottom, 0.0f, height - cover, width, cover, black);
        place(kBand, 0.0f, cover, width, band, Light(kBandBrightness * s));
        // 帯がだいぶ細くなってから、横線の光が出てくる。
        line(width, s * s);
        return;
    }
    place(kBlack, 0.0f, 0.0f, width, height, {1.0f, 1.0f, 1.0f, 1.0f});
    if (u < kLineEnd) {
        // 横線が真ん中へ縮む。
        const float k = EaseOut((u - kSqueezeEnd) / (kLineEnd - kSqueezeEnd));
        line(kDotWidth + (width - kDotWidth) * (1.0f - k), 1.0f);
        return;
    }
    // 点が消える。
    const float k = (u - kLineEnd) / (1.0f - kLineEnd);
    line(kDotWidth, 1.0f - k);
}

void Fade::Update()
{
    if (status_ == Status::FadeIn || status_ == Status::FadeOut) {
        counter_ = (std::min)(counter_ + myEngine::kFixedStepSeconds, duration_);
    }
    Layout(status_ == Status::None ? 0.0f : OffProgress());
    for (size_t i = 0; i < kLayerCount; ++i) {
        if (visible_[i]) {
            sprites_[i]->Update();
        }
    }
}

void Fade::Draw()
{
    if (status_ == Status::None) {
        return;
    }
    auto* common = myEngine::SpriteCommon::GetInstance();
    common->PreDraw(myEngine::BlendMode::Normal);
    for (Layer layer : {kBlack, kTop, kBottom}) {
        if (visible_[layer]) {
            sprites_[layer]->Draw();
        }
    }
    // 光る板は足して描く。
    common->PreDraw(myEngine::BlendMode::Add);
    for (Layer layer : {kBand, kGlowWide, kGlowNear, kCore}) {
        if (visible_[layer]) {
            sprites_[layer]->Draw();
        }
    }
    common->PreDraw(myEngine::BlendMode::Normal);
}

void Fade::Start(Status status, float duration)
{
    status_ = status;
    duration_ = duration;
    counter_ = 0.0f;
    Layout(OffProgress());
    for (size_t i = 0; i < kLayerCount; ++i) {
        if (visible_[i]) {
            sprites_[i]->Update();
        }
    }
}

void Fade::Stop()
{
    status_ = Status::None;
}

bool Fade::IsFinished() const
{
    if (status_ == Status::FadeIn || status_ == Status::FadeOut) {
        return counter_ >= duration_;
    }
    return true;
}
