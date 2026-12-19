#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/SurvivorOffer.h"
#include "game/ui/session/SurvivorItemScreen.h"
#include <string>
#include <vector>

class Player;

namespace gameplay {
class SurvivorHero;

/// @brief アイコン中心の画面（SurvivorItemScreen）の中身を作る、画面どうしで共通の部品。
namespace itemviews {
/// @brief 並んでいる強化・品物のマスの種類（SurvivorItemScreen::Item::kind）。id は並びの番号。
inline constexpr int kOfferKind = 1;

/// @brief アイコンの名前から画像の場所を作る。
std::string Icon(const std::string& name);
/// @brief 武器の絵。絵の無い武器（設定で足した物）は単発の砲の絵にする。
std::string WeaponIcon(const std::string& key);
/// @brief 読み込んでおくアイコンの画像の場所。
std::vector<std::string> IconPaths();
/// @brief 上の列にポイントだけを入れた、画面の土台。
SurvivorItemScreen::View BuildBase(const std::string& pointTitle, const std::string& pointText, int points);
/// @brief 機体の今の組み立て（左の3枚に技の段・副武器・パーク、左下に HP と Q）を入れた画面の土台。
SurvivorItemScreen::View BuildHero(const survivor::SpawnConfig& config, const SurvivorHero& hero, const Player& player, int points);
/// @brief 並んでいる強化1つのマス。色は種類ごと（覚醒の手前は金色）。id は並びの番号。
SurvivorItemScreen::Item OfferItem(const SurvivorHero& hero, const SurvivorOffer& offer, int id);
} // namespace itemviews
} // namespace gameplay
