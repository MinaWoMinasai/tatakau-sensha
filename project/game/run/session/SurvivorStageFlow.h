#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"
#include <random>

namespace gameplay {
class SurvivorHealPickups;
class SurvivorHero;
class SurvivorLevelUp;
class SurvivorPickups;
class SurvivorRival;
class SurvivorRunHud;
class SurvivorSpawner;
class SurvivorWaveShop;
struct SurvivorRunState;

/// @brief 出撃の流れ：経験値とレベル、波（ステージ）の始めと終わり、ボスを倒した後。seconds 秒の波を count 回、そのあとボスの波。
/// @note 波の間に HP は戻らない（ショップの修理で治す）。波が無い設定（count が 0）では、ボスのステージだけになる。
class SurvivorStageFlow {
public:
    /// @brief 動かす部品。
    struct Targets {
        GameWorld& world;
        survivor::SpawnConfig& config;
        SurvivorRunState& state;
        SurvivorHero& hero;
        SurvivorRival& rival;
        SurvivorSpawner& spawner;
        SurvivorPickups& pickups;
        SurvivorHealPickups& heals;
        SurvivorLevelUp& levelUp;
        SurvivorWaveShop& shop;
        SurvivorRunHud& hud;
        std::mt19937& random;
    };

    explicit SurvivorStageFlow(const Targets& targets) : run_(targets) {}

    /// @brief stage 番目のステージの設定（終わる秒・宿敵を出すか）を入れる。
    void ApplySettings(int stage);
    /// @brief 拾った経験値とポイントを足し、必要な分が貯まるたびにレベルを上げる。
    void AddExperience(int amount);
    /// @brief 波の時間が終わった・ボスを倒した：落ちている欠片を拾ったことにし、敵と弾を片付け、ショップ（ボスの波なら結果）へ。
    void FinishWave();
    /// @brief 次のステージを、時計・湧き方・床の物を入れ直して始める。
    void StartNext();
    /// @brief ショップから、出撃を終えて結果へ行く。
    void Leave();
    /// @brief 倒した宿敵の位置に、経験値の欠片を落とす。
    void DropRivalExperience(const myEngine::Vector3& position);
    /// @brief 宿敵のポイントを足して、ステージを終える。
    void FinishRival();

private:
    /// @brief 終える波の記録を残す。
    void RecordWave();
    /// @brief 床の物・敵・弾・ダメージの数字を片付ける。
    void ClearField();

    Targets run_;
};
} // namespace gameplay
