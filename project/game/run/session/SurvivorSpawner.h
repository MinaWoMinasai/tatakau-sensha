#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/SurvivorElites.h"
#include "game/session/GameWorld.h"
#include "game/ui/session/SurvivorHintBanner.h"
#include <array>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace gameplay {
class SurvivorRival;
struct SurvivorRunState;

/// @brief 敵の湧き方。時間で足していく図形・群れ・包囲の輪・敵戦車・大五角・特別な敵と、時間割の出来事（壁・輪・大群・中ボス）、脅威の段階を持つ。
/// @note 湧く前の知らせの絵は SurvivorSpawnWarnings、宿敵は SurvivorRival。
class SurvivorSpawner {
public:
    /// @brief 湧き方で起きたことを、進行の側へ知らせる。
    struct Events {
        /// @brief 群れか輪が、初めて近づいた（案内を出す）。
        std::function<void(SurvivorHintBanner::Hint)> warned;
        /// @brief 中ボスを倒した。rewards は選べる強化の回数。
        std::function<void(int rewards)> midBossDefeated;
    };
    /// @brief 生きている敵を種類ごとに数えた結果。
    struct AliveCounts {
        int shapes = 0;
        int tanks = 0;
        int bigPentagons = 0;
        int total = 0;
    };
    /// @brief 予告してから湧く群れと輪。at は湧く区画の時刻。輪の中心は湧く時刻の自機の位置なので center を使わない。
    struct PendingWave {
        float at = 0.0f;
        myEngine::Vector3 center{};
        int count = 0;
        bool ring = false;
    };
    /// @brief 切れ目のある輪の知らせ：湧く時刻と、切れ目の向き（無ければ at が負）。
    struct RingWarning {
        float at = -1.0f;
        float lead = 0.0f;
        float angle = 0.0f;
        float gap = 0.0f;
        float radius = 0.0f;
    };
    /// @brief 出撃の間に湧かせた数の記録。
    struct Stats {
        int growthSpawned = 0;
        int growthAliveMax = 0;
        int surges = 0;
        int heavySquares = 0;
        int lungePentagons = 0;
        int swarms = 0;
        int wavesSkipped = 0;
        int rings = 0;
        int timelineEvents = 0;
        int midBossKills = 0;
        /// @brief 湧いた向き：前・横・後ろ・向きなし（止まっている・割合0）。
        std::array<int, 4> sectors{};
    };

    SurvivorSpawner(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state, const SurvivorRival& rival, std::mt19937& random,
                    Events events);

    /// @brief 湧き方・脅威・時間割を、ステージの始めの状態へ戻す。
    void StartStage();
    /// @brief 足し続ける湧きだけを、始めの状態へ戻す。
    void ResetGrowth();

    /// @brief 時間に応じて敵を湧かせる。1回の更新で湧かせる数には上限がある。
    void Update(float dt);
    /// @brief 区画の時計が来た出来事を起こし、倒された中ボスを知らせる。
    void UpdateTimeline();
    /// @brief 特別な敵（回復・ワープ・地雷など）を湧かせ、行動させる。
    void UpdateElites(float dt);
    /// @brief 脅威の段階を経過時間に合わせ、上がったら知らせる。包囲の輪の時刻もここで見る。
    void UpdateThreat();
    /// @brief 自機の位置から、ならした速さを更新する（湧く向きの基準）。dt は区画の時間。
    void UpdateMoveDirection(float dt);

    /// @brief 図形を1体湧かせる。chase が真なら、自機へ寄ってくる三角にする。
    bool SpawnShape(const char* prefab, const myEngine::Vector3& position, bool chase);

    /// @brief 時間割の、今の時刻より前の出来事を済んだことにする（時間割を変えた後に呼ぶ）。
    void SyncTimeline();
    /// @brief 時間割の残りを全部、済んだことにする。
    void SkipTimeline();
    /// @brief 群れ・敵戦車・大五角の次の時刻を、at まで遅らせる。
    void DelaySpecials(float at);

    AliveCounts CountAlive() const;
    /// @brief 自機へ寄ってくる敵（群れ・輪・重い四角・突進する五角）の数。
    int CountChasers() const;
    /// @brief 敵の番号 id が、時間割で出した中ボスか。
    bool IsMidBoss(uint64_t id) const;
    /// @brief 今、湧かせる敵の HP と、寄る速さに掛ける倍率。
    float EnemyHpScale() const;
    float EnemySpeedScale() const;
    /// @brief 今の、足し続ける湧きの値（時間割の大群を効かせた後）。
    survivor::SpawnConfig::SpawnGrowth::Point CurrentGrowth() const;
    /// @brief 今のステージで、特別な敵が出るか。
    bool ElitesActive() const;

    int GetThreatStage() const
    {
        return threatStage_;
    }
    float GetNextRingAt() const
    {
        return nextRing_;
    }
    /// @brief 自機の、ならした速さ。
    const myEngine::Vector3& GetPlayerVelocity() const
    {
        return playerVelocity_;
    }
    const std::vector<PendingWave>& GetPendingWaves() const
    {
        return pendingWaves_;
    }
    const RingWarning& GetRingWarning() const
    {
        return ringWarning_;
    }
    const SurvivorElites& Elites() const
    {
        return elites_;
    }
    const Stats& GetStats() const
    {
        return stats_;
    }

private:
    /// @brief しばらく湧きを速く・多くする大群（終わる時刻と倍率）。
    struct Surge {
        float until = 0.0f;
        float intervalScale = 1.0f;
        float countScale = 1.0f;
        int maxAliveAdd = 0;
    };

    // Update の段（並びの順に呼ぶ）。
    /// @brief 三角の群れの場所を決めて予告する。
    void WarnSwarm();
    /// @brief 予告の時刻が来た群れと輪を湧かせる。寄ってくる敵の上限を超える分は減らす。
    void ReleasePendingWaves();
    void SpawnHeavySquares();
    void SpawnTank(int aliveTanks);
    void SpawnBigPentagon(int aliveBigPentagons);
    /// @brief 図形を、生存数の目標まで（足し続ける形なら、足した分だけ）湧かせる。
    void SpawnShapes(float dt, int aliveShapes);
    /// @brief 足し続ける形で、この更新に湧かせる数。
    int AdvanceGrowth(float dt, int aliveShapes);

    // 時間割の出来事。
    using TimelineEvent = survivor::SpawnConfig::TimelineEvent;
    void RunTimelineEvent(const TimelineEvent& event);
    void SpawnWall(const TimelineEvent& event);
    void SpawnTimelineRing(const TimelineEvent& event);
    void StartSurge(const TimelineEvent& event);
    void SpawnMidBoss(const TimelineEvent& event);
    /// @brief 切れ目の向きを、自機の進む側でなく、部屋の中で抜けられる方から選ぶ。
    float PickRingGap(float radius);

    /// @brief 湧く位置を探す。画面の外で、壁と柱を避ける。見つからなければ空を返す。
    std::optional<myEngine::Vector3> FindSpawnPosition();
    /// @brief 画面のすぐ外から、進む向きに合わせて探す。
    std::optional<myEngine::Vector3> FindEdgePosition();
    bool CanSpawnAt(const myEngine::Vector3& position) const;
    /// @brief prefab を position に湧かせ、speed で自機へ寄らせる。湧けたら敵を返す。
    ExpEnemy* SpawnChaser(const std::string& prefab, const myEngine::Vector3& position, float speed);
    /// @brief 包囲の輪：自機を中心とした輪の上に三角を並べ、寄らせる。
    void SpawnRing(int count);
    /// @brief 最後に湧かせた敵と、その HP を今の倍率で上げる処理。
    ExpEnemy* LastSpawned() const;
    void ScaleLastSpawnHp();

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    const SurvivorRival& rival_;
    std::mt19937& random_;
    Events events_;
    SurvivorElites elites_;

    float spawnBudget_ = 0.0f;
    // 足し続ける湧き：次に足すまでの秒・端数・まだ湧かせていない数・続いている大群。
    float growthTimer_ = 0.0f;
    float growthRemainder_ = 0.0f;
    int growthPending_ = 0;
    std::vector<Surge> surges_;
    // 次に湧く時刻（秒）。
    float nextSwarm_ = 0.0f;
    float nextTank_ = 0.0f;
    float nextBigPentagon_ = 0.0f;
    float nextHeavy_ = 0.0f;
    float nextRing_ = 0.0f;
    size_t nextTankType_ = 0;
    int threatStage_ = 1;
    std::vector<PendingWave> pendingWaves_;
    RingWarning ringWarning_;
    // 次に起こす出来事の番号と、出ている中ボス（敵の番号と、倒したときに選べる強化の回数）。
    size_t timelineNext_ = 0;
    std::vector<std::pair<uint64_t, int>> midBosses_;
    // 自機の進む向き（湧く向きの基準）。速さをならして持つ。
    myEngine::Vector3 lastPlayerPosition_{};
    myEngine::Vector3 playerVelocity_{};
    bool hasLastPlayerPosition_ = false;
    Stats stats_{};
};
} // namespace gameplay
