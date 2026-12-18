#pragma once
#include "Struct.h"
#include "game/run/SurvivorShardRules.h"
#include <cstdint>
#include <random>
#include <vector>

namespace myEngine {
class NeonGridRenderer;
}

namespace gameplay {
/// @brief 経験値の欠片。撃破で落とし、少し待ってから、回収範囲に入ると自機へ吸い寄せ、触れると拾う。
/// 止まっている近い欠片同士はくっつき、量に応じて段（白→緑→青→紫→金→虹）が上がる。
/// @note 数が多いので、1つずつの Object3d にはしない。ネオンの格子のパスに小さな塗りの多角形として積む。
class SurvivorPickups {
public:
    /// @brief 欠片の設定。値はワールド単位・秒。
    struct Config {
        float magnetRadius = 5.0f;
        float collectRadius = 1.2f;
        float pullAcceleration = 70.0f;
        float pullMaxSpeed = 28.0f;
        int valuePerShard = 30;
        size_t maxShards = 600;
        survivor::ShardRules rules{};
    };

    void SetConfig(const Config& config)
    {
        config_ = config;
    }

    const Config& GetConfig() const
    {
        return config_;
    }

    /// @brief value の経験値を、valuePerShard ごとの欠片に分けて position の周りに落とす。
    /// @note 上限を超える分は、既にある欠片に足す（見た目の数は増やさない）。
    void Drop(const myEngine::Vector3& position, uint32_t value, std::mt19937& random);
    /// @brief 欠片を動かし、拾った経験値の合計を返す。
    /// @param magnetScale 回収範囲の倍率（部品で広げる）。
    /// @param homing 真なら、落ちて0.6秒たった欠片は距離によらず寄ってくる（回収器の3段）。
    /// @param gatherers ここから gatherRadius の中の欠片も、自機へ寄ってくる（機体のドローンの回収）。
    int Update(float dt, const myEngine::Vector3& player, float magnetScale = 1.0f, bool homing = false,
               const std::vector<myEngine::Vector3>& gatherers = {}, float gatherRadius = 0.0f);
    /// @brief 画面の近くにある欠片を、カメラを向いた光る枠（E か、六角形と EXP）として積む。
    void Queue(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraRight, const myEngine::Vector3& cameraUp,
               const myEngine::Vector3& viewCenter, float halfWidth, float halfHeight) const;

    /// @brief 全部の欠片を消す。
    void Clear()
    {
        shards_.clear();
        mergeTimer_ = 0.0f;
    }

    /// @brief 全部の欠片の位置を返す。
    std::vector<myEngine::Vector3> GetPositions() const
    {
        std::vector<myEngine::Vector3> positions;
        positions.reserve(shards_.size());
        for (const Shard& shard : shards_) {
            positions.push_back(shard.position);
        }
        return positions;
    }

    size_t GetCount() const
    {
        return shards_.size();
    }

    /// @brief position から maxDistance 以内で最も近い欠片の位置を返す。無ければ false。
    bool FindNearest(const myEngine::Vector3& position, float maxDistance, myEngine::Vector3& out) const;
    /// @brief 落ちている欠片の経験値の合計を返す。
    int GetPendingValue() const;

    /// @brief 拾った欠片の数と、くっついて段が上がった回数（音を鳴らすのに使う）。
    uint64_t GetPickedCount() const
    {
        return pickedCount_;
    }

    uint64_t GetTierUps() const
    {
        return tierUps_;
    }

private:
    struct Shard {
        myEngine::Vector3 position{};
        myEngine::Vector3 velocity{};
        int value = 0;
        float age = 0.0f;
        bool attracted = false;
        /// @brief 段（0 白〜5 虹）と、段が上がったときの弾む演出の残り秒、揺れのずれ（欠片ごとにばらばらに揺らす）。
        int tier = 0;
        /// @brief くっついた欠片の数（落ちたときは 1）。段はこの数で決める。
        int pieces = 1;
        float pop = 0.0f;
        float phase = 0.0f;
        /// @brief 近くの欠片へ寄っていく速度（くっつく前のゆっくりした動き）。
        myEngine::Vector3 drift{};
    };

    /// @brief くっついた欠片の数から段を求める。
    int TierOf(int pieces) const;
    /// @brief 拾ったときの経験値（段の上乗せ込み）。
    int CollectedValue(const Shard& shard) const;
    /// @brief 吸い寄せている欠片を、自機へ向けて曲げながら速める。通り過ぎそうなら真を返す（その場で拾う）。
    bool Pull(Shard& shard, const myEngine::Vector3& toPlayer, float distance, float dt) const;
    /// @brief 止まっている近い欠片同士をくっつけ、くっつかなかった欠片には、いちばん近い欠片へ寄る向きを決める。
    void Merge();
    /// @brief 1つの欠片を、段に合わせた色と形で積む。
    void QueueShard(myEngine::NeonGridRenderer& renderer, const Shard& shard, const myEngine::Vector3& cameraRight,
                    const myEngine::Vector3& cameraUp, const myEngine::Vector3& cameraForward) const;

    Config config_;
    std::vector<Shard> shards_;
    float mergeTimer_ = 0.0f;
    /// @brief 虹の段の色を流すための、経過秒。
    float time_ = 0.0f;
    uint64_t pickedCount_ = 0;
    uint64_t tierUps_ = 0;
};
} // namespace gameplay
