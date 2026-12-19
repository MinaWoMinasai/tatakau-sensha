#include "game/run/session/SurvivorLevelUp.h"
#include "Calculation.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/render/neon/RainbowColor.h"
#include "game/run/session/SurvivorAudio.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorItemViews.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <array>
#include <cmath>

// レベルアップの、上がった瞬間の演出・札の画面・選ぶところ。

namespace gameplay {

namespace {
/// @brief 輪が広がる秒と、敵を押し返す半径・強さ。
constexpr float kBurstSeconds = 0.8f;
constexpr float kPushRadius = 5.5f;
constexpr float kPushPower = 0.8f;
/// @brief 輪の線の数・床からの高さ。
constexpr int kBurstSides = 48;
constexpr float kBurstHeight = -0.3f;
/// @brief 決めてから閉じるまでの秒（選んだ札が自機へ吸い込まれる）。
constexpr float kCloseSeconds = 0.24f;
/// @brief 覚醒の手前の札の金色。
constexpr myEngine::Vector4 kAwakenColor{1.9f, 1.5f, 0.4f, 1.0f};

/// @brief 広がる輪1つ：広がりきったときの半径・線の太さ・光の色。
/// rainbowBrightness が0より大きい輪は、虹色が入のときに色の代わりに輪のまわりで虹色に流れる（その明るさ）。
struct BurstRing {
    float radius;
    float width;
    myEngine::Vector3 color;
    float rainbowBrightness = 0.0f;
};

// 水色（虹色が入なら虹色）の大きな輪と、少し遅れて広がる白い輪。
constexpr std::array<BurstRing, 2> kBurstRings{{{7.0f, 0.16f, {0.55f, 1.5f, 2.4f}, 2.2f}, {4.6f, 0.08f, {1.6f, 1.7f, 1.8f}}}};
// 虹色の輪の色が、輪のまわりで何周するかと、広がる間に色が回る量（周）。
constexpr float kBurstRainbowWaves = 2.0f;
constexpr float kBurstRainbowTurn = 0.6f;
// 虹色の濃さ（1 で原色）。
constexpr float kBurstRainbowSaturation = 0.85f;
} // namespace

void SurvivorLevelUp::Add(int count)
{
    pending_ += count;
    Request();
}

void SurvivorLevelUp::Request()
{
    if (open_ || IsWaiting()) {
        return;
    }
    if (!UsesEffect()) {
        Open();
        return;
    }
    delay_ = (std::max)(0.01f, config_.hud.levelUpSlow);
    burstAge_ = 0.0f;
    burstAt_ = world_.resources.player_->GetWorldPosition();
    ++bursts_;
    audio_.Play("evolve");
    PushEnemies();
}

void SurvivorLevelUp::PushEnemies()
{
    for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (!enemy || enemy->IsDead() || enemy->IsRunResource()) {
            continue;
        }
        const myEngine::Vector3 position = enemy->GetWorldPosition();
        const myEngine::Vector3 away{position.x - burstAt_.x, position.y - burstAt_.y, 0.0f};
        const float distance = myEngine::Length(away);
        if (distance <= kPushRadius + enemy->GetRadius()) {
            enemy->ApplyKnockback(distance > 0.001f ? away : myEngine::Vector3{1.0f, 0.0f, 0.0f}, kPushPower);
            ++pushed_;
        }
    }
}

void SurvivorLevelUp::Open()
{
    offers_ = hero_.Build().RollLevelUp(random_);
    if (offers_.empty()) {
        // 全部そろったら、選ぶ物は無い（レベルは上がるが止めない）。
        pending_ = 0;
        Close();
        return;
    }
    open_ = true;
    audio_.Play("ui_click");
    if (config_.hud.levelUpScreen) {
        screen_.Open(BuildScreenView(), hero_, cards_.PrimaryIcon());
    } else {
        pages_.Open(*this);
    }
}

void SurvivorLevelUp::Close()
{
    open_ = false;
    pages_.Close(*this);
}

void SurvivorLevelUp::OpenIfPending()
{
    if (pending_ > 0) {
        Open();
    }
}

void SurvivorLevelUp::Interrupt()
{
    Close();
    delay_ = 0.0f;
}

void SurvivorLevelUp::Choose(size_t index)
{
    if (!open_ || index >= offers_.size()) {
        return;
    }
    const SurvivorOffer offer = offers_[index];
    const std::string name = hero_.Build().OfferName(offer);
    log_.push_back(std::to_string(state_.level - pending_ + 1) + ":" + name);
    // 演出を使うときは、選んだ札が自機へ吸い込まれるので、名前の文字は出さない。
    if (!UsesEffect()) {
        world_.gameplayHud->ShowCallout(name, 0.9f);
    }
    hero_.Take(offer);
    pending_ = (std::max)(0, pending_ - 1);
    Close();
    OpenIfPending();
}

void SurvivorLevelUp::UpdateMoment(float dt, bool paused)
{
    if (burstAge_ >= 0.0f) {
        burstAge_ += dt;
        if (burstAge_ > kBurstSeconds) {
            burstAge_ = -1.0f;
        }
    }
    if (!IsWaiting() || paused) {
        return;
    }
    delay_ -= dt;
    if (delay_ <= 0.0f) {
        delay_ = 0.0f;
        // 倒れた後は開かない。
        if (!world_.resources.player_->IsDead()) {
            OpenIfPending();
        }
    }
}

void SurvivorLevelUp::Update(float dt)
{
    if (!config_.hud.levelUpScreen) {
        pages_.ReadInput();
        return;
    }
    if (const int picked = screen_.Update(dt, 1); picked >= 0 && open_) {
        Choose(static_cast<size_t>(picked));
    }
}

SurvivorLevelUpScreen::View SurvivorLevelUp::BuildScreenView() const
{
    SurvivorLevelUpScreen::View view;
    // 一度に2つ以上上がったときは、選んでいる方のレベルを出す。
    view.level = state_.level - (std::max)(0, pending_ - 1);
    view.pending = pending_;
    view.closeSeconds = UsesEffect() ? kCloseSeconds : 0.0f;
    view.anchor = world_.gameplayHud->WorldToScreen(world_.resources.player_->GetWorldPosition());
    for (const SurvivorOffer& offer : offers_) {
        view.cards.push_back(cards_.OfferCard(offer));
    }
    view.groups = cards_.OwnedGroups();
    return view;
}

SurvivorItemScreen::View SurvivorLevelUp::BuildView() const
{
    // ショップと同じ画面の形で、3つを無料で並べる。数字キー 1〜3 でも選べる（HandleKeys）。
    SurvivorItemScreen::View view = itemviews::BuildHero(config_, hero_, *world_.resources.player_, state_.points);
    view.title = "レベル " + std::to_string(state_.level) + "　─　強化を1つ選ぶ";
    view.help = "クリック（または 1〜3）で選ぶ　／　技の強化は3段目で覚醒（挙動が変わる）" +
                (pending_ > 1 ? "　／　あと " + std::to_string(pending_ - 1) + " 回選べる" : std::string());
    view.gridTitle = "選べる強化";
    for (size_t i = 0; i < offers_.size(); ++i) {
        SurvivorItemScreen::Item item = itemviews::OfferItem(hero_, offers_[i], static_cast<int>(i));
        const bool awaken = hero_.Build().Awakens(offers_[i]);
        if (awaken) {
            item.color = kAwakenColor;
        }
        item.count = static_cast<int>(i) + 1;
        item.title = std::to_string(i + 1) + "：" + item.title + (awaken ? "　覚醒" : "");
        item.actions = "クリック：選ぶ";
        view.grid.push_back(item);
    }
    return view;
}

void SurvivorLevelUp::HandleEvent(const SurvivorItemScreen::Event& event, const SurvivorItemScreen::Item* source)
{
    if (event.type == SurvivorItemScreen::EventType::Click && source && source->kind == itemviews::kOfferKind) {
        Choose(static_cast<size_t>(source->id));
    }
}

bool SurvivorLevelUp::HandleKeys(myEngine::Input& input)
{
    for (size_t i = 0; i < offers_.size(); ++i) {
        if (input.IsKeyTriggered(static_cast<uint8_t>(DIK_1 + i))) {
            Choose(i);
            return true;
        }
    }
    return false;
}

void SurvivorLevelUp::QueueBurst(myEngine::NeonGridRenderer& renderer) const
{
    if (burstAge_ < 0.0f) {
        return;
    }
    const float t = (std::min)(1.0f, burstAge_ / kBurstSeconds);
    const float wide = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    const float light = (1.0f - t) * (1.0f - t);
    for (const BurstRing& ring : kBurstRings) {
        const float radius = ring.radius * wide;
        const myEngine::Vector4 color{ring.color.x * light, ring.color.y * light, ring.color.z * light, 1.0f};
        const auto at = [&](int n) {
            const float angle = myEngine::kTwoPi * static_cast<float>(n) / kBurstSides;
            return burstAt_ + myEngine::Vector3{std::cos(angle) * radius, std::sin(angle) * radius, kBurstHeight};
        };
        for (int n = 0; n < kBurstSides; ++n) {
            if (ring.rainbowBrightness <= 0.0f || !config_.hud.levelUpRainbow) {
                renderer.QueueLine(at(n), at(n + 1), ring.width, color);
                continue;
            }
            const float hue = kBurstRainbowWaves * static_cast<float>(n) / kBurstSides + kBurstRainbowTurn * t;
            const myEngine::Vector3 rgb = RainbowColor(hue, kBurstRainbowSaturation) * (ring.rainbowBrightness * light);
            renderer.QueueLine(at(n), at(n + 1), ring.width, {rgb.x, rgb.y, rgb.z, 1.0f});
        }
    }
}

} // namespace gameplay
