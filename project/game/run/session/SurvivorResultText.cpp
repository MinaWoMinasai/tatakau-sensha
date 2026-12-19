#include "game/run/session/SurvivorResultText.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorHeroRoster.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorWaveShop.h"
#include "game/session/GameplaySystems.h"
#include "game/ui/SolidSprite.h"
#include <sstream>

namespace gameplay {

namespace {
/// @brief パークの名前を、この数ごとに改行する。
constexpr int kPerksPerLine = 4;

std::unique_ptr<myEngine::TextLabel> MakeLabel(float size, const myEngine::Vector4& color, const myEngine::Vector2& position)
{
    myEngine::TextStyle style{};
    style.fontFamily = "Meiryo";
    style.fontSize = size;
    style.color = color;
    style.outlineThickness = 2;
    style.padding = 4;
    auto label = std::make_unique<myEngine::TextLabel>();
    label->Initialize(myEngine::SpriteCommon::GetInstance(), " ", style);
    label->SetPosition(position);
    return label;
}
} // namespace

void SurvivorResultText::CreateUi()
{
    panel_ = MakeSolidSprite({240.0f, 205.0f}, {800.0f, 500.0f}, {0.01f, 0.03f, 0.05f, 0.82f});
    text_ = MakeLabel(24, {0.86f, 0.97f, 1.0f, 1.0f}, {290.0f, 225.0f});
    menu_ = MakeLabel(28, {0.48f, 1.0f, 0.66f, 1.0f}, {290.0f, 612.0f});
}

std::string SurvivorResultText::PerkNames() const
{
    const SurvivorHeroBuild& build = hero_.Build();
    std::string names;
    int owned = 0;
    for (size_t i = 0; i < build.Perks().size(); ++i) {
        if (build.PerkTier(i) > 0) {
            names += (owned == 0 ? "" : owned % kPerksPerLine == 0 ? "\n　　　　　　　" : "・") + build.Perks()[i].name;
            ++owned;
        }
    }
    return owned > 0 ? names : std::string("なし");
}

void SurvivorResultText::Refresh(int selection, const SurvivorScore& score)
{
    const auto& player = *world_.resources.player_;
    const std::string killer =
        player.GetVitality().GetRecords().lastHit.empty() ? std::string("不明") : player.GetVitality().GetRecords().lastHit;
    std::ostringstream text;
    text << "機体　　　　　" << hero_.Hero().name << "\n"
         << "進んだ所　　　"
         << (IsBossStage(config_, state_) ? std::string("ボスの波")
                                          : "波 " + std::to_string(state_.stage + 1) + "/" + std::to_string(config_.waves.count))
         << (score.boss ? "　ボス撃破" : "") << "　　時間 " << survivorrun::Clock(state_.elapsed) << "\n"
         << (state_.cleared ? std::string() : "死因　　　　　" + killer + "\n") << "撃破　　　　　"
         << world_.combatFlow->GetDefeatedEnemies() << "　　受けたダメージ " << player.GetVitality().GetRecords().damageTaken << "　　修理 "
         << shop_.GetStats().repairs << " 回\n"
         << "強化の段　　　主武器 " << hero_.Build().UpgradeTier(0) << "・Q " << hero_.Build().UpgradeTier(survivor::kUltimateTarget)
         << "\n"
         << "パーク　　　　" << PerkNames() << "\n"
         << "スコア　　　　進んだ波 " << score.waves << " × " << config_.waves.scorePerWave << "　＋　稼いだポイント " << score.points
         << " × " << config_.waves.scorePerPoint << "　＋　ボス " << (score.boss ? config_.waves.scoreBoss : 0.0f) << "\n"
         << "　　　　　　　＝ " << score.total << "\n"
         << "解放ポイント　+" << roster_.GetGained()
         << (roster_.GetBonus() > 0 ? "（初クリア +" + std::to_string(roster_.GetBonus()) + "）" : std::string()) << "　　合計 "
         << roster_.GetSave().points << "\n"
         << "次の機体　　　" << roster_.NextHeroText();
    text_->SetText(text.str());
    menu_->SetText(std::string(selection == 0 ? "> " : "   ") + "もう1回（R）\n" + (selection == 1 ? "> " : "   ") + "タイトルへ");
}

void SurvivorResultText::Draw()
{
    myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::BlendMode::Normal);
    panel_->Draw();
    text_->Draw();
    menu_->Draw();
}

} // namespace gameplay
