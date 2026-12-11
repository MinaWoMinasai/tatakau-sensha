#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"
#include <functional>
#include <random>

namespace gameplay {
class EnemySeparation;
class SurvivorAudio;
class SurvivorCinematic;
class SurvivorHealPickups;
class SurvivorHero;
class SurvivorHeroRoster;
class SurvivorHeroSelect;
class SurvivorHintBanner;
class SurvivorInventory;
class SurvivorItemPages;
class SurvivorLevelUp;
class SurvivorNeonLook;
class SurvivorPauseMenu;
class SurvivorPickups;
class SurvivorResultScreen;
class SurvivorRival;
class SurvivorRunHud;
class SurvivorRunRecorder;
class SurvivorSpawner;
class SurvivorTuning;
class SurvivorTutorial;
class SurvivorUpgradeScreen;
class SurvivorWaveShop;
struct SurvivorRunState;
struct SurvivorTestOptions;

/// @brief 無限の場を動かす部品を、まとめて指す。確認用のクラス（自動確認・画面の出入りの確認）だけが使う。
/// @note 確認は、遊ぶ側のほとんど全部を見たり動かしたりするので、まとめて渡す。遊ぶ側のクラスには、要る部品だけを1つずつ渡すこと。
struct SurvivorRunParts {
    GameWorld& world;
    survivor::SpawnConfig& config;
    SurvivorRunState& state;
    std::mt19937& random;
    SurvivorTestOptions& options;
    SurvivorHero& hero;
    SurvivorHeroRoster& roster;
    SurvivorRival& rival;
    SurvivorSpawner& spawner;
    SurvivorPickups& pickups;
    SurvivorHealPickups& heals;
    EnemySeparation& separation;
    SurvivorNeonLook& look;
    SurvivorCinematic& cinematic;
    SurvivorHintBanner& hints;
    SurvivorRunHud& hud;
    SurvivorAudio& audio;
    SurvivorRunRecorder& recorder;
    SurvivorItemPages& pages;
    SurvivorUpgradeScreen& upgradeScreen;
    SurvivorLevelUp& levelUp;
    SurvivorInventory& inventory;
    SurvivorWaveShop& shop;
    SurvivorHeroSelect& heroSelect;
    SurvivorTutorial& tutorial;
    SurvivorTuning& tuning;
    SurvivorPauseMenu& pause;
    SurvivorResultScreen& result;
    /// @brief ゲームを止めているか。
    std::function<bool()> isPaused;
    /// @brief 波を終える（ボスの波なら結果へ）。
    std::function<void()> finishWave;
};
} // namespace gameplay
