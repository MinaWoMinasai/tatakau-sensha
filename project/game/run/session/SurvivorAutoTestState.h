#pragma once
#include "Struct.h"
#include "game/ui/session/SurvivorHintBanner.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gameplay {
/// @brief 自動確認（MYENGINE_SURVIVOR_AUTOTEST など）だけが使う状態。遊んでいる間の区画の状態と混ざらないよう、ここに集める。
/// @note 動かすのは SurvivorRunAutoTest.cpp・SurvivorRunMortalTest.cpp・SurvivorRunAbilityDemo.cpp。
/// 「○○Captured」は、その画面をもう保存したか。
struct SurvivorAutoTestState {
    enum class Mode {
        None,
        Sector, // 区画を最後まで遊ぶ
        Tour,   // 部屋の四隅を回る
        Perf    // 敵を約200体に保つ
    };
    Mode mode = Mode::None;

    // ---- 進み具合 ----
    float time = 0.0f;
    float legTime = 0.0f;
    size_t waypoint = 0;
    bool settling = false;
    bool captureQueued = false;
    float nextSample = 0.0f;
    float clearedTime = -1.0f;
    int nextCapture = 0;
    std::ostringstream log;
    uint64_t drawnFrames = 0;
    uint64_t sampleFrames = 0;
    std::chrono::steady_clock::time_point sampleStart{};
    /// @brief 3ステージを通す確認（MYENGINE_SURVIVOR_FULL_RUN=1）。
    bool fullRun = false;
    /// @brief ボットが、このフレームに Q を押したことにするか。
    bool ultimatePress = false;
    /// @brief 倒れる確認の時刻（MYENGINE_SURVIVOR_DEATH）。-1 はまだ読んでいない。
    float deathAt = -1.0f;
    /// @brief HP を減らす時刻（MYENGINE_SURVIVOR_DRAIN）。負なら未読み。
    float drainAt = -1.0f;

    // ---- 測った値 ----
    int maxAliveAfterTwoMinutes = 0;
    int maxChasers = 0;
    float maxHeat = 0.0f;
    uint32_t sampleShots = 0;
    // 動いた距離と秒（平均の速さを出す。ワールド単位）。
    float moveDistance = 0.0f;
    float moveSeconds = 0.0f;
    myEngine::Vector3 lastPosition{};
    // 図形の種類ごと（四角・三角・五角）の毎フレームの速さと、自機の毎フレームの速さ（動こうとしている間。計画書 p7 の E6）。
    std::unordered_map<uint64_t, myEngine::Vector3> enemyLast;
    std::array<std::vector<float>, 3> shapeSpeeds;
    std::vector<float> playerSpeeds;
    // 弾の固有の能力（区画を出る前の値）：撃破バーストの発動・再発動・子弾、連鎖放電、印の爆破、壁の跳ね返り、貫通。
    std::array<uint64_t, 3> burstStats{};
    uint64_t chainHits = 0;
    uint64_t detonations = 0;
    uint64_t wallBounces = 0;
    uint64_t pierces = 0;
    // 誘導の武器の弾の向きが、飛んでいる途中で変わった回数。
    std::unordered_map<uint64_t, myEngine::Vector3> homingDirections;
    int homingTurns = 0;

    // ---- 段を踏んで確かめる物 ----
    int shieldStep = 0;
    std::ostringstream shieldLog;
    // 体力の決まりの確認を済ませたかと、その結果。
    bool healthChecked = false;
    std::ostringstream healthCheck;
    // 持ち物の画面：0 まだ・1 開いた・2 画面を頼んだ・3 閉じた。開いた時の区画の時計と、閉じる時に止まっていたか。
    int inventoryState = 0;
    float inventoryTimer = 0.0f;
    float inventoryElapsed = 0.0f;
    bool inventoryFrozen = false;
    // 休憩部屋：0 まだ・1 画面を頼んだ・2 操作して画面を頼んだ・3 帰った・4 次のステージへ進む途中。
    int restState = 0;
    // 拠点の画面の段階と、解放の確認の結果。
    int heroBaseState = 0;
    bool unlockOk = false;
    bool healDemoDone = false;
    size_t previewNext = 0;
    size_t levelUpShots = 0;

    // ---- 保存した画面 ----
    std::array<bool, static_cast<size_t>(SurvivorHintBanner::Hint::Count)> hintCaptured{};
    std::array<bool, 5> eliteCaptured{};
    // ワープする敵の画面を保存した時の、自機からの位置（x, y）とディゾルブの進み（z）。
    myEngine::Vector3 warperOffset{};
    bool hurtCaptured = false;
    bool healNumberCaptured = false;
    bool reviveCaptured = false;
    bool levelUpBurstCaptured = false;
    bool levelUpCaptured = false;
    bool levelUpCloseCaptured = false;
    bool subWeaponCaptured = false;
    bool barrageCaptured = false;
    bool healPickupCaptured = false;
    bool ringCaptured = false;
    bool swarmWarningCaptured = false;
    bool ringWarningCaptured = false;
    bool introCaptured = false;
    bool defeatCaptured = false;
    bool downCaptured = false;
    bool rivalCaptured = false;
    bool rivalShotsCaptured = false;
    bool rivalDashCaptured = false;
    bool rivalHomingCaptured = false;
    bool tuningCaptured = false;
    // 時間割の出来事が起きてから少し後に、出来事ごとに1回保存する。
    int timelineSeen = 0;
    float timelineCaptureAt = -1.0f;

    // ---- 見た目を測る写真（MYENGINE_SURVIVOR_LOOKDEMO=1）----
    int lookDemoState = 0;
    float lookDemoAt = 0.0f;
    float lookDemoHitAt = 0.0f;
    uint64_t lookDemoFrames = 0;
    float lookDemoHull = 0.0f;
    float lookDemoKillAt = -1.0f;
    int lookDemoShot = 0;
    myEngine::Vector3 lookDemoSelf{};
    std::chrono::steady_clock::time_point lookDemoClock{};

    // ---- 技を一瞬ずつ撮る ----
    struct AbilityDemo {
        size_t scene = 0;
        size_t moment = 0;
        /// @brief 敵を並べ直すのを待っているか・技が出た時刻（負ならまだ）・並べ終えた後に技を待ち始める時刻・その前の技の数。
        bool waiting = true;
        float startedAt = -1.0f;
        float readyAt = 0.0f;
        int shots = 0;
    } abilityDemo;

    // ---- 倒れる自動確認（計画書 p11 の B2c）----
    struct MortalTest {
        uint32_t seed = 0;
        std::mt19937 random;
        std::chrono::steady_clock::time_point start;
        // 当たった回数・受けた量（前の更新まで）と、相手ごとの回数と量。
        uint32_t hits = 0;
        uint64_t damage = 0;
        std::map<std::string, std::pair<uint32_t, uint64_t>> by;
        float firstHitAt = -1.0f;
        int maxAlive = 0;
        bool noDamageSeen = false;
        float nextSample = 30.0f;
        std::string samples;
        // 動き：今の移動と向き、次に見たときから始める移動と向き、前に見た敵の位置。
        float think = 0.0f;
        myEngine::Vector2 move{}, nextMove{};
        float aim = 0.0f, wantedAim = 0.0f, nextAim = 0.0f;
        std::unordered_map<uint64_t, myEngine::Vector2> positions;
        // 囲まれた時間（計画書 p11 の B4）：自機の周り 2.5 以内に敵が6体以上いた、ゲームの秒の合計。
        float surroundedSeconds = 0.0f;
        // 宿敵が出たときのレベル・当たった回数・主武器の段・副武器の数（計画書 p12 の E2）。出る前は -1。
        int levelAtBoss = -1;
        // 宿敵の前に見た位置（速さを測る）。
        myEngine::Vector2 bossLast{};
        bool bossSeen = false;
        int hitsAtBoss = -1;
        int mainAtBoss = -1;
        int subsAtBoss = -1;
        int maxCrowd = 0;
        float lastElapsed = 0.0f;
    } mortal;
    /// @brief ダメージを受ける自動確認か（MYENGINE_SURVIVOR_MORTAL=1）。
    bool mortalOn = false;
    /// @brief 強化で主武器を選ばない（MYENGINE_SURVIVOR_MORTAL_PICK=nomain）。
    bool mortalNoMain = false;
    bool mortalBossAim = false;

    // ---- 200体の fps。場面ごとに1秒ずつの fps・敵の数・画面の中の数を足し込む ----
    struct PerfPhase {
        int samples = 0;
        double fpsSum = 0.0;
        double fpsMin = 1.0e9;
        double aliveSum = 0.0;
        double onScreenSum = 0.0;
    };
    std::array<PerfPhase, 2> perfPhases{};
    float perfNextSample = 1.0f;
    bool perfCrowded = false;
    std::ostringstream perfLog;

    // ---- 速さの確認（MYENGINE_SURVIVOR_SPEED_TEST=1。計画書 p7）。四角・三角・五角と自機を同時に右へ走らせる ----
    bool speedTest = false;
    bool speedTestAutoQuit = false;
    std::array<uint64_t, 3> speedTestIds{};
    std::array<myEngine::Vector3, 4> speedTestLast{};
    std::array<float, 4> speedTestMoved{};
    float speedTestTimer = 0.0f;
    float speedTestClock = 0.0f;
    float speedTestStartX = 0.0f;
    bool speedTestLeft = false;
    int speedTestRaces = 0;
    std::string speedTestLog;
};
} // namespace gameplay
