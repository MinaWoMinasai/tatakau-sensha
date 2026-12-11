#pragma once
#include "game/exp/ExpEnemy.h"
#include "game/run/SurvivorSpawnConfig.h"
#include <memory>
#include <random>
#include <vector>

namespace gameplay {
struct GameWorld;

/// @brief 特別な敵（回復・ワープ・地雷）の行動の回数。自動確認・記録・音に使う。
struct SurvivorEliteStats {
    int erratic = 0;
    std::array<int, 3> spawned{};
    int heals = 0;
    int healedHp = 0;
    int warps = 0;
    int minesLaid = 0;
    int mineExplosions = 0;
    int mineHits = 0;
};

/// @brief 広がって消える輪（回復の波と、地雷の爆発）。
struct SurvivorEliteRing {
    myEngine::Vector3 position{};
    float age = 0.0f;
    float radius = 1.0f;
    myEngine::Vector4 color{};
};

/// @brief 特別な敵が行動するときに使う物。
struct SurvivorEliteScene {
    GameWorld& world;
    const survivor::SpawnConfig::EliteConfig& numbers;
    std::mt19937& random;
    SurvivorEliteStats& stats;
    std::vector<SurvivorEliteRing>& rings;
    /// @brief 行動を始める前にいた敵。行動の途中で足しても増えない。
    const std::vector<ExpEnemy*>& enemies;
    myEngine::Vector3 player{};
    /// @brief 新しく置く地雷の位置。全員の行動が終わってから置く。
    std::vector<myEngine::Vector3> newMines;
};

/// @brief 役割を持つ敵の行動の共通の型。敵（ExpEnemy）には役割と時間だけを持たせ、動きの中身はここに書く。
/// 種類を足すとき：SurvivorEliteKinds.cpp にクラスを1つ足し、MakeEliteActions の表に並べる。
class SurvivorEliteAction {
public:
    virtual ~SurvivorEliteAction() = default;
    virtual ExpEnemy::SurvivorRole GetRole() const = 0;
    /// @brief 1回の更新。timer は、前にこの敵の時間を0に戻してからの秒。
    virtual void Act(SurvivorEliteScene& scene, ExpEnemy& enemy, float timer) const = 0;
};

/// @brief 時間で湧く、特別な敵の種類。地雷は敵が置く物なので、こちらではなく SurvivorEliteAction だけを継ぐ。
class SurvivorEliteUnit : public SurvivorEliteAction {
public:
    struct Schedule {
        /// @brief 最初に出る秒、湧く間隔（秒）、同時に出る上限。
        float first = 0.0f;
        float interval = 0.0f;
        int maxAlive = 0;
    };

    struct Body {
        const char* shape = "";
        /// @brief 初めて出たときに知らせる名前。
        const char* name = "";
        myEngine::Vector4 color{};
        float hpScale = 1.0f;
        float chaseAcceleration = 0.0f;
        float chaseSpeed = 0.0f;
    };

    virtual Schedule GetSchedule(const survivor::SpawnConfig::EliteConfig& numbers) const = 0;
    virtual Body GetBody(const survivor::SpawnConfig::EliteConfig& numbers) const = 0;
};

/// @brief 湧く種類の一覧（回復・ワープ・地雷をまく の順）。
const std::vector<std::unique_ptr<SurvivorEliteUnit>>& EliteUnits();
/// @brief 役割に合う行動。役割が無ければ nullptr。
const SurvivorEliteAction* FindEliteAction(ExpEnemy::SurvivorRole role);
/// @brief 置かれた地雷の色。
myEngine::Vector4 EliteMineColor();

} // namespace gameplay
