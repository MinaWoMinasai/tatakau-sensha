#pragma once
#include "game/editor/SurvivorTuningPanel.h"
#include <string>

#if defined(USE_IMGUI)
/// @brief 調整パネルの見出しごとの中身。どれも、値を変えたら true を返す。
namespace survivor::tuning {
/// @brief 秒を「分:秒」の文字にする。
std::string Clock(float seconds);

// EndlessTuning.cpp
/// @brief 無限の場のかんたん調整。速さ・湧き方・敵の固さ・大群・経験値・スパナを1か所にまとめる。
bool DrawEndless(SpawnConfig& config, const TuningSnapshot& snapshot, bool& timelineChanged);

// HeroTuning.cpp
/// @brief 技1つの値。種類ごとに使う値だけを並べる（AbilityInfo::numbers）。
bool DrawAbility(const char* label, AbilityDefinition& ability);
/// @brief 機体の値。変えるとすぐ今の機体に入れ直す（ショップの強化は掛け直す）。
bool DrawHeroes(SpawnConfig& config);
/// @brief 波・稼ぎ・体力の決まり・ショップの値。
bool DrawWavesAndShop(SpawnConfig& config);
/// @brief パーク：一覧の追加・複製・削除と、名前・説明・値段・段の上限・効き目。
bool DrawPerks(SpawnConfig& config);
/// @brief 副武器：段で変わらない値と、Lv1〜5 の表と、説明文。値の並びは SurvivorSubWeaponConfig.h の Fields。
bool DrawSubWeapons(SpawnConfig& config);
/// @brief 武器の値（カスタマイズシューティング、計画書 p3 の W11）。
bool DrawWeapons(SpawnConfig& config);

// EnemyTuning.cpp
/// @brief 群れと包囲の数の倍率。
bool DrawStages(SpawnConfig& config);
/// @brief ステージ2からの新しい敵。
bool DrawElites(SpawnConfig& config);
/// @brief 脅威の段階と宿敵。
bool DrawThreatAndRival(SpawnConfig& config, float elapsed);
/// @brief 湧き方。図形の生存数の目標は、点を直接いじり、曲線を下に描く。
bool DrawSpawns(SpawnConfig& config);
} // namespace survivor::tuning
#endif
