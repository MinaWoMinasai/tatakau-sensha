#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"
#include <optional>
#include <random>
#include <unordered_map>
#include <vector>

namespace gameplay {
class SurvivorHealPickups;
class SurvivorHero;
class SurvivorPickups;
class SurvivorRival;
struct SurvivorTestOptions;

/// @brief 自機を自動で動かす：敵を避けながら近い敵を撃ち、欠片と回復を拾い、囲まれかけたら必殺技を使う。
/// ダメージを受ける自動確認と、タイトルの後ろの見本が使う。
/// @note 人の遅れをまねる：0.2秒ごとに見て決め、決めた動きは次に見たときから始める。狙いは少しずれ、向きを変えるのに時間がかかる。
class SurvivorEvadingBot {
public:
    SurvivorEvadingBot(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRival& rival, const SurvivorHero& hero,
                       const SurvivorPickups& pickups, const SurvivorHealPickups& heals, SurvivorTestOptions& options)
        : world_(world), config_(config), rival_(rival), hero_(hero), pickups_(pickups), heals_(heals), options_(options)
    {
    }

    /// @brief 動きの乱数の種を入れる（湧きの乱数とは分ける）。
    void Seed(uint32_t seed)
    {
        random_.seed(seed);
    }

    /// @brief 宿敵が見えていれば、近くの図形より宿敵を狙う。
    void SetAimAtRival(bool on)
    {
        aimAtRival_ = on;
    }

    /// @brief 移動と照準を自機に入れる。
    void Drive(float dt);

private:
    /// @brief 見えている物1つ：敵・宿敵・敵の弾。
    struct Seen {
        float x, y, vx, vy, radius;
        /// @brief まっすぐ飛ぶ物（弾）。敵は自機を追ってくる。
        bool straight = false;
    };

    /// @brief 見まわした結果。
    struct View {
        std::vector<Seen> seen;
        /// @brief 近くの敵の数と、いちばん狙いたい敵の近さ。
        int close = 0;
        float bestThreat = 1.0e9f;
        /// @brief 近くの欠片と、HP が減っているときの近くの回復。
        std::vector<myEngine::Vector3> shards;
        std::optional<myEngine::Vector3> heal;
        float hpRatio = 1.0f;
    };

    void Think(const myEngine::Vector3& self);
    void LookAtEnemies(const myEngine::Vector3& self, View& view);
    /// @brief 宿敵と敵の弾を見る。宿敵が出ていなければ何もしない。
    void LookAtRival(const myEngine::Vector3& self, View& view);
    void LookAtPickups(const myEngine::Vector3& self, View& view) const;
    /// @brief いちばん良い向きを選ぶ。
    myEngine::Vector2 ChooseMove(const myEngine::Vector3& self, const View& view) const;
    /// @brief direction へ進み、途中で turn だけ曲がる道の悪さ（敵との近さ・部屋の端・拾える物）。
    float PathCost(const myEngine::Vector3& self, const View& view, const myEngine::Vector2& direction, float turn) const;
    /// @brief self から (x, y) まで進んだときの、拾える物へ近づいた良さ。
    float PickupGain(const myEngine::Vector3& self, const View& view, float x, float y) const;
    bool IsVisible(const myEngine::Vector3& at) const;
    /// @brief self から at への向きに、狙いのずれを足す。
    float AimAt(const myEngine::Vector3& self, const myEngine::Vector3& at);

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRival& rival_;
    const SurvivorHero& hero_;
    const SurvivorPickups& pickups_;
    const SurvivorHealPickups& heals_;
    SurvivorTestOptions& options_;
    std::mt19937 random_;
    bool aimAtRival_ = false;
    /// @brief 次に見るまでの秒。
    float think_ = 0.0f;
    // 今の移動と向き、次に見たときから始める移動と向き。
    myEngine::Vector2 move_{}, nextMove_{};
    float aim_ = 0.0f, wantedAim_ = 0.0f, nextAim_ = 0.0f;
    // 前に見た、敵と宿敵の位置（速さを測る）。
    std::unordered_map<uint64_t, myEngine::Vector2> positions_;
    myEngine::Vector2 rivalLast_{};
    bool rivalSeen_ = false;
};
} // namespace gameplay
