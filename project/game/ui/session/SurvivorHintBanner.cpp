#include "game/ui/session/SurvivorHintBanner.h"
#include "SpriteCommon.h"
#include <algorithm>

namespace gameplay {

namespace {
// 1つの案内を出す秒数と、出るとき・消えるときにかける秒数（実時間）。
constexpr float kShowSeconds = 5.0f;
constexpr float kFadeSeconds = 0.3f;
constexpr float kPanelAlpha = 0.80f;
constexpr std::array<const char*, static_cast<size_t>(SurvivorHintBanner::Hint::Count)> kTexts{
    "WASD 移動 ／ 左クリック 撃つ",
    "撃ち続けると熱がたまる。上限を超えるとオーバーヒートで少しの間撃てない",
    "画面の端の「！」の方向から、三角の群れが来る",
    "赤い破線の円：まわりを三角に囲まれる。早めに円の外へ抜ける",
    "宿敵を倒すと出口が開く"};
} // namespace

void SurvivorHintBanner::Initialize()
{
    panel_ = std::make_unique<myEngine::Sprite>();
    panel_->Initialize(myEngine::SpriteCommon::GetInstance(), "resources/white512x512.png");
    panel_->SetPosition({190.0f, 548.0f});
    panel_->SetSize({900.0f, 46.0f});
    panel_->SetColor({0.01f, 0.03f, 0.05f, kPanelAlpha});
    panel_->Update();

    myEngine::TextStyle style{};
    style.fontFamily = "Meiryo";
    style.fontSize = 21;
    style.color = {0.92f, 0.98f, 1.0f, 1.0f};
    style.outlineThickness = 0;
    style.padding = 4;
    for (size_t i = 0; i < kCount; ++i) {
        texts_[i] = std::make_unique<myEngine::TextLabel>();
        texts_[i]->Initialize(myEngine::SpriteCommon::GetInstance(), kTexts[i], style);
        texts_[i]->SetAnchorPoint({0.5f, 0.5f});
        texts_[i]->SetPosition({640.0f, 571.0f});
    }
}

void SurvivorHintBanner::SetText(Hint hint, const std::string& text)
{
    texts_[static_cast<size_t>(hint)]->SetText(text);
}

void SurvivorHintBanner::Queue(Hint hint)
{
    bool& queued = queued_[static_cast<size_t>(hint)];
    if (!queued) {
        queued = true;
        queue_.push_back(hint);
    }
}

void SurvivorHintBanner::Update(float dt)
{
    if (showing_ >= 0) {
        age_ += dt;
        if (age_ < kShowSeconds) {
            return;
        }
        showing_ = -1;
    }
    if (!queue_.empty()) {
        showing_ = static_cast<int>(queue_.front());
        queue_.erase(queue_.begin());
        age_ = 0.0f;
    }
}

void SurvivorHintBanner::Draw()
{
    if (showing_ < 0 || !panel_) {
        return;
    }
    const float fade = (std::clamp)((std::min)(age_, kShowSeconds - age_) / kFadeSeconds, 0.0f, 1.0f);
    myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::BlendMode::Normal);
    panel_->SetColor({0.01f, 0.03f, 0.05f, kPanelAlpha * fade});
    panel_->Update();
    panel_->Draw();
    auto& text = *texts_[static_cast<size_t>(showing_)];
    text.SetAlpha(fade);
    text.Draw();
}

} // namespace gameplay
