#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "Struct.h"
#include <cstdint>
#include <vector>

class ExpEnemy;
class EnemyManager;
class Stage;

namespace gameplay {
/// @brief 敵どうしが重ならないように、近い組を押し離す。重いもの（大きいもの）ほど動かない。
/// @note 敵を升目に分けて、同じ升と隣の升の組だけを調べる。作業用の配列は、確保をくり返さないために持っておく。
class EnemySeparation {
public:
    /// @brief かかった時間と、押し合いの前に当たりの半径でも重なっていた組の数（塊の深さの目安）。自動確認が書き出す。
    struct Stats {
        uint64_t calls = 0;
        double seconds = 0.0;
        uint64_t deepPairs = 0;
        int deepPairsMax = 0;

        double AverageDeepPairs() const
        {
            return calls > 0 ? static_cast<double>(deepPairs) / static_cast<double>(calls) : 0.0;
        }
        double AverageMilliseconds() const
        {
            return calls > 0 ? seconds * 1000.0 / static_cast<double>(calls) : 0.0;
        }
    };

    /// @brief 止めるか（敵が多い場面の fps を、押し離しの有無で比べる確認用）。
    void SetEnabled(bool enabled)
    {
        enabled_ = enabled;
    }
    /// @brief 生きている敵を1回押し離す。壁や柱に入る押し離しはしない。
    void Apply(const EnemyManager& enemies, const Stage& stage, const survivor::SpawnConfig::SeparationConfig& config);
    void ResetStats()
    {
        stats_ = {};
    }
    const Stats& GetStats() const
    {
        return stats_;
    }

private:
    struct Item {
        ExpEnemy* enemy = nullptr;
        myEngine::Vector3 position{};
        myEngine::Vector3 push{};
        float radius = 0.0f;
        float mass = 1.0f;
        int64_t cell = 0;
    };

    /// @brief 生きている敵を集め、升の順に並べる。
    void Collect(const EnemyManager& enemies, float radiusScale);
    /// @brief 重なっている組の、それぞれが動く量を足す。
    void AccumulatePushes(float strength, float radiusScale);
    /// @brief 組 a・b（番号は indexA・indexB）が重なっていれば、押し戻す量を足す。当たりの半径でも重なっていたら真。
    bool PushApart(uint32_t indexA, uint32_t indexB, float strength, float radiusScale);
    /// @brief 使っている壁だけを集める（敵ごとに全部の升を調べると、敵の多い場面で重い）。
    void CollectWalls(const Stage& stage);
    bool HitsWall(const myEngine::Vector3& at, float radius) const;
    void Move(float maxPush);

    std::vector<Item> items_;
    std::vector<uint32_t> order_;
    std::vector<myEngine::OBB> walls_;
    float cellSize_ = 1.0f;
    bool enabled_ = true;
    Stats stats_;
};
} // namespace gameplay
