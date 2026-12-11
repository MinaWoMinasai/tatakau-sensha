#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"
#include <functional>
#include <random>
#include <vector>

namespace myEngine {
class NeonGridRenderer;
}

namespace gameplay {
/// @brief 途中の回復。敵がまれに、中ボスは必ず、光るスパナを落とす。拾うと HP と傷が戻る。
/// @note 数が少ないので、欠片と同じく Object3d にはせず、ネオンの格子のパスに線として積む。
class SurvivorHealPickups {
public:
    struct Pickup {
        myEngine::Vector3 position{};
        float age = 0.0f;
        /// @brief 中ボスの物（大きく、多く回復し、消えない）。
        bool big = false;
    };
    /// @brief 落とした数・大きい物を落とした数・拾った数・回復した量。
    struct Stats {
        int dropped = 0;
        int bigDropped = 0;
        int collected = 0;
        int healed = 0;
    };
    /// @brief 拾ったときに呼ぶ。healed は実際に戻った HP、amount は回復の量。
    using CollectedFunction = std::function<void(int healed, int amount)>;

    SurvivorHealPickups(GameWorld& world, const survivor::SpawnConfig& config, std::mt19937& random) : world_(world), config_(config), random_(random) {}

    /// @brief 倒した敵の位置に、確率で（中ボスは必ず）落とす。chanceScale は落ちやすさの倍率。衝突処理の途中から呼ばれるので、列に足すだけ。
    void Drop(const myEngine::Vector3& position, bool midBoss, float chanceScale);
    /// @brief 決めた位置に置く（自動確認で見た目を確かめる）。
    void Place(const myEngine::Vector3& position, bool big)
    {
        pickups_.push_back({position, 0.0f, big});
    }
    /// @brief 自機へ寄せ、触れたら回復し、古い物を消す。dt は区画の時間、pullScale は寄ってくる距離の倍率。
    void Update(float dt, float pullScale, const CollectedFunction& onCollected);
    /// @brief スパナを光る線で積む。
    void Queue(myEngine::NeonGridRenderer& renderer) const;
    /// @brief position から maxDistance 以内で最も近いスパナがあれば、out に入れて真を返す。
    bool FindNearest(const myEngine::Vector3& position, float maxDistance, myEngine::Vector3& out) const;
    void Clear()
    {
        pickups_.clear();
    }
    void ResetStats()
    {
        stats_ = {};
    }

    const std::vector<Pickup>& GetPickups() const
    {
        return pickups_;
    }
    const Stats& GetStats() const
    {
        return stats_;
    }

private:
    void QueuePickup(myEngine::NeonGridRenderer& renderer, const Pickup& heal) const;

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    std::mt19937& random_;
    std::vector<Pickup> pickups_;
    Stats stats_{};
};
} // namespace gameplay
