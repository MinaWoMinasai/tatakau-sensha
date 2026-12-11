#include "game/run/session/SurvivorHeroRoster.h"
#include "game/debug/MenuFlow.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include "game/ui/session/SurvivorItemScreen.h"
#include <algorithm>

// 機体の解放とセーブ。スコアから入る解放ポイントで機体を解放していく。

namespace gameplay {

using namespace survivorrun;

std::string SurvivorHeroRoster::SavePath() const
{
    return autoTest_ ? std::string(kAutoTestDirectory) + "/autotest_heroes.json" : std::string(kHeroSavePath);
}

void SurvivorHeroRoster::Load(bool autoTest)
{
    autoTest_ = autoTest;
    save_ = {};
    // 自動確認は毎回新しいセーブから始める（MYENGINE_SURVIVOR_KEEP_SAVE=1 なら前の回を読む）。タイトルの見本はセーブを読まない。
    wchar_t keep[4]{};
    const bool keepSave = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_KEEP_SAVE", keep, 4) > 0 && keep[0] == L'1';
    const bool fresh = world_.titleDemoController->IsTitleDemo() || (autoTest_ && !keepSave);
    std::string error;
    if (fresh || survivor::LoadHeroSave(SavePath(), save_, error)) {
        return;
    }
    if (!error.empty()) {
        // 壊れたセーブは消さずに名前を変えて残し、新しいセーブで始める。
        std::error_code ignored;
        std::filesystem::rename(SavePath(), SavePath() + ".broken", ignored);
        save_ = {};
    }
}

void SurvivorHeroRoster::Save()
{
    // 画面の出入りの確認では、遊んでいる人のセーブを書き換えない。
    if (world_.titleDemoController->IsTitleDemo() || menuflow::IsActive()) {
        return;
    }
    std::string error;
    if (!survivor::SaveHeroSave(SavePath(), save_, error)) {
        world_.gameplayHud->ShowCallout(error, 1.6f);
    }
}

bool SurvivorHeroRoster::IsUnlocked(size_t index) const
{
    return survivor::IsHeroUnlocked(save_, config_.heroes.heroes[index]);
}

bool SurvivorHeroRoster::IsCandidate(size_t index) const
{
    const std::vector<int> candidates = survivor::HeroUnlockCandidates(save_, config_.heroes.heroes);
    return std::find(candidates.begin(), candidates.end(), static_cast<int>(index)) != candidates.end();
}

size_t SurvivorHeroRoster::FindUsable(const std::string& key, bool allowLocked) const
{
    const auto& heroes = config_.heroes.heroes;
    const int found = survivor::FindHero(heroes, key);
    if (found >= 0 && (allowLocked || IsUnlocked(static_cast<size_t>(found)))) {
        return static_cast<size_t>(found);
    }
    for (size_t i = 0; i < heroes.size(); ++i) {
        if (IsUnlocked(i)) {
            return i;
        }
    }
    return 0;
}

std::vector<int> SurvivorHeroRoster::CardOrder() const
{
    std::vector<int> order;
    for (const bool unlocked : {true, false}) {
        for (size_t i = 0; i < config_.heroes.heroes.size(); ++i) {
            if (IsUnlocked(i) == unlocked) {
                order.push_back(static_cast<int>(i));
            }
        }
    }
    if (order.size() > SurvivorItemScreen::kWeaponCards) {
        order.resize(SurvivorItemScreen::kWeaponCards);
    }
    return order;
}

int SurvivorHeroRoster::SelectCard(int card)
{
    const std::vector<int> order = CardOrder();
    if (card < 0 || static_cast<size_t>(card) >= order.size()) {
        return -1;
    }
    card_ = card;
    const int index = order[static_cast<size_t>(card)];
    return IsUnlocked(static_cast<size_t>(index)) ? index : -1;
}

void SurvivorHeroRoster::SelectCardOf(int index)
{
    const std::vector<int> order = CardOrder();
    const auto card = std::find(order.begin(), order.end(), index);
    card_ = card != order.end() ? static_cast<int>(card - order.begin()) : 0;
}

int SurvivorHeroRoster::UnlockCard()
{
    const std::vector<int> order = CardOrder();
    if (card_ < 0 || static_cast<size_t>(card_) >= order.size()) {
        return -1;
    }
    const int index = order[static_cast<size_t>(card_)];
    const survivor::HeroDefinition& hero = config_.heroes.heroes[static_cast<size_t>(index)];
    if (survivor::IsHeroUnlocked(save_, hero) || !IsCandidate(static_cast<size_t>(index)) || save_.points < hero.unlockCost) {
        return -1;
    }
    save_.points -= hero.unlockCost;
    save_.unlocked.push_back(hero.key);
    Save();
    world_.gameplayHud->ShowCallout("解放した：" + hero.name, 1.4f);
    // 札の並びが変わるので、選び直す。
    SelectCardOf(index);
    return index;
}

void SurvivorHeroRoster::StartSortie(const std::string& heroKey)
{
    save_.selected = heroKey;
    ++save_.sorties;
    Save();
}

void SurvivorHeroRoster::Award(const std::string& heroKey, int score, bool boss)
{
    if (awarded_ || world_.titleDemoController->IsTitleDemo()) {
        return;
    }
    awarded_ = true;
    // 倒れてもクリアしても、そこまでのスコアが解放ポイントになる。
    gained_ = score;
    bonus_ = 0;
    if (boss) {
        ++save_.clears;
        if (std::find(save_.cleared.begin(), save_.cleared.end(), heroKey) == save_.cleared.end()) {
            save_.cleared.push_back(heroKey);
            bonus_ = static_cast<int>(config_.waves.scoreFirstClear);
        }
    }
    save_.points += gained_ + bonus_;
    Save();
}

void SurvivorHeroRoster::EnsurePoints(int points)
{
    save_.points = (std::max)(save_.points, points);
}

std::string SurvivorHeroRoster::NextHeroText() const
{
    const std::vector<int> candidates = survivor::HeroUnlockCandidates(save_, config_.heroes.heroes);
    if (candidates.empty()) {
        return "全部の機体を解放した";
    }
    // 候補のうち、一番安い機体までのあと。
    const auto cost = [this](int index) {
        return config_.heroes.heroes[static_cast<size_t>(index)].unlockCost;
    };
    const int best = *std::min_element(candidates.begin(), candidates.end(), [&](int a, int b) {
        return cost(a) < cost(b);
    });
    const std::string& name = config_.heroes.heroes[static_cast<size_t>(best)].name;
    const int left = cost(best) - save_.points;
    return left <= 0 ? name + " を拠点で解放できる" : name + " まで あと " + std::to_string(left);
}

} // namespace gameplay
