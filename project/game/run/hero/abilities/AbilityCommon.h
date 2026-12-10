#pragma once
// 技の1種1ファイル（BurstGun.cpp など）が共通で使う物（敵・弾・自機・描き方）。
#include "game/enemy/actor/Enemy.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/run/hero/abilities/AbilityBehavior.h"
#include "game/session/GameWorld.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>
#include <vector>
