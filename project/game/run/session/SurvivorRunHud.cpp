#include "game/run/session/SurvivorRunHud.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorTutorial.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>

namespace gameplay {

using PlayerNumber = SurvivorPlayerNumbers::Kind;

namespace {
constexpr float kLabelSeconds = 0.1f;
constexpr float kPointSeconds = 0.5f;

std::unique_ptr<myEngine::TextLabel> MakeLabel(float size, const myEngine::Vector4& color, const myEngine::Vector2& position)
{
    myEngine::TextStyle style{};
    style.fontFamily = "Meiryo";
    style.fontSize = size;
    style.color = color;
    style.outlineThickness = 0;
    style.padding = 4;
    auto label = std::make_unique<myEngine::TextLabel>();
    label->Initialize(myEngine::SpriteCommon::GetInstance(), " ", style);
    label->SetPosition(position);
    return label;
}

/// @brief value を whole に対する割合（0〜1）にする。
float Ratio(int value, int whole)
{
    return (std::clamp)(static_cast<float>(value) / static_cast<float>((std::max)(1, whole)), 0.0f, 1.0f);
}
} // namespace

void SurvivorRunHud::CreateLabels()
{
    stageText_ = MakeLabel(22, {0.82f, 0.97f, 1.0f, 1.0f}, {24.0f, 16.0f});
    pointText_ = MakeLabel(20, {0.80f, 0.90f, 1.0f, 1.0f}, {24.0f, 48.0f});
    // 画面の左下から出す（右端からはみ出さないように）。
    ultimateText_ = MakeLabel(24, {1.0f, 0.62f, 0.30f, 1.0f}, {24.0f, 676.0f});
}

myEngine::InitializationTask SurvivorRunHud::BuildInitialization()
{
    for (auto numbers = damageNumbers_.BuildInitialization(); !numbers.Advance();) {
        co_await std::suspend_always{};
    }
    compactHud_.Initialize();
    co_await std::suspend_always{};
    for (auto numbers = playerNumbers_.BuildInitialization(); !numbers.Advance();) {
        co_await std::suspend_always{};
    }
    lastHpLost_ = world_.resources.player_->GetVitality().GetRecords().hpLost;
    ApplyConfig();
}

void SurvivorRunHud::ApplyConfig()
{
    const auto& from = config_.damageNumbers;
    SurvivorDamageNumbers::Config numbers;
    numbers.enabled = from.enabled;
    numbers.maxActive = from.maxActive;
    numbers.lifeSeconds = from.lifeSeconds;
    numbers.scale = from.scale;
    numbers.bigRatio = from.bigRatio;
    numbers.mergeSeconds = from.mergeSeconds;
    numbers.critScale = from.critScale;
    numbers.alpha = from.alpha;
    numbers.bigScale = from.bigScale;
    numbers.nearRadius = from.nearRadius;
    numbers.nearAlpha = from.nearAlpha;
    damageNumbers_.SetConfig(numbers);
}

void SurvivorRunHud::Update(float dt)
{
    damageNumbers_.Update(
        dt,
        [this](const myEngine::Vector3& position) {
            return world_.gameplayHud->WorldToScreen(position);
        },
        world_.resources.player_->GetWorldPosition());
    UpdateCompactHud(dt);
    UpdatePlayerNumbers(dt);
}

void SurvivorRunHud::UpdateCompactHud(float dt)
{
    if (!config_.hud.compact) {
        return;
    }
    const auto& player = *world_.resources.player_;
    SurvivorCompactHud::State state;
    state.anchor = world_.gameplayHud->WorldToScreen(player.GetWorldPosition());
    state.hpRatio = Ratio(player.GetHp(), player.GetMaxHp());
    state.woundRatio = Ratio(player.GetVitality().GetWound(), player.GetMaxHp());
    state.level = state_.level;
    const bool maxLevel = state_.level >= config_.maxLevel;
    state.expRatio =
        maxLevel ? 1.0f : static_cast<float>(state_.exp) / static_cast<float>((std::max)(1, config_.ExpToNextLevel(state_.level)));
    state.ultimateRatio = world_.actorNeonRenderer->GetUltimateRatio();
    state.highlightUltimate = tutorial_.WantsUltimateHighlight();
    if (rival_.IsActive()) {
        state.bossRatio = Ratio(world_.resources.enemy_->GetHp(), world_.resources.enemy_->GetMaxHp());
    } else if (!tutorial_.IsActive()) {
        state.secondsLeft = (std::max)(0.0f, config_.exitOpenSeconds - state_.elapsed);
    }
    state.scale = config_.hud.scale;
    state.offset = config_.hud.offset;
    state.topExpBar = config_.hud.topExpBar;
    state.levelUpRainbow = config_.hud.levelUpRainbow;
    compactHud_.Update(dt, state);
}

void SurvivorRunHud::UpdatePlayerNumbers(float dt)
{
    const auto& player = *world_.resources.player_;
    const uint64_t lost = player.GetVitality().GetRecords().hpLost;
    if (config_.hud.hurtNumbers && lost > lastHpLost_) {
        const int amount = static_cast<int>(lost - lastHpLost_);
        playerNumbers_.Spawn(PlayerNumber::Hurt, amount, static_cast<float>(amount) / static_cast<float>((std::max)(1, player.GetMaxHp())));
    }
    lastHpLost_ = lost;
    playerNumbers_.SetConfig({config_.hud.hurtScale, config_.hud.hurtEdge});
    playerNumbers_.Update(dt, world_.gameplayHud->WorldToScreen(player.GetWorldPosition()));
}

void SurvivorRunHud::ShowHeal(int amount, const std::string& text)
{
    if (!config_.hud.hurtNumbers) {
        world_.gameplayHud->ShowCallout(text, 0.7f);
        return;
    }
    const int maxHp = (std::max)(1, world_.resources.player_->GetMaxHp());
    playerNumbers_.Spawn(PlayerNumber::Heal, amount, static_cast<float>(amount) / static_cast<float>(maxHp));
}

bool SurvivorRunHud::ShowRevived()
{
    if (!config_.hud.hurtNumbers) {
        return false;
    }
    const auto& player = *world_.resources.player_;
    playerNumbers_.Spawn(PlayerNumber::Revive, player.GetHp(),
                         static_cast<float>(player.GetHp()) / static_cast<float>((std::max)(1, player.GetMaxHp())));
    return true;
}

std::string SurvivorRunHud::StageText() const
{
    // 波が無い（1つのステージ）ときは「ステージ」と出す。
    std::ostringstream text;
    text << (config_.waves.count == 0       ? std::string("ステージ")
             : IsBossStage(config_, state_) ? std::string("ボスの波")
                                            : "波 " + std::to_string(state_.stage + 1) + "/" + std::to_string(config_.waves.count))
         << "   ";
    if (rival_.IsActive()) {
        const auto& rival = *world_.resources.enemy_;
        text << "   ボス " << (std::max)(0, rival.GetHp() * 100 / (std::max)(1, rival.GetMaxHp())) << "%";
    } else {
        text << (config_.rival.enabled ? "   ボスまで " : "   波の終わりまで ")
             << survivorrun::Clock(config_.exitOpenSeconds - state_.elapsed);
    }
    return text.str();
}

void SurvivorRunHud::RefreshLabels()
{
    stageText_->SetText(StageText());
    const std::string ultimate = hero_.DescribeHeroAbilities();
    ultimateText_->SetText(ultimate.empty() ? std::string(" ") : ultimate);
}

void SurvivorRunHud::UpdateLabels(float dt)
{
    pointWait_ = (std::max)(0.0f, pointWait_ - dt);
    if (state_.points != pointsShown_ && pointWait_ <= 0.0f) {
        pointText_->SetText("レベルポイント " + std::to_string(state_.points));
        pointsShown_ = state_.points;
        pointWait_ = kPointSeconds;
    }
    labelWait_ -= dt;
    if (labelWait_ <= 0.0f) {
        labelWait_ = kLabelSeconds;
        RefreshLabels();
    }
}

void SurvivorRunHud::DrawStatus()
{
    // ダメージの数字は、HUD の文字より下に描く。
    damageNumbers_.Draw();
    if (config_.hud.compact) {
        compactHud_.Draw();
        return;
    }
    stageText_->Draw();
    pointText_->Draw();
    ultimateText_->Draw();
}

void SurvivorRunHud::DrawPlayerNumbers()
{
    if (config_.hud.hurtNumbers) {
        playerNumbers_.Draw();
    }
}

} // namespace gameplay
