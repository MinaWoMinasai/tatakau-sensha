#pragma once
#include "game/run/session/SurvivorEliteKinds.h"
#include <functional>
#include <optional>
#include <utility>

namespace myEngine {
class NeonGridRenderer;
}

namespace gameplay {

/// @brief 途中から出る特別な敵（ばらばらに飛ぶ三角・回復・ワープ・地雷）を湧かせ、行動させる。種類ごとの中身は SurvivorEliteKinds.cpp。
class SurvivorElites {
public:
    using Numbers = survivor::SpawnConfig::EliteConfig;
    /// @brief 湧く位置を探す。見つからなければ空。
    using FindPositionFunction = std::function<std::optional<myEngine::Vector3>()>;
    /// @brief 敵の形を1つ湧かせる。湧けたら真。
    using SpawnFunction = std::function<bool(const char* prefab, const myEngine::Vector3& position)>;

    SurvivorElites(GameWorld& world, std::mt19937& random, FindPositionFunction findPosition, SpawnFunction spawn)
        : world_(world), random_(random), findPosition_(std::move(findPosition)), spawn_(std::move(spawn))
    {
    }

    /// @brief ステージの始めに、湧く時刻を入れ直す。
    void Reset(const Numbers& numbers);
    /// @brief 寄ってくる三角を、ばらばらな軌道にする。
    void MakeErratic(const Numbers& numbers, ExpEnemy& enemy);
    /// @brief 広がる輪を進める。
    void UpdateRings(float dt);
    /// @brief 足りない種類を湧かせ、役割ごとの行動をさせる。elapsed は区画の時計。
    void Update(const Numbers& numbers, float dt, float elapsed);
    /// @brief 回復と爆発の広がる輪、地雷の範囲の輪を積む。
    void Queue(const Numbers& numbers, float elapsed, myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraForward) const;

    const SurvivorEliteStats& GetStats() const
    {
        return stats_;
    }

private:
    void SpawnDue(const Numbers& numbers, float elapsed);
    void Spawn(const Numbers& numbers, size_t index);
    void PlaceMines(const Numbers& numbers, const std::vector<myEngine::Vector3>& positions);
    /// @brief 役割を持って生きている敵の数。
    int CountAlive(ExpEnemy::SurvivorRole role) const;

    GameWorld& world_;
    std::mt19937& random_;
    FindPositionFunction findPosition_;
    SpawnFunction spawn_;
    // 種類ごとの、次に湧く時刻と、初めて出たことを知らせたか（並びは EliteUnits と同じ）。
    std::array<float, 3> next_{};
    std::array<bool, 3> announced_{};
    std::vector<SurvivorEliteRing> rings_;
    SurvivorEliteStats stats_{};
};

} // namespace gameplay
