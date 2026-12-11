#include "game/run/session/SurvivorHeroSelect.h"
#include "Input.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorHeroRoster.h"
#include "game/run/session/SurvivorItemViews.h"

namespace gameplay {

using EventType = SurvivorItemScreen::EventType;
using Zone = SurvivorItemScreen::Zone;

namespace {
// ボタンの番号。
constexpr int kSortieButton = 0;
constexpr int kUnlockButton = 1;
constexpr myEngine::Vector4 kUsableColor{0.7f, 0.95f, 1.0f, 1.0f};
constexpr myEngine::Vector4 kLockedColor{0.45f, 0.5f, 0.58f, 1.0f};
} // namespace

void SurvivorHeroSelect::Open()
{
    if (config_.heroes.single) {
        StartSortie();
        return;
    }
    roster_.SelectCardOf(hero_.GetIndex());
    pages_.Open(*this);
}

void SurvivorHeroSelect::StartSortie()
{
    pages_.Close(*this);
    roster_.StartSortie(hero_.Hero().key);
}

void SurvivorHeroSelect::Choose(int index)
{
    if (index >= 0 && index != hero_.GetIndex()) {
        onChosen_(static_cast<size_t>(index));
    }
}

bool SurvivorHeroSelect::HandleKeys(myEngine::Input& input)
{
    if (!input.IsKeyTriggered(DIK_RETURN)) {
        return false;
    }
    StartSortie();
    return true;
}

void SurvivorHeroSelect::HandleEvent(const SurvivorItemScreen::Event& event, const SurvivorItemScreen::Item*)
{
    if (event.type == EventType::Press && event.source.zone == Zone::Button) {
        if (event.source.index == kSortieButton) {
            StartSortie();
            return;
        }
        Choose(roster_.UnlockCard());
    } else if (event.type == EventType::Click && (event.source.zone == Zone::Card || event.source.zone == Zone::Socket)) {
        Choose(roster_.SelectCard(event.source.index));
    } else {
        return;
    }
    pages_.Refresh();
}

void SurvivorHeroSelect::FillCard(SurvivorItemScreen::WeaponCard& card, size_t index) const
{
    const survivor::HeroDefinition& hero = config_.heroes.heroes[index];
    const bool unlocked = roster_.IsUnlocked(index);
    const bool candidate = roster_.IsCandidate(index);
    card.empty = false;
    card.name = hero.name + (static_cast<int>(index) == hero_.GetIndex() && unlocked ? "　（出撃する）" : "");
    card.stats = (unlocked    ? std::string("使える")
                  : candidate ? "解放 " + std::to_string(hero.unlockCost) + " ポイント"
                              : std::string("まだ解放できない")) +
                 "　　HP " + std::to_string(hero.maxHp) + "\n" +
                 (hero.ultimate.kind != survivor::AbilityKind::None ? "Q " + hero.ultimate.name : std::string());
    card.item.icon = itemviews::WeaponIcon(hero.primary);
    card.item.color = unlocked ? kUsableColor : kLockedColor;
    card.item.dim = !unlocked;
    card.item.title = hero.name;
    card.item.body = card.stats;
    card.item.actions = unlocked ? "クリック：この機体で出撃する" : candidate ? "クリックして「解放する」" : "";
}

SurvivorItemScreen::View SurvivorHeroSelect::BuildView() const
{
    const survivor::HeroSave& save = roster_.GetSave();
    SurvivorItemScreen::View view =
        itemviews::BuildBase("解放ポイント", "出撃のスコアから入る（倒れても入る）。機体の解放に使う。", save.points);
    view.title = "拠点　─　機体を選ぶ";
    view.help = "札をクリックで選ぶ　／　Enter で出撃　／　強化は残らない（毎回ゼロから）。残るのは機体の解放だけ";
    view.gridTitle = roster_.NextHeroText();
    view.showEmptyCells = false;
    // 左下：これまでの記録（出撃とクリアの回数、ボスを倒した機体の数）。
    view.shield.icon = itemviews::Icon("chip_morale");
    view.shield.color = kUsableColor;
    view.shield.title = "出撃 " + std::to_string(save.sorties) + "　クリア " + std::to_string(save.clears);
    view.shield.body = "ボスを倒した機体：" + std::to_string(save.cleared.size()) + "（初めて倒すと解放ポイントのボーナス）";
    const std::vector<int> order = roster_.CardOrder();
    std::string unlockText = "解放する";
    bool unlockEnabled = false;
    for (size_t c = 0; c < view.cards.size(); ++c) {
        if (c >= order.size()) {
            view.cards[c].name = " ";
            continue;
        }
        const size_t index = static_cast<size_t>(order[c]);
        FillCard(view.cards[c], index);
        // 選んでいる札が、解放できる機体なら「解放する」を押せる。
        view.cards[c].active = static_cast<int>(c) == roster_.GetCard();
        if (view.cards[c].active && !roster_.IsUnlocked(index)) {
            const survivor::HeroDefinition& hero = config_.heroes.heroes[index];
            unlockText += "：" + hero.name + " " + std::to_string(hero.unlockCost);
            unlockEnabled = roster_.IsCandidate(index) && save.points >= hero.unlockCost;
        }
    }
    view.buttons.push_back({"出撃：" + hero_.Hero().name + "（Enter）", kSortieButton, true});
    view.buttons.push_back({unlockText, kUnlockButton, unlockEnabled});
    return view;
}

} // namespace gameplay
