#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"

namespace myEngine {
class NeonGridRenderer;
}

namespace gameplay {
class SurvivorCinematic;
struct SurvivorRunState;

/// @brief 宿敵（ボス）を出す・攻撃の調整を渡す・倒れたときに止める。戦っているかと、出た時刻・倒した時刻を持つ。
/// @note 宿敵の動きと攻撃そのものは Enemy と RivalBossCombat。登場と撃破の見せ方は SurvivorCinematic。
class SurvivorRival {
public:
    SurvivorRival(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state, SurvivorCinematic& cinematic)
        : world_(world), config_(config), state_(state), cinematic_(cinematic)
    {
    }

    /// @brief 自機から最も遠い候補の位置に出し、登場の演出を始める。
    void Spawn();
    /// @brief 倒れた宿敵を止め、撃破の演出を始める。戦っていなければ何もしない。
    void Defeat();
    /// @brief 誘導弾と突進の調整を渡し、突進している間のゆれと火花を出す。
    void UpdateAttacks(float dt);
    /// @brief 突進の道筋に、点滅する赤い警告の線を積む。
    void QueueDashWarning(myEngine::NeonGridRenderer& renderer) const;
    /// @brief 出ていない・倒していない状態へ戻す（ステージの始め）。
    void Reset();
    /// @brief 出さずに倒したことにする（画面の出入りの確認用）。
    void MarkDefeated()
    {
        spawned_ = defeated_ = true;
    }

    /// @brief 戦っているか。
    bool IsActive() const
    {
        return active_;
    }
    bool IsSpawned() const
    {
        return spawned_;
    }
    bool IsDefeated() const
    {
        return defeated_;
    }
    /// @brief 出た・倒した区画の時刻（秒）。まだなら負。
    float GetSpawnedAt() const
    {
        return spawnedAt_;
    }
    float GetDefeatedAt() const
    {
        return defeatedAt_;
    }

private:
    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    SurvivorCinematic& cinematic_;
    bool active_ = false;
    bool spawned_ = false;
    bool defeated_ = false;
    float spawnedAt_ = -1.0f;
    float defeatedAt_ = -1.0f;
};
} // namespace gameplay
