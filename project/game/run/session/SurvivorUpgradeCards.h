#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/SurvivorOffer.h"
#include "game/ui/session/SurvivorLevelUpScreen.h"
#include <string>
#include <vector>

namespace gameplay {
class NeonMenuKit;
class SurvivorHero;

/// @brief 強化の画面・持ち物の画面・止める画面・結果の画面に出す、札と持ち物の枠の中身を、今の機体の組み立てから作る。
class SurvivorUpgradeCards {
public:
    using Card = SurvivorLevelUpScreen::Card;
    using Group = SurvivorLevelUpScreen::Group;

    SurvivorUpgradeCards(const survivor::SpawnConfig& config, const SurvivorHero& hero) : config_(config), hero_(hero) {}

    /// @brief 選べる強化1つの札。
    Card OfferCard(const SurvivorOffer& offer) const;
    /// @brief 持っている物全部の札（Tab の画面）。今の効き目を出す。
    std::vector<Card> OwnedCards() const;
    /// @brief 持っている物の枠：主武器・Q、副武器、パーク、専用の順。空いている枠も入れる。
    std::vector<Group> OwnedGroups() const;
    /// @brief 主武器のアイコンの名前。
    std::string PrimaryIcon() const;
    /// @brief 持ち物の枠を kit に積む（右上から右寄せ。top は1段目の中心）。oneRow なら、空の枠を出さずに2段へ詰める。
    void QueueGear(NeonMenuKit& kit, float top, bool oneRow) const;

private:
    Card FillerCard(const SurvivorOffer& offer) const;

    const survivor::SpawnConfig& config_;
    const SurvivorHero& hero_;
};
} // namespace gameplay
