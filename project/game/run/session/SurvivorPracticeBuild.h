#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include <functional>

namespace gameplay {
class SurvivorHero;

/// @brief 試す場（F4）の窓の、機体・技の強化・副武器・パークを選ぶ所を描く。機体を替えたら真。的と威力の数字は SurvivorPractice。
/// @param chooseHero 機体を替える（強化・副武器・パークは0からになる）。
/// @note ImGui の無い構成では何もしない。
bool DrawPracticeBuild(const survivor::SpawnConfig& config, SurvivorHero& hero, const std::function<void(size_t index)>& chooseHero);
} // namespace gameplay
