#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include "game/player/combat/PlayerHeat.h"
#include "game/run/SurvivorAudioConfig.h"
#include "game/run/SurvivorForms.h"
#include "game/run/SurvivorHeroes.h"
#include "game/run/SurvivorShop.h"
#include "game/run/SurvivorLoot.h"
#include "game/run/SurvivorSubWeaponConfig.h"
#include "game/run/SurvivorWeapons.h"
#include <string>
#include <utility>
#include <vector>

namespace survivor {
/// @brief 1区画の湧き方の設定。resources/configs/survivor_endless.json から読む。無い項目は既定値のまま。
struct SpawnConfig {
    /// @brief ある時刻からの図形の種類の重み（四角・三角・五角）。
    struct ShapeWeights {
        float from = 0.0f;
        std::array<float, 3> weights{6.0f, 3.0f, 1.0f};
    };

    /// @brief 一定の間隔で湧く枠（三角の群れ・敵戦車・大五角）。
    struct Timed {
        float from = 0.0f;
        float interval = 10.0f;
        int maxAlive = 0;
    };

    float exitOpenSeconds = 180.0f;
    float exitRadius = 3.0f;
    /// @brief 場のマップ（resources からの CSV。計画書 p7 の無限の場の試作では柱の無い広い部屋）。
    std::string arenaMap = "resources/maps/survivor_arena.csv";
    float ringMinDistance = 26.0f;
    float ringMaxDistance = 36.0f;
    float maxSpawnsPerSecond = 10.0f;
    /// @brief 湧く場所を、自機のまわりの輪ではなく、画面のすぐ外（上下左右の縁）からにするか（計画書 p7 の E5）。
    bool ringScreenEdge = false;
    /// @brief 湧く向き（計画書 p8 の G3）：画面の縁から湧くとき、自機の進む向きを基準に、前（±45度）・横（左右）・後ろ に振り分ける割合。
    /// 合計0なら今まで通り（縁の長さどおり）。自機が止まっているときも今まで通り。
    float spawnForward = 0.0f;
    float spawnSide = 0.0f;
    float spawnBack = 0.0f;
    /// @brief 敵どうしの押し合い（計画書 p8 の G3）。半径は当たりの半径 × radiusScale（見た目の大きさに合わせる）、
    /// 1回の更新で重なりの strength 倍を押し戻す。maxPush が0より大きければ、1回で動かすのは（広げた）半径の maxPush 倍まで。
    struct SeparationConfig {
        float radiusScale = 1.0f;
        float strength = 0.5f;
        float maxPush = 0.0f;
    } separation;
    /// @brief 図形（四角・三角・五角）が自機へ寄ってくる加速度と最高速度（ワールド単位/秒）。最高速度0なら寄ってこない（今まで通り）。
    std::array<std::pair<float, float>, 3> shapeChase{};

    std::vector<std::pair<float, float>> shapeTargetAlive{
        {0.0f, 24.0f}, {60.0f, 45.0f}, {120.0f, 88.0f}, {180.0f, 100.0f}, {240.0f, 112.0f}};
    float shapeOvertimePerMinute = 24.0f;
    std::vector<ShapeWeights> shapeWeights{ShapeWeights{}};

    /// @brief 湧きを足し続ける形（計画書 p8 の G1）。enabled なら、図形を「生存数の目標まで」湧かせるのではなく、
    /// interval 秒ごとに count 体ずつ足し続ける（生きている図形が maxAlive に届いている間は待つ）。倒しきれないと溜まっていく。
    /// 点の間は直線でつなぎ、最後の点より後は最後の値のまま。敵の HP は 経過分ごとに hpPerMinute 倍（指数）、
    /// 寄る速さは 1 + speedPerMinute × 経過分（speedMax まで。湧いたときの値で決まる）。
    struct SpawnGrowth {
        struct Point {
            float at = 0.0f;
            float interval = 1.0f;
            float count = 2.0f;
            float maxAlive = 60.0f;
        };
        bool enabled = false;
        std::vector<Point> points{Point{}};
        float hpPerMinute = 1.0f;
        float speedPerMinute = 0.0f;
        float speedMax = 1.0f;

        Point At(float seconds) const
        {
            if (points.empty()) {
                return Point{};
            }
            if (seconds <= points.front().at) {
                return points.front();
            }
            for (size_t i = 1; i < points.size(); ++i) {
                const Point& a = points[i - 1];
                const Point& b = points[i];
                if (seconds <= b.at) {
                    const float t = b.at > a.at ? (seconds - a.at) / (b.at - a.at) : 1.0f;
                    return {seconds, a.interval + (b.interval - a.interval) * t, a.count + (b.count - a.count) * t,
                            a.maxAlive + (b.maxAlive - a.maxAlive) * t};
                }
            }
            return points.back();
        }
        float HpScale(float seconds) const
        {
            return enabled ? std::pow((std::max)(0.1f, hpPerMinute), seconds / 60.0f) : 1.0f;
        }
        float SpeedScale(float seconds) const
        {
            return enabled ? (std::min)((std::max)(1.0f, speedMax), 1.0f + speedPerMinute * seconds / 60.0f) : 1.0f;
        }
    } growth;

    Timed swarm{20.0f, 20.0f, 0};
    int swarmCount = 7;
    float swarmSpread = 3.0f;
    float swarmAcceleration = 9.0f;
    float swarmMaxSpeed = 6.5f;

    Timed tanks{60.0f, 7.0f, 4};
    std::vector<std::string> tankTypes{"Shooter", "Charger", "Sniper"};

    Timed bigPentagon{120.0f, 18.0f, 3};
    float bigPentagonScale = 2.2f;
    int bigPentagonHp = 140;
    int bigPentagonExp = 160;

    /// @brief 脅威の段階。stageSeconds ごとに1段上がり、それから湧く敵を硬く、群れを大きく・速く・頻繁にする。
    struct Threat {
        float stageSeconds = 60.0f;
        int maxStage = 8;
        // 1段ごとに足す量。HP は割合（0.25 なら1段で +25%）、群れの間隔は1段ごとに掛ける倍率。
        float enemyHpPerStage = 0.25f;
        int swarmCountPerStage = 3;
        float swarmIntervalScalePerStage = 0.9f;
        float swarmSpeedPerStage = 0.6f;
        int tankMaxAlivePerStage = 1;
        // 包囲の輪：ringFromStage 段から、ringInterval 秒ごとに、自機を中心とした輪の上に三角を並べて寄らせる。
        int ringFromStage = 3;
        float ringInterval = 30.0f;
        int ringCount = 18;
        float ringRadius = 17.0f;
    } threat;

    /// @brief 予告と、寄ってくる敵の上限。群れと包囲の輪は lead 秒前に予告してから湧く。
    /// 寄ってくる敵（三角の群れ・輪・重い四角・突進する五角）が maxChasers 体いる間は、群れと輪を湧かせない分だけ減らす。
    struct Telegraph {
        float lead = 1.5f;
        int maxChasers = 70;
    } telegraph;

    /// @brief 重い四角：大きく硬く、ゆっくり迫る四角。fromStage 段から interval 秒ごとに count 体。
    struct HeavySquare {
        int fromStage = 2;
        float interval = 14.0f;
        int count = 2;
        float scale = 1.7f;
        float hpScale = 5.0f;
        float acceleration = 3.0f;
        float maxSpeed = 2.6f;
    } heavySquare;

    /// @brief 突進する五角：fromStage 段から、湧く五角の chance の割合が、ゆっくり寄りながら interval 秒ごとに
    /// windup 秒溜めて duration 秒 lungeSpeed で迫る。
    struct LungePentagon {
        int fromStage = 2;
        float chance = 0.5f;
        float acceleration = 4.0f;
        float maxSpeed = 2.0f;
        float lungeSpeed = 13.0f;
        float interval = 3.5f;
        float windup = 0.5f;
        float duration = 0.5f;
    } lungePentagon;

    /// @brief 宿敵。exitOpenSeconds に出口の代わりに現れ、倒すと出口が開く。enabled が偽なら、時間で出口が開く。
    struct Rival {
        bool enabled = true;
        int hp = 1500;
        int exp = 600;
        /// @brief 宿敵が出ている間の湧き（計画書 p12 の E2b）：一度に足す数と、生きている図形の上限に掛ける倍率。1 で今まで。
        /// 宿敵が出ている間は、時間割の出来事（壁・包囲・大群）も出さない（倍率が両方 1 のときは今までどおり出す）。
        float spawnCountScale = 1.0f;
        float spawnMaxScale = 1.0f;
        /// @brief 誘導弾（計画書 p12 の E3）：1回の数（0 で撃たない）、ふつうの弾に対する速さの倍、1秒に曲がる角度（度）、消えるまでの秒。
        /// 今の撃ち方と交互に撃つ。
        int homingCount = 0;
        float homingSpeed = 0.5f;
        float homingTurn = 50.0f;
        float homingSeconds = 4.5f;
        /// @brief 突進（計画書 p12 の E3）：予告の秒（0 で今まで。そのときは予告の線も出さない）、予告の線の太さ、
        /// 突進している間のカメラのゆれの強さ（0 で無し。ユーザー設定のゆれの倍率が掛かる）。
        float dashWarning = 0.0f;
        float dashLine = 0.16f;
        float dashShake = 0.0f;
    } rival;

    /// @brief 経過秒での脅威の段階（1から）を返す。
    int ThreatStage(float seconds) const
    {
        const float step = (std::max)(1.0f, threat.stageSeconds);
        return (std::clamp)(1 + static_cast<int>(seconds / step), 1, (std::max)(1, threat.maxStage));
    }

    // 経験値の欠片とレベル。
    float magnetRadius = 5.0f;
    float collectRadius = 1.2f;
    int valuePerShard = 30;
    int maxShards = 600;
    float levelBase = 25.0f;
    float levelGrowth = 30.0f;
    float levelPower = 1.7f;
    int maxLevel = 45;

    /// @brief 敵に当てたときのダメージの数字（SurvivorDamageNumbers::Config と同じ項目）。
    struct DamageNumbers {
        bool enabled = true;
        int maxActive = 40;
        float lifeSeconds = 0.7f;
        float scale = 1.0f;
        float bigRatio = 2.5f;
        float mergeSeconds = 0.15f;
        /// @brief 会心の数字の大きさ（ふつうの数字に対する倍。計画書 p9 の H2）と、小さい敵の HP バーを出すか（中ボス・大きい敵はいつも出す）。
        float critScale = 1.5f;
        bool enemyHpBars = true;
        /// @brief ふつうの数字の濃さ、大きな数字の大きさ（倍）、自機のまわりで薄くする半径（ワールド単位、0 で無し）と、そこで残す濃さ
        /// （計画書 p10 の18章。会心は半分より薄くしない）。
        float alpha = 1.0f;
        float bigScale = 1.35f;
        float nearRadius = 0.0f;
        float nearAlpha = 0.0f;
    } damageNumbers;

    /// @brief 文字を減らした HUD（計画書 p9 の H4。機体の遊び方だけ）：自機の下に HP・経験値・Lv・Q、上の真ん中に残り時間とボスの印。
    /// compact が false なら前の HUD（左上の文字と、自機のまわりの弧）。scale は大きさ、offset は自機からバーまでの縦の間（1280×720 の座標）。
    struct HudConfig {
        bool compact = false;
        float scale = 1.0f;
        float offset = 52.0f;
        /// @brief 被弾・回復・立ち直りを、自機の上の数字で出す（計画書 p9 の H3）。「ダメージ」「修理」などの文字は出さない。
        /// hurtScale は数字の大きさ、hurtEdge は縁の赤の強さ（0 で無し）、hurtShake は被弾の揺れの倍率。
        /// @brief 強化の画面（計画書 p9 の L1）：右に縦3段の札、左に動くプレビュー、左下に持ち物。false なら前の画面。
        bool levelUpScreen = false;
        /// @brief レベルアップの瞬間の演出（計画書 p9 の L2）：光の輪が広がって敵を押し返し、levelUpSlow 秒ゆっくりになってから画面が開く。
        /// 選んだ札は自機へ吸い込まれる。「レベル N」と選んだ物の名前の文字は出さない。
        bool levelUpEffect = false;
        float levelUpSlow = 0.3f;
        bool hurtNumbers = false;
        float hurtScale = 1.0f;
        float hurtEdge = 0.3f;
        float hurtShake = 1.0f;
        /// @brief 主武器の当たった所の爆発と印の起爆（よく起きる爆発）のカメラのゆれの倍率（計画書 p11 の B3）。1 で今まで。光と画面の脈打ちには掛けない。
        float blastShake = 1.0f;
        /// @brief 演出（宿敵の登場・戦闘・撃破・自機が倒れた・進化）のカメラの傾きの倍率（計画書 p12 の E2）。0 で真上から、1 で前の傾き。
        float cinematicTilt = 0.0f;
    } hud;

    // 熱。
    PlayerHeat::Config heat{true, 100.0f, 3.0f, 0.5f, 40.0f, 0.0f, 2.0f};
    // 主武器の形態の数値。
    std::array<FormDefinition, kFormCount> forms = DefaultForms();

    // 武器（機体の主武器が使う）。
    std::vector<WeaponDefinition> weapons = DefaultWeapons();
    // 機体（計画書 p4）。heroes.enabled なら、武器の枠の遊び方の上で機体を使う（枠は主武器1つ、Q は機体の必殺技）。
    HeroesConfig heroes{true, "standard", DefaultHeroes()};

    /// @brief swarmScale は寄ってくる三角の群れと包囲の数の倍率。
    struct StageConfig {
        float swarmScale = 0.67f;
    };
    StageConfig stages{};

    /// @brief 機体の遊び方の出撃の流れ（計画書 p4 の H1）：seconds 秒の波を count 回、そのあとボスの波。
    /// @note 波が終わると敵と弾を片付けて、波の間の画面（K4 でショップ）を開く。ボスの波では bossDelay 秒でボス（宿敵）が出て、倒すと出撃を終える。
    /// threatOffset と enemyHp は波ごと（最後がボスの波）の脅威の段階の上乗せと敵のHPの倍率。足りない分は最後の値を使う。
    /// 倒した敵の種類ごとのレベルポイント（H2）：三角・四角・五角・重い四角・大五角・敵戦車・ボス。欠片として落ち、拾うと入る。
    struct WaveConfig {
        int count = 5;
        float seconds = 90.0f;
        float bossDelay = 10.0f;
        std::vector<int> threatOffset{0, 1, 2, 3, 4, 5};
        std::vector<float> enemyHp{0.8f, 0.9f, 1.0f, 1.1f, 1.2f, 1.3f};
        int triangle = 5;
        int square = 10;
        int pentagon = 25;
        int heavySquare = 40;
        int bigPentagon = 80;
        int tank = 80;
        int boss = 500;
        /// @brief 結果画面のスコア（K6 で解放ポイントにする。計画書 p4 の2章）：進んだ波1つごと・稼いだポイント1ごと・ボス撃破。
        float scorePerWave = 100.0f;
        float scorePerPoint = 0.2f;
        float scoreBoss = 300.0f;
        /// @brief その機体で初めてボスを倒したときに足す解放ポイント。
        float scoreFirstClear = 500.0f;
    };
    WaveConfig waves{};

    /// @brief 時間割の出来事（計画書 p7 の E6）。区画の時計が at 秒になったら1回起こす。
    /// kind：wall（side が leftRight なら左右、topBottom なら上下の画面のすぐ外に shape を count 体ずつ並べ、speed で寄らせる）、
    /// ring（自機のまわり半径 radius に shape を count 体並べ、speed で寄らせる）、
    /// midBoss（画面のすぐ外に大きな shape を1体。HP は hp×敵のHPの倍率、大きさ scale、速さ speed、欠片 exp。倒すとレベルアップの3択を rewards 回）。
    /// text は起きたときに出す文。
    struct TimelineEvent {
        float at = 0.0f;
        std::string kind;
        std::string shape = "Square";
        std::string side = "leftRight";
        int count = 0;
        float speed = 3.0f;
        float radius = 16.0f;
        int hp = 0;
        float scale = 1.0f;
        int exp = 0;
        int rewards = 0;
        /// @brief kind "surge"（計画書 p8 の G1）：duration 秒（0 なら区画の終わりまで）、足し続ける湧きの間隔に intervalScale、
        /// 一度に足す数に countScale を掛け、生存数の上限に maxAliveAdd を足す。
        float duration = 0.0f;
        float intervalScale = 1.0f;
        float countScale = 1.0f;
        int maxAliveAdd = 0;
        /// @brief kind "ring"（計画書 p11 の B2b）：gap 度の幅の切れ目を1つ、自機の進む側でない方に空ける（0 なら空けない。切れ目に入る敵は並べない）。
        /// warn 秒前から、赤い点の輪で切れ目の位置も知らせる（0 なら知らせない）。
        float gap = 0.0f;
        float warn = 0.0f;
        std::string text;
    };
    std::vector<TimelineEvent> timeline;

    /// @brief 機体の遊び方の体力の決まり（計画書 p4 の H6〜H8）。全体の無敵時間は使わない。
    /// @note 1回の被弾は最大HPの maxHitRatio まで、1秒に受けるのは maxPerSecondRatio まで、同じ相手からは sameSourceSeconds 秒に1回まで。
    /// 受けたダメージの woundRatio は「傷」になり、治すまで HP はそこまでしか戻らない。波の間に HP は戻らず、修理（repairCost）で傷を全部と HP を repairHeal 治す。
    struct HealthConfig {
        float maxHitRatio = 0.2f;
        float maxPerSecondRatio = 0.3f;
        float sameSourceSeconds = 0.5f;
        float woundRatio = 0.3f;
        int repairCost = 150;
        int repairHeal = 30;
        /// @brief 敵に触れたときに自機が押される強さの倍率（計画書 p11 の B4）。1 で今まで、0 で押されない。
        float contactKnockback = 1.0f;
        /// @brief ダメージを受けた後、どの相手からも受けない秒（計画書 p11 の B4）。0 で無し。
        float hurtInvincible = 0.0f;
    };
    HealthConfig health{};
    /// @brief 波の間のショップ（計画書 p4 の K4）。
    ShopConfig shop{};
    /// @brief 副武器の段ごとの数値と説明文（計画書 p15 の S2）。
    SubWeaponConfig subWeapons{};

    /// @brief ステージ fromStage（1から数える）から出る新しい敵（計画書 p3 の W9）。武器の枠を使う遊び方だけ。
    /// @note 三角の群れと包囲の erraticRatio の割合が、ばらばらな軌道になる。回復する敵・ワープする敵・地雷をまく敵は、
    /// ステージの始めから first 秒後に、その後 interval 秒ごとに、同時に maxAlive 体まで湧く。
    struct EliteConfig {
        int fromStage = 2;
        float erraticRatio = 0.5f;
        float erraticStrength = 1.6f;
        float erraticFrequency = 5.0f;
        float healerFirst = 15.0f;
        float healerInterval = 25.0f;
        int healerMaxAlive = 2;
        float healerHpScale = 3.0f;
        float healerSpeed = 2.5f;
        float healInterval = 2.5f;
        float healRadius = 9.0f;
        float healRatio = 0.15f;
        float warperFirst = 8.0f;
        float warperInterval = 14.0f;
        int warperMaxAlive = 3;
        float warperHpScale = 2.5f;
        float warpInterval = 4.0f;
        float warpDistance = 9.0f;
        float mineLayerFirst = 22.0f;
        float mineLayerInterval = 18.0f;
        int mineLayerMaxAlive = 3;
        float mineLayerHpScale = 2.0f;
        float layInterval = 3.0f;
        int mineMaxAlive = 14;
        int mineHp = 1;
        float mineArmSeconds = 1.0f;
        float mineLifeSeconds = 14.0f;
        float mineTriggerRadius = 2.2f;
        float mineBlastRadius = 3.4f;
        int mineDamage = 8;
    };
    EliteConfig elites{};
    /// @brief BGM と効果音（武器の枠を使う遊び方だけ）。
    AudioConfig audio = DefaultAudioConfig();
    /// @brief 光り方（武器の枠を使う遊び方だけ）。
    GlowConfig glow{};
    static constexpr int kStageCount = 3;

    /// @brief レベル level から次へ上がるのに要る経験値を返す（base + growth × (level-1)^power、最低1）。
    int ExpToNextLevel(int level) const
    {
        const float steps = static_cast<float>((std::max)(0, level - 1));
        const float value = levelBase + levelGrowth * std::pow(steps, levelPower);
        return (std::max)(1, static_cast<int>(std::lround(value)));
    }

    /// @brief 経過秒での図形の生存数の目標を返す。点の間は直線でつなぎ、最後の点より後は毎分 overtime ずつ増やす。
    float ShapeTarget(float seconds) const
    {
        if (shapeTargetAlive.empty()) {
            return 0.0f;
        }
        if (seconds <= shapeTargetAlive.front().first) {
            return shapeTargetAlive.front().second;
        }
        for (size_t i = 1; i < shapeTargetAlive.size(); ++i) {
            const auto& a = shapeTargetAlive[i - 1];
            const auto& b = shapeTargetAlive[i];
            if (seconds <= b.first) {
                const float t = b.first > a.first ? (seconds - a.first) / (b.first - a.first) : 1.0f;
                return a.second + (b.second - a.second) * t;
            }
        }
        const auto& last = shapeTargetAlive.back();
        return last.second + shapeOvertimePerMinute * (seconds - last.first) / 60.0f;
    }

    /// @brief 経過秒で使う図形の重み（四角・三角・五角）を返す。
    const std::array<float, 3>& ShapeWeightsAt(float seconds) const
    {
        const ShapeWeights* chosen = &shapeWeights.front();
        for (const auto& entry : shapeWeights) {
            if (seconds >= entry.from) {
                chosen = &entry;
            }
        }
        return chosen->weights;
    }
};

/// @brief 設定ファイルを読む。読めない・形が違う項目は既定値のままにし、読めたら true を返す。
inline bool LoadSpawnConfig(const std::string& path, SpawnConfig& config, std::string& error)
{
    std::ifstream input(path);
    if (!input) {
        error = "survivor config not found: " + path;
        return false;
    }
    const nlohmann::json data = nlohmann::json::parse(input, nullptr, false);
    if (data.is_discarded() || !data.is_object()) {
        error = "survivor config is not a JSON object: " + path;
        return false;
    }
    auto number = [](const nlohmann::json& object, const char* key, auto& value) {
        if (object.is_object() && object.contains(key) && object.at(key).is_number()) {
            value = object.at(key).get<std::remove_reference_t<decltype(value)>>();
        }
    };
    auto timed = [&](const nlohmann::json& object, SpawnConfig::Timed& value) {
        number(object, "from", value.from);
        number(object, "interval", value.interval);
        number(object, "maxAlive", value.maxAlive);
        value.interval = (std::max)(0.5f, value.interval);
    };
    number(data, "exitOpenSeconds", config.exitOpenSeconds);
    if (data.contains("arenaMap") && data.at("arenaMap").is_string()) {
        config.arenaMap = data.at("arenaMap").get<std::string>();
    }
    number(data, "exitRadius", config.exitRadius);
    if (data.contains("spawnRing")) {
        const auto& ring = data.at("spawnRing");
        number(ring, "minDistance", config.ringMinDistance);
        number(ring, "maxDistance", config.ringMaxDistance);
        number(ring, "maxPerSecond", config.maxSpawnsPerSecond);
        if (ring.contains("screenEdge") && ring.at("screenEdge").is_boolean()) {
            config.ringScreenEdge = ring.at("screenEdge").get<bool>();
        }
        number(ring, "forward", config.spawnForward);
        number(ring, "side", config.spawnSide);
        number(ring, "back", config.spawnBack);
        config.spawnForward = (std::max)(0.0f, config.spawnForward);
        config.spawnSide = (std::max)(0.0f, config.spawnSide);
        config.spawnBack = (std::max)(0.0f, config.spawnBack);
    }
    if (data.contains("separation") && data.at("separation").is_object()) {
        const auto& separation = data.at("separation");
        number(separation, "radiusScale", config.separation.radiusScale);
        number(separation, "strength", config.separation.strength);
        number(separation, "maxPush", config.separation.maxPush);
        config.separation.radiusScale = (std::clamp)(config.separation.radiusScale, 0.1f, 5.0f);
        config.separation.strength = (std::clamp)(config.separation.strength, 0.0f, 1.0f);
        config.separation.maxPush = (std::clamp)(config.separation.maxPush, 0.0f, 2.0f);
    }
    if (data.contains("shapes") && data.at("shapes").contains("chase") && data.at("shapes").at("chase").is_object()) {
        static constexpr std::array<const char*, 3> kChaseKeys{"square", "triangle", "pentagon"};
        const auto& chase = data.at("shapes").at("chase");
        for (size_t i = 0; i < kChaseKeys.size(); ++i) {
            if (chase.contains(kChaseKeys[i]) && chase.at(kChaseKeys[i]).is_array() && chase.at(kChaseKeys[i]).size() == 2 &&
                chase.at(kChaseKeys[i])[0].is_number() && chase.at(kChaseKeys[i])[1].is_number()) {
                config.shapeChase[i] = {chase.at(kChaseKeys[i])[0].get<float>(), chase.at(kChaseKeys[i])[1].get<float>()};
            }
        }
    }
    if (data.contains("shapes")) {
        const auto& shapes = data.at("shapes");
        if (shapes.contains("targetAlive") && shapes.at("targetAlive").is_array()) {
            std::vector<std::pair<float, float>> points;
            for (const auto& point : shapes.at("targetAlive")) {
                if (point.is_array() && point.size() == 2 && point[0].is_number() && point[1].is_number()) {
                    points.emplace_back(point[0].get<float>(), point[1].get<float>());
                }
            }
            if (!points.empty()) {
                config.shapeTargetAlive = std::move(points);
            }
        }
        number(shapes, "overtimePerMinute", config.shapeOvertimePerMinute);
        if (shapes.contains("growth") && shapes.at("growth").is_object()) {
            const auto& growth = shapes.at("growth");
            if (growth.contains("enabled") && growth.at("enabled").is_boolean()) {
                config.growth.enabled = growth.at("enabled").get<bool>();
            }
            if (growth.contains("points") && growth.at("points").is_array()) {
                std::vector<SpawnConfig::SpawnGrowth::Point> points;
                for (const auto& point : growth.at("points")) {
                    if (point.is_array() && point.size() == 4 && point[0].is_number() && point[1].is_number() && point[2].is_number() &&
                        point[3].is_number()) {
                        points.push_back({point[0].get<float>(), (std::max)(0.05f, point[1].get<float>()), (std::max)(0.0f, point[2].get<float>()),
                                          (std::max)(0.0f, point[3].get<float>())});
                    }
                }
                if (!points.empty()) {
                    config.growth.points = std::move(points);
                }
            }
            number(growth, "hpPerMinute", config.growth.hpPerMinute);
            number(growth, "speedPerMinute", config.growth.speedPerMinute);
            number(growth, "speedMax", config.growth.speedMax);
            config.growth.hpPerMinute = (std::clamp)(config.growth.hpPerMinute, 0.5f, 3.0f);
            config.growth.speedPerMinute = (std::clamp)(config.growth.speedPerMinute, 0.0f, 1.0f);
            config.growth.speedMax = (std::clamp)(config.growth.speedMax, 1.0f, 3.0f);
        }
        if (shapes.contains("weights") && shapes.at("weights").is_array()) {
            std::vector<SpawnConfig::ShapeWeights> weights;
            for (const auto& entry : shapes.at("weights")) {
                SpawnConfig::ShapeWeights w;
                number(entry, "from", w.from);
                number(entry, "square", w.weights[0]);
                number(entry, "triangle", w.weights[1]);
                number(entry, "pentagon", w.weights[2]);
                weights.push_back(w);
            }
            if (!weights.empty()) {
                config.shapeWeights = std::move(weights);
            }
        }
    }
    if (data.contains("triangleSwarm")) {
        const auto& swarm = data.at("triangleSwarm");
        timed(swarm, config.swarm);
        number(swarm, "count", config.swarmCount);
        number(swarm, "spread", config.swarmSpread);
        number(swarm, "acceleration", config.swarmAcceleration);
        number(swarm, "maxSpeed", config.swarmMaxSpeed);
    }
    if (data.contains("tanks")) {
        const auto& tanks = data.at("tanks");
        timed(tanks, config.tanks);
        if (tanks.contains("types") && tanks.at("types").is_array()) {
            std::vector<std::string> types;
            for (const auto& type : tanks.at("types")) {
                if (type.is_string()) {
                    types.push_back(type.get<std::string>());
                }
            }
            if (!types.empty()) {
                config.tankTypes = std::move(types);
            }
        }
    }
    if (data.contains("bigPentagon")) {
        const auto& big = data.at("bigPentagon");
        timed(big, config.bigPentagon);
        number(big, "scale", config.bigPentagonScale);
        number(big, "hp", config.bigPentagonHp);
        number(big, "exp", config.bigPentagonExp);
    }
    if (data.contains("threat")) {
        const auto& threat = data.at("threat");
        auto& t = config.threat;
        number(threat, "stageSeconds", t.stageSeconds);
        number(threat, "maxStage", t.maxStage);
        number(threat, "enemyHpPerStage", t.enemyHpPerStage);
        number(threat, "swarmCountPerStage", t.swarmCountPerStage);
        number(threat, "swarmIntervalScalePerStage", t.swarmIntervalScalePerStage);
        number(threat, "swarmSpeedPerStage", t.swarmSpeedPerStage);
        number(threat, "tankMaxAlivePerStage", t.tankMaxAlivePerStage);
        number(threat, "ringFromStage", t.ringFromStage);
        number(threat, "ringInterval", t.ringInterval);
        number(threat, "ringCount", t.ringCount);
        number(threat, "ringRadius", t.ringRadius);
        t.stageSeconds = (std::max)(1.0f, t.stageSeconds);
        t.ringInterval = (std::max)(1.0f, t.ringInterval);
        t.swarmIntervalScalePerStage = (std::clamp)(t.swarmIntervalScalePerStage, 0.2f, 2.0f);
    }
    if (data.contains("telegraph")) {
        const auto& telegraph = data.at("telegraph");
        number(telegraph, "lead", config.telegraph.lead);
        number(telegraph, "maxChasers", config.telegraph.maxChasers);
        config.telegraph.lead = (std::max)(0.0f, config.telegraph.lead);
    }
    if (data.contains("heavySquare")) {
        const auto& heavy = data.at("heavySquare");
        auto& h = config.heavySquare;
        number(heavy, "fromStage", h.fromStage);
        number(heavy, "interval", h.interval);
        number(heavy, "count", h.count);
        number(heavy, "scale", h.scale);
        number(heavy, "hpScale", h.hpScale);
        number(heavy, "acceleration", h.acceleration);
        number(heavy, "maxSpeed", h.maxSpeed);
        h.interval = (std::max)(0.5f, h.interval);
    }
    if (data.contains("lungePentagon")) {
        const auto& lunge = data.at("lungePentagon");
        auto& l = config.lungePentagon;
        number(lunge, "fromStage", l.fromStage);
        number(lunge, "chance", l.chance);
        number(lunge, "acceleration", l.acceleration);
        number(lunge, "maxSpeed", l.maxSpeed);
        number(lunge, "lungeSpeed", l.lungeSpeed);
        number(lunge, "interval", l.interval);
        number(lunge, "windup", l.windup);
        number(lunge, "duration", l.duration);
        l.interval = (std::max)(l.windup + l.duration + 0.1f, l.interval);
    }
    if (data.contains("rival")) {
        const auto& rival = data.at("rival");
        number(rival, "hp", config.rival.hp);
        number(rival, "exp", config.rival.exp);
        number(rival, "spawnCountScale", config.rival.spawnCountScale);
        number(rival, "spawnMaxScale", config.rival.spawnMaxScale);
        config.rival.spawnCountScale = (std::clamp)(config.rival.spawnCountScale, 0.0f, 2.0f);
        config.rival.spawnMaxScale = (std::clamp)(config.rival.spawnMaxScale, 0.0f, 2.0f);
        auto& r = config.rival;
        number(rival, "homingCount", r.homingCount);
        number(rival, "homingSpeed", r.homingSpeed);
        number(rival, "homingTurn", r.homingTurn);
        number(rival, "homingSeconds", r.homingSeconds);
        number(rival, "dashWarning", r.dashWarning);
        number(rival, "dashLine", r.dashLine);
        number(rival, "dashShake", r.dashShake);
        r.homingCount = (std::clamp)(r.homingCount, 0, 6);
        r.homingSpeed = (std::clamp)(r.homingSpeed, 0.1f, 2.0f);
        r.homingTurn = (std::clamp)(r.homingTurn, 0.0f, 360.0f);
        r.homingSeconds = (std::clamp)(r.homingSeconds, 0.5f, 10.0f);
        r.dashWarning = (std::clamp)(r.dashWarning, 0.0f, 3.0f);
        r.dashLine = (std::clamp)(r.dashLine, 0.02f, 1.0f);
        r.dashShake = (std::clamp)(r.dashShake, 0.0f, 1.0f);
        if (rival.is_object() && rival.contains("enabled") && rival.at("enabled").is_boolean()) {
            config.rival.enabled = rival.at("enabled").get<bool>();
        }
    }
    if (data.contains("experience")) {
        const auto& experience = data.at("experience");
        number(experience, "magnetRadius", config.magnetRadius);
        number(experience, "collectRadius", config.collectRadius);
        number(experience, "valuePerShard", config.valuePerShard);
        number(experience, "maxShards", config.maxShards);
        number(experience, "maxLevel", config.maxLevel);
        if (experience.contains("levelCurve")) {
            const auto& curve = experience.at("levelCurve");
            number(curve, "base", config.levelBase);
            number(curve, "growth", config.levelGrowth);
            number(curve, "power", config.levelPower);
        }
    }
    if (data.contains("damageNumbers")) {
        const auto& numbers = data.at("damageNumbers");
        if (numbers.contains("enabled") && numbers.at("enabled").is_boolean()) {
            config.damageNumbers.enabled = numbers.at("enabled").get<bool>();
        }
        number(numbers, "maxActive", config.damageNumbers.maxActive);
        number(numbers, "lifeSeconds", config.damageNumbers.lifeSeconds);
        number(numbers, "scale", config.damageNumbers.scale);
        number(numbers, "bigRatio", config.damageNumbers.bigRatio);
        number(numbers, "mergeSeconds", config.damageNumbers.mergeSeconds);
        number(numbers, "critScale", config.damageNumbers.critScale);
        number(numbers, "alpha", config.damageNumbers.alpha);
        number(numbers, "bigScale", config.damageNumbers.bigScale);
        number(numbers, "nearRadius", config.damageNumbers.nearRadius);
        number(numbers, "nearAlpha", config.damageNumbers.nearAlpha);
        config.damageNumbers.alpha = (std::clamp)(config.damageNumbers.alpha, 0.0f, 1.0f);
        config.damageNumbers.bigScale = (std::clamp)(config.damageNumbers.bigScale, 0.5f, 4.0f);
        config.damageNumbers.nearRadius = (std::clamp)(config.damageNumbers.nearRadius, 0.0f, 20.0f);
        config.damageNumbers.nearAlpha = (std::clamp)(config.damageNumbers.nearAlpha, 0.0f, 1.0f);
        if (numbers.contains("enemyHpBars") && numbers.at("enemyHpBars").is_boolean()) {
            config.damageNumbers.enemyHpBars = numbers.at("enemyHpBars").get<bool>();
        }
        config.damageNumbers.maxActive = (std::clamp)(config.damageNumbers.maxActive, 1, 80);
        config.damageNumbers.critScale = (std::clamp)(config.damageNumbers.critScale, 0.5f, 4.0f);
    }
    if (data.contains("hud") && data.at("hud").is_object()) {
        const auto& hud = data.at("hud");
        if (hud.contains("compact") && hud.at("compact").is_boolean()) {
            config.hud.compact = hud.at("compact").get<bool>();
        }
        number(hud, "scale", config.hud.scale);
        number(hud, "offset", config.hud.offset);
        if (hud.contains("hurtNumbers") && hud.at("hurtNumbers").is_boolean()) {
            config.hud.hurtNumbers = hud.at("hurtNumbers").get<bool>();
        }
        if (hud.contains("levelUpScreen") && hud.at("levelUpScreen").is_boolean()) {
            config.hud.levelUpScreen = hud.at("levelUpScreen").get<bool>();
        }
        if (hud.contains("levelUpEffect") && hud.at("levelUpEffect").is_boolean()) {
            config.hud.levelUpEffect = hud.at("levelUpEffect").get<bool>();
        }
        number(hud, "levelUpSlow", config.hud.levelUpSlow);
        config.hud.levelUpSlow = (std::clamp)(config.hud.levelUpSlow, 0.0f, 2.0f);
        number(hud, "hurtScale", config.hud.hurtScale);
        number(hud, "hurtEdge", config.hud.hurtEdge);
        number(hud, "hurtShake", config.hud.hurtShake);
        number(hud, "blastShake", config.hud.blastShake);
        number(hud, "cinematicTilt", config.hud.cinematicTilt);
        config.hud.cinematicTilt = (std::clamp)(config.hud.cinematicTilt, 0.0f, 2.0f);
        config.hud.blastShake = (std::clamp)(config.hud.blastShake, 0.0f, 3.0f);
        config.hud.hurtScale = (std::clamp)(config.hud.hurtScale, 0.4f, 3.0f);
        config.hud.hurtEdge = (std::clamp)(config.hud.hurtEdge, 0.0f, 1.0f);
        config.hud.hurtShake = (std::clamp)(config.hud.hurtShake, 0.0f, 3.0f);
        config.hud.scale = (std::clamp)(config.hud.scale, 0.4f, 3.0f);
        config.hud.offset = (std::clamp)(config.hud.offset, -200.0f, 200.0f);
    }
    if (data.contains("heat")) {
        const auto& heat = data.at("heat");
        number(heat, "max", config.heat.maxHeat);
        number(heat, "perShot", config.heat.heatPerShot);
        number(heat, "coolDelay", config.heat.coolDelay);
        number(heat, "coolPerSecond", config.heat.coolPerSecond);
        number(heat, "coolPerSecondWhileFiring", config.heat.coolPerSecondWhileFiring);
        number(heat, "overheatSeconds", config.heat.overheatSeconds);
        if (heat.is_object() && heat.contains("enabled") && heat.at("enabled").is_boolean()) {
            config.heat.enabled = heat.at("enabled").get<bool>();
        }
        config.heat.maxHeat = (std::max)(1.0f, config.heat.maxHeat);
    }
    if (data.contains("forms") && data.at("forms").is_object()) {
        const auto& forms = data.at("forms");
        for (auto& form : config.forms) {
            if (!forms.contains(form.key)) {
                continue;
            }
            const auto& item = forms.at(form.key);
            number(item, "reloadScale", form.reloadScale);
            number(item, "damageScale", form.damageScale);
            number(item, "speedScale", form.speedScale);
            number(item, "heatScale", form.heatScale);
            number(item, "barrelLength", form.barrelLength);
            number(item, "fanAngle", form.fanAngle);
            number(item, "spreadDeg", form.spreadDeg);
            number(item, "wallBounces", form.wallBounces);
            number(item, "markHits", form.markHits);
            number(item, "chainExtraTargets", form.chainExtraTargets);
            number(item, "chainRadiusScale", form.chainRadiusScale);
            number(item, "railWidth", form.railWidth);
            number(item, "railPierce", form.railPierce);
            form.markHits = (std::clamp)(form.markHits, 1, 8);
            form.wallBounces = (std::clamp)(form.wallBounces, 0, 8);
            number(item, "railPower", form.railPower);
            number(item, "railHeatBase", form.railHeatBase);
            number(item, "railHeatPerCharge", form.railHeatPerCharge);
            form.reloadScale = (std::max)(0.05f, form.reloadScale);
        }
    }
    if (data.contains("weapons") && data.at("weapons").is_object()) {
        const auto& weapons = data.at("weapons");
        // 既定の武器は値を上書きし、知らない名前で name のあるものは新しい武器として足す。
        for (const auto& item : weapons.items()) {
            if (!item.value().is_object() || item.key() == "reserve") {
                continue;
            }
            int index = FindWeapon(config.weapons, item.key());
            if (index < 0) {
                if (!item.value().contains("name")) {
                    continue;
                }
                WeaponDefinition added{};
                added.key = item.key();
                config.weapons.push_back(added);
                index = static_cast<int>(config.weapons.size()) - 1;
            }
            auto& weapon = config.weapons[static_cast<size_t>(index)];
            const auto& value = item.value();
            auto text = [&](const char* key, std::string& out) {
                if (value.contains(key) && value.at(key).is_string()) {
                    out = value.at(key).get<std::string>();
                }
            };
            text("name", weapon.name);
            std::string form;
            text("form", form);
            if (!form.empty()) {
                weapon.form = FindForm(config.forms, form);
            }
            number(value, "railAmmoCost", weapon.railAmmoCost);
            number(value, "damageScale", weapon.damageScale);
            number(value, "reloadScale", weapon.reloadScale);
            number(value, "speedScale", weapon.speedScale);
            number(value, "heatScale", weapon.heatScale);
            number(value, "spreadDeg", weapon.spreadDeg);
            number(value, "blastRadius", weapon.blastRadius);
            number(value, "blastCenter", weapon.blastCenter);
            number(value, "blastSplash", weapon.blastSplash);
            if (value.contains("heavyBarrel") && value.at("heavyBarrel").is_boolean()) {
                weapon.heavyBarrel = value.at("heavyBarrel").get<bool>();
            }
            number(value, "homingPower", weapon.homingPower);
            if (value.contains("railCharge") && value.at("railCharge").is_boolean()) {
                weapon.railCharge = value.at("railCharge").get<bool>();
            }
            weapon.railAmmoCost = (std::max)(1, weapon.railAmmoCost);
            weapon.reloadScale = (std::max)(0.05f, weapon.reloadScale);
        }
    }
    if (data.contains("heroes") && data.at("heroes").is_object()) {
        // 機体（計画書 p4）。キーが機体の名前、値が主武器と4つの技。知らないキーの機体は足す。
        const auto& heroes = data.at("heroes");
        if (heroes.contains("enabled") && heroes.at("enabled").is_boolean()) {
            config.heroes.enabled = heroes.at("enabled").get<bool>();
        }
        if (heroes.contains("start") && heroes.at("start").is_string()) {
            config.heroes.start = heroes.at("start").get<std::string>();
        }
        if (heroes.contains("moveScale") && heroes.at("moveScale").is_number()) {
            config.heroes.moveScale = (std::clamp)(heroes.at("moveScale").get<float>(), 0.2f, 2.0f);
        }
        if (heroes.contains("single") && heroes.at("single").is_boolean()) {
            config.heroes.single = heroes.at("single").get<bool>();
        }
        if (heroes.contains("autoFire") && heroes.at("autoFire").is_boolean()) {
            config.heroes.autoFire = heroes.at("autoFire").get<bool>();
        }
        number(heroes, "walkSpeed", config.heroes.walkSpeed);
        config.heroes.walkSpeed = (std::clamp)(config.heroes.walkSpeed, 0.0f, 40.0f);
        if (heroes.contains("levelUps") && heroes.at("levelUps").is_boolean()) {
            config.heroes.levelUps = heroes.at("levelUps").get<bool>();
        }
        if (heroes.contains("subWeapons") && heroes.at("subWeapons").is_boolean()) {
            config.heroes.subWeapons = heroes.at("subWeapons").get<bool>();
        }
        number(heroes, "perkMaxTier", config.heroes.perkMaxTier);
        if (heroes.contains("heroSkills") && heroes.at("heroSkills").is_boolean()) {
            config.heroes.heroSkills = heroes.at("heroSkills").get<bool>();
        }
        number(heroes, "subWeaponSlots", config.heroes.subWeaponSlots);
        number(heroes, "perkSlots", config.heroes.perkSlots);
        number(heroes, "fillerHeal", config.heroes.fillerHeal);
        number(heroes, "fillerMaxHp", config.heroes.fillerMaxHp);
        number(heroes, "fillerPower", config.heroes.fillerPower);
        number(heroes, "healDropChance", config.heroes.healDropChance);
        number(heroes, "healDropHeal", config.heroes.healDropHeal);
        number(heroes, "healDropLife", config.heroes.healDropLife);
        number(heroes, "healDropMax", config.heroes.healDropMax);
        number(heroes, "mainOfferPity", config.heroes.mainOfferPity);
        number(heroes, "subWeaponPower", config.heroes.subWeaponPower);
        config.heroes.mainOfferPity = (std::clamp)(config.heroes.mainOfferPity, 0, 20);
        config.heroes.subWeaponPower = (std::clamp)(config.heroes.subWeaponPower, 0.1f, 10.0f);
        config.heroes.perkMaxTier = (std::clamp)(config.heroes.perkMaxTier, 1, 9);
        config.heroes.subWeaponSlots = (std::clamp)(config.heroes.subWeaponSlots, 0, 12);
        config.heroes.perkSlots = (std::clamp)(config.heroes.perkSlots, 0, 12);
        config.heroes.fillerHeal = (std::clamp)(config.heroes.fillerHeal, 0.0f, 1.0f);
        config.heroes.fillerMaxHp = (std::clamp)(config.heroes.fillerMaxHp, 0, 500);
        config.heroes.fillerPower = (std::clamp)(config.heroes.fillerPower, 0.0f, 1.0f);
        config.heroes.healDropChance = (std::clamp)(config.heroes.healDropChance, 0.0f, 1.0f);
        config.heroes.healDropHeal = (std::clamp)(config.heroes.healDropHeal, 0.0f, 1.0f);
        config.heroes.healDropLife = (std::clamp)(config.heroes.healDropLife, 0.0f, 600.0f);
        config.heroes.healDropMax = (std::clamp)(config.heroes.healDropMax, 0, 64);
        for (const auto& item : heroes.items()) {
            if (!item.value().is_object()) {
                continue;
            }
            const std::string key = item.key();
            int index = FindHero(config.heroes.heroes, key);
            if (index < 0) {
                HeroDefinition added{};
                added.key = key;
                config.heroes.heroes.push_back(added);
                index = static_cast<int>(config.heroes.heroes.size()) - 1;
            }
            auto& hero = config.heroes.heroes[static_cast<size_t>(index)];
            const auto& value = item.value();
            if (value.contains("name") && value.at("name").is_string()) {
                hero.name = value.at("name").get<std::string>();
            }
            if (value.contains("primary") && value.at("primary").is_string()) {
                hero.primary = value.at("primary").get<std::string>();
            }
            number(value, "ultimateCharge", hero.ultimateCharge);
            number(value, "primaryHeatScale", hero.primaryHeatScale);
            number(value, "maxHp", hero.maxHp);
            number(value, "unlockCost", hero.unlockCost);
            number(value, "walkSpeed", hero.walkSpeed);
            number(value, "critChance", hero.critChance);
            if (value.contains("innatePerk") && value.at("innatePerk").is_string()) {
                hero.innatePerk = value.at("innatePerk").get<std::string>();
            }
            number(value, "innatePerkTier", hero.innatePerkTier);
            hero.walkSpeed = (std::clamp)(hero.walkSpeed, 0.0f, 40.0f);
            hero.critChance = (std::clamp)(hero.critChance, 0.0f, 0.9f);
            hero.innatePerkTier = (std::clamp)(hero.innatePerkTier, 1, 10);
            if (value.contains("unlockFirst") && value.at("unlockFirst").is_boolean()) {
                hero.unlockFirst = value.at("unlockFirst").get<bool>();
            }
            hero.unlockCost = (std::max)(0, hero.unlockCost);
            hero.maxHp = (std::max)(0, hero.maxHp);
            hero.primaryHeatScale = (std::max)(0.0f, hero.primaryHeatScale);
            hero.ultimateCharge = (std::max)(1.0f, hero.ultimateCharge);
            // 技を1つ読む（主武器の部品 primaryAbility と、Q の ultimate で同じ書き方）。
            auto readAbility = [&](const nlohmann::json& abilityValue, AbilityDefinition& ability) {
                if (abilityValue.contains("kind") && abilityValue.at("kind").is_string()) {
                    ability.kind = FindAbilityKind(abilityValue.at("kind").get<std::string>());
                }
                if (abilityValue.contains("name") && abilityValue.at("name").is_string()) {
                    ability.name = abilityValue.at("name").get<std::string>();
                }
                number(abilityValue, "cooldown", ability.cooldown);
                number(abilityValue, "duration", ability.duration);
                number(abilityValue, "power", ability.power);
                number(abilityValue, "radius", ability.radius);
                number(abilityValue, "rate", ability.rate);
                number(abilityValue, "size", ability.size);
                number(abilityValue, "angle", ability.angle);
                number(abilityValue, "push", ability.push);
                number(abilityValue, "count", ability.count);
                ability.cooldown = (std::max)(0.0f, ability.cooldown);
                ability.duration = (std::max)(0.0f, ability.duration);
                ability.size = (std::max)(0.0f, ability.size);
            };
            if (value.contains("primaryAbility") && value.at("primaryAbility").is_object()) {
                readAbility(value.at("primaryAbility"), hero.primaryAbility);
            }
            if (value.contains("ultimate") && value.at("ultimate").is_object()) {
                readAbility(value.at("ultimate"), hero.ultimate);
            }
            auto readText = [&value](const char* textKey, std::string& out) {
                if (value.contains(textKey) && value.at(textKey).is_string()) {
                    out = value.at(textKey).get<std::string>();
                }
            };
            readText("text", hero.text);
            // 固有の働きと見た目（計画書 p16）。
            if (value.contains("trait") && value.at("trait").is_object()) {
                const auto& traitValue = value.at("trait");
                if (traitValue.contains("kind") && traitValue.at("kind").is_string()) {
                    hero.trait.kind = FindTraitKind(traitValue.at("kind").get<std::string>());
                }
                if (traitValue.contains("name") && traitValue.at("name").is_string()) {
                    hero.trait.name = traitValue.at("name").get<std::string>();
                }
                number(traitValue, "value", hero.trait.value);
                number(traitValue, "limit", hero.trait.limit);
                number(traitValue, "seconds", hero.trait.seconds);
                number(traitValue, "radius", hero.trait.radius);
            }
            if (value.contains("look") && value.at("look").is_object()) {
                const auto& lookValue = value.at("look");
                if (lookValue.contains("shape") && lookValue.at("shape").is_string()) {
                    hero.look.shape = lookValue.at("shape").get<std::string>();
                }
                if (lookValue.contains("slashFill") && lookValue.at("slashFill").is_string()) {
                    hero.look.slashFill = lookValue.at("slashFill").get<std::string>() == "glow" ? SlashFill::Glow : SlashFill::Dark;
                }
                number(lookValue, "red", hero.look.color[0]);
                number(lookValue, "green", hero.look.color[1]);
                number(lookValue, "blue", hero.look.color[2]);
            }
        }
    }
    if (data.contains("stages") && data.at("stages").is_object()) {
        number(data.at("stages"), "swarmScale", config.stages.swarmScale);
    }
    if (data.contains("timeline") && data.at("timeline").is_array()) {
        config.timeline.clear();
        for (const auto& item : data.at("timeline")) {
            if (!item.is_object()) {
                continue;
            }
            SpawnConfig::TimelineEvent event;
            number(item, "at", event.at);
            number(item, "count", event.count);
            number(item, "speed", event.speed);
            number(item, "radius", event.radius);
            number(item, "hp", event.hp);
            number(item, "scale", event.scale);
            number(item, "exp", event.exp);
            number(item, "rewards", event.rewards);
            number(item, "duration", event.duration);
            number(item, "intervalScale", event.intervalScale);
            number(item, "countScale", event.countScale);
            number(item, "maxAliveAdd", event.maxAliveAdd);
            number(item, "gap", event.gap);
            number(item, "warn", event.warn);
            event.gap = (std::clamp)(event.gap, 0.0f, 300.0f);
            event.warn = (std::clamp)(event.warn, 0.0f, 10.0f);
            for (auto [key, target] : {std::pair<const char*, std::string*>{"kind", &event.kind}, {"shape", &event.shape}, {"side", &event.side},
                                       {"text", &event.text}}) {
                if (item.contains(key) && item.at(key).is_string()) {
                    *target = item.at(key).get<std::string>();
                }
            }
            config.timeline.push_back(event);
        }
        std::stable_sort(config.timeline.begin(), config.timeline.end(), [](const SpawnConfig::TimelineEvent& a, const SpawnConfig::TimelineEvent& b) {
            return a.at < b.at;
        });
    }
    if (data.contains("waves") && data.at("waves").is_object()) {
        const auto& waves = data.at("waves");
        number(waves, "count", config.waves.count);
        number(waves, "seconds", config.waves.seconds);
        number(waves, "bossDelay", config.waves.bossDelay);
        auto readList = [&](const char* key, auto& values) {
            if (waves.contains(key) && waves.at(key).is_array()) {
                values.clear();
                for (const auto& value : waves.at(key)) {
                    if (value.is_number()) {
                        values.push_back(value.get<typename std::remove_reference_t<decltype(values)>::value_type>());
                    }
                }
            }
        };
        readList("threatOffset", config.waves.threatOffset);
        readList("enemyHp", config.waves.enemyHp);
        if (waves.contains("points") && waves.at("points").is_object()) {
            const auto& points = waves.at("points");
            number(points, "triangle", config.waves.triangle);
            number(points, "square", config.waves.square);
            number(points, "pentagon", config.waves.pentagon);
            number(points, "heavySquare", config.waves.heavySquare);
            number(points, "bigPentagon", config.waves.bigPentagon);
            number(points, "tank", config.waves.tank);
            number(points, "boss", config.waves.boss);
        }
        if (waves.contains("score") && waves.at("score").is_object()) {
            const auto& score = waves.at("score");
            number(score, "perWave", config.waves.scorePerWave);
            number(score, "perPoint", config.waves.scorePerPoint);
            number(score, "boss", config.waves.scoreBoss);
            number(score, "firstClear", config.waves.scoreFirstClear);
        }
        // 0 なら波は無く、始めからボスの波だけ（1つのステージを bossDelay 秒で遊ぶ。計画書 p7 の E6）。
        config.waves.count = (std::clamp)(config.waves.count, 0, 20);
        config.waves.seconds = (std::max)(5.0f, config.waves.seconds);
        config.waves.bossDelay = (std::max)(0.0f, config.waves.bossDelay);
        if (config.waves.threatOffset.empty()) {
            config.waves.threatOffset.push_back(0);
        }
        if (config.waves.enemyHp.empty()) {
            config.waves.enemyHp.push_back(1.0f);
        }
    }
    if (data.contains("shop") && data.at("shop").is_object()) {
        const auto& shop = data.at("shop");
        number(shop, "offerCount", config.shop.offerCount);
        number(shop, "rerollCost", config.shop.rerollCost);
        number(shop, "rerollStep", config.shop.rerollStep);
        if (shop.contains("upgradePrices") && shop.at("upgradePrices").is_array()) {
            for (size_t i = 0; i < config.shop.upgradePrices.size() && i < shop.at("upgradePrices").size(); ++i) {
                if (shop.at("upgradePrices")[i].is_number()) {
                    config.shop.upgradePrices[i] = (std::max)(0, shop.at("upgradePrices")[i].get<int>());
                }
            }
        }
        if (shop.contains("perks")) {
            ReadPerks(shop.at("perks"), config.shop.perks);
        }
        config.shop.offerCount = (std::clamp)(config.shop.offerCount, 1, 8);
        config.shop.rerollCost = (std::max)(0, config.shop.rerollCost);
        config.shop.rerollStep = (std::max)(0, config.shop.rerollStep);
    }
    if (data.contains("subWeapons")) {
        ReadSubWeapons(data.at("subWeapons"), config.subWeapons);
    }
    if (data.contains("health") && data.at("health").is_object()) {
        const auto& health = data.at("health");
        number(health, "maxHitRatio", config.health.maxHitRatio);
        number(health, "maxPerSecondRatio", config.health.maxPerSecondRatio);
        number(health, "sameSourceSeconds", config.health.sameSourceSeconds);
        number(health, "woundRatio", config.health.woundRatio);
        number(health, "repairCost", config.health.repairCost);
        number(health, "repairHeal", config.health.repairHeal);
        number(health, "contactKnockback", config.health.contactKnockback);
        number(health, "hurtInvincible", config.health.hurtInvincible);
        config.health.contactKnockback = (std::clamp)(config.health.contactKnockback, 0.0f, 3.0f);
        config.health.hurtInvincible = (std::clamp)(config.health.hurtInvincible, 0.0f, 3.0f);
        config.health.maxHitRatio = (std::clamp)(config.health.maxHitRatio, 0.01f, 1.0f);
        config.health.maxPerSecondRatio = (std::clamp)(config.health.maxPerSecondRatio, 0.01f, 1.0f);
        config.health.sameSourceSeconds = (std::max)(0.0f, config.health.sameSourceSeconds);
        config.health.woundRatio = (std::clamp)(config.health.woundRatio, 0.0f, 1.0f);
        config.health.repairCost = (std::max)(0, config.health.repairCost);
        config.health.repairHeal = (std::max)(0, config.health.repairHeal);
    }
    if (data.contains("audio") && data.at("audio").is_object()) {
        const auto& audio = data.at("audio");
        number(audio, "musicVolume", config.audio.musicVolume);
        number(audio, "effectsVolume", config.audio.effectsVolume);
        number(audio, "fadeSeconds", config.audio.fadeSeconds);
        number(audio, "duckRatio", config.audio.duckRatio);
        // 書いてある音だけを上書き・追加する（書いていない音は既定のまま）。
        auto readCues = [&](const char* key, std::map<std::string, AudioCue>& cues) {
            if (!audio.contains(key) || !audio.at(key).is_object()) {
                return;
            }
            for (const auto& item : audio.at(key).items()) {
                if (!item.value().is_object()) {
                    continue;
                }
                AudioCue& cue = cues[item.key()];
                if (item.value().contains("file") && item.value().at("file").is_string()) {
                    cue.file = item.value().at("file").get<std::string>();
                }
                number(item.value(), "volume", cue.volume);
                number(item.value(), "pitch", cue.pitch);
                number(item.value(), "pitchJitter", cue.pitchJitter);
                number(item.value(), "cooldown", cue.cooldown);
                number(item.value(), "voices", cue.voices);
            }
        };
        readCues("music", config.audio.music);
        readCues("cues", config.audio.cues);
    }
    if (data.contains("glow") && data.at("glow").is_object()) {
        const auto& glow = data.at("glow");
        auto& out = config.glow;
        number(glow, "trailBloomIntensity", out.trailBloomIntensity);
        number(glow, "trailBloomGain", out.trailBloomGain);
        number(glow, "trailBloomScatter", out.trailBloomScatter);
        number(glow, "trailBloomRadius", out.trailBloomRadius);
        number(glow, "trailTailBrightness", out.trailTailBrightness);
        number(glow, "trailFadeCurve", out.trailFadeCurve);
        number(glow, "trailTailWidth", out.trailTailWidth);
        number(glow, "trailSeconds", out.trailSeconds);
        number(glow, "lootRingRadius", out.lootRingRadius);
        number(glow, "lootRingWidth", out.lootRingWidth);
        number(glow, "lootTrailSeconds", out.lootTrailSeconds);
        number(glow, "lootTrailWidth", out.lootTrailWidth);
        number(glow, "collectFlashSeconds", out.collectFlashSeconds);
        number(glow, "collectFlashRadius", out.collectFlashRadius);
        out.trailBloomScatter = (std::clamp)(out.trailBloomScatter, 0.0f, 0.9f);
        out.trailBloomRadius = (std::clamp)(out.trailBloomRadius, 0.25f, 2.0f);
        if (glow.contains("neon") && glow.at("neon").is_object()) {
            const auto& neon = glow.at("neon");
            auto& look = out.neon;
            if (neon.contains("enabled") && neon.at("enabled").is_boolean()) {
                look.enabled = neon.at("enabled").get<bool>();
            }
            if (neon.contains("flatBody") && neon.at("flatBody").is_boolean()) {
                look.flatBody = neon.at("flatBody").get<bool>();
            }
            number(neon, "enemyLine", look.enemyLine);
            number(neon, "nebula", look.nebula);
            number(neon, "colorShift", look.colorShift);
            number(neon, "persistence", look.persistence);
            number(neon, "scanline", look.scanline);
            number(neon, "enemyGrid", look.enemyGrid);
            look.enemyGrid = (std::clamp)(look.enemyGrid, 0.0f, 3.0f);
            if (neon.contains("temporal") && neon.at("temporal").is_boolean()) {
                look.temporal = neon.at("temporal").get<bool>();
            }
            number(neon, "nearGlow", look.nearGlow);
            number(neon, "nearGlowRadius", look.nearGlowRadius);
            look.persistence = (std::clamp)(look.persistence, 0.0f, 1.3f);
            look.scanline = (std::clamp)(look.scanline, 0.0f, 3.0f);
            look.nearGlow = (std::clamp)(look.nearGlow, 0.0f, 4.0f);
            look.nearGlowRadius = (std::clamp)(look.nearGlowRadius, 0.05f, 2.0f);
            look.enemyLine = (std::clamp)(look.enemyLine, 0.1f, 3.0f);
            look.nebula = (std::clamp)(look.nebula, 0.0f, 3.0f);
            look.colorShift = (std::clamp)(look.colorShift, 0.0f, 3.0f);
            number(neon, "enemyCoreWhite", look.enemyCoreWhite);
            number(neon, "enemyCoreIntensity", look.enemyCoreIntensity);
            number(neon, "enemyHaloIntensity", look.enemyHaloIntensity);
            number(neon, "enemyHaloWidth", look.enemyHaloWidth);
            number(neon, "enemyColor", look.enemyColor);
            number(neon, "worldGrid", look.worldGrid);
            number(neon, "localGrid", look.localGrid);
            number(neon, "walls", look.walls);
            number(neon, "floorLight", look.floorLight);
            number(neon, "bloom", look.bloom);
            number(neon, "crowdBloom", look.crowdBloom);
            number(neon, "crowdCount", look.crowdCount);
            look.enemyCoreWhite = (std::clamp)(look.enemyCoreWhite, 0.0f, 1.0f);
            look.crowdCount = (std::max)(1.0f, look.crowdCount);
        }
        if (glow.contains("effects") && glow.at("effects").is_object()) {
            const auto& effects = glow.at("effects");
            auto& look = out.effects;
            if (effects.contains("enabled") && effects.at("enabled").is_boolean()) {
                look.enabled = effects.at("enabled").get<bool>();
            }
            if (effects.contains("topMost") && effects.at("topMost").is_boolean()) {
                look.topMost = effects.at("topMost").get<bool>();
            }
            number(effects, "line", look.line);
            number(effects, "brightness", look.brightness);
            number(effects, "debris", look.debris);
            number(effects, "sparks", look.sparks);
            number(effects, "ring", look.ring);
            number(effects, "clearRadius", look.clearRadius);
            number(effects, "clearAlpha", look.clearAlpha);
            number(effects, "glow", look.glow);
            number(effects, "edgeSpeed", look.edgeSpeed);
            look.edgeSpeed = (std::clamp)(look.edgeSpeed, 0.0f, 40.0f);
            number(effects, "edgeVary", look.edgeVary);
            look.edgeVary = (std::clamp)(look.edgeVary, 0.0f, 1.0f);
            number(effects, "edgeHold", look.edgeHold);
            look.edgeHold = (std::clamp)(look.edgeHold, 0.1f, 2.0f);
            number(effects, "edgeGap", look.edgeGap);
            look.edgeGap = (std::clamp)(look.edgeGap, 0.02f, 0.5f);
            number(effects, "edgeShift", look.edgeShift);
            look.edgeShift = (std::clamp)(look.edgeShift, 0.0f, 1.0f);
            number(effects, "edgeBright", look.edgeBright);
            look.edgeBright = (std::clamp)(look.edgeBright, 0.0f, 4.0f);
            number(effects, "edgeDrag", look.edgeDrag);
            look.edgeDrag = (std::clamp)(look.edgeDrag, 0.0f, 12.0f);
            number(effects, "edgeLong", look.edgeLong);
            look.edgeLong = (std::clamp)(look.edgeLong, 1.0f, 3.0f);
            number(effects, "soft", look.soft);
            look.soft = (std::clamp)(look.soft, 0.0f, 1.5f);
            number(effects, "softLife", look.softLife);
            look.softLife = (std::clamp)(look.softLife, 0.1f, 2.0f);
            number(effects, "overlap", look.overlap);
            look.overlap = (std::clamp)(look.overlap, 0.0f, 4.0f);
            number(effects, "edgeBlink", look.edgeBlink);
            look.edgeBlink = (std::clamp)(look.edgeBlink, 0, 4);
            if (effects.contains("calmBlink") && effects.at("calmBlink").is_boolean()) {
                look.calmBlink = effects.at("calmBlink").get<bool>();
            }
            number(effects, "birth", look.birth);
            number(effects, "flash", look.flash);
            number(effects, "crowd", look.crowd);
            number(effects, "plate", look.plate);
            number(effects, "plateFeather", look.plateFeather);
            if (effects.contains("edges") && effects.at("edges").is_boolean()) {
                look.edges = effects.at("edges").get<bool>();
            }
            look.glow = (std::clamp)(look.glow, 0.0f, 8.0f);
            look.birth = (std::clamp)(look.birth, 1.0f, 6.0f);
            look.flash = (std::clamp)(look.flash, 0.0f, 4.0f);
            look.crowd = (std::clamp)(look.crowd, 0.0f, 1.0f);
            look.plate = (std::clamp)(look.plate, 0.0f, 1.0f);
            look.plateFeather = (std::clamp)(look.plateFeather, 0.0f, 1.0f);
            look.line = (std::clamp)(look.line, 0.1f, 4.0f);
            look.brightness = (std::clamp)(look.brightness, 0.0f, 4.0f);
            look.debris = (std::clamp)(look.debris, 0.0f, 1.0f);
            look.sparks = (std::clamp)(look.sparks, 0.0f, 1.0f);
            look.ring = (std::clamp)(look.ring, 0.0f, 2.0f);
            look.clearRadius = (std::clamp)(look.clearRadius, 0.0f, 12.0f);
            look.clearAlpha = (std::clamp)(look.clearAlpha, 0.0f, 1.0f);
        }
        if (glow.contains("needle") && glow.at("needle").is_object()) {
            const auto& needle = glow.at("needle");
            auto& look = out.needle;
            if (needle.contains("enabled") && needle.at("enabled").is_boolean()) {
                look.enabled = needle.at("enabled").get<bool>();
            }
            number(needle, "line", look.line);
            number(needle, "back", look.back);
            number(needle, "front", look.front);
            number(needle, "tail", look.tail);
            number(needle, "tailAlpha", look.tailAlpha);
            number(needle, "brightness", look.brightness);
            number(needle, "nearGlow", look.nearGlow);
            number(needle, "bloom", look.bloom);
            look.line = (std::clamp)(look.line, 0.1f, 4.0f);
            look.back = (std::clamp)(look.back, 0.0f, 4.0f);
            look.front = (std::clamp)(look.front, 0.05f, 2.0f);
            look.tail = (std::clamp)(look.tail, 0.0f, 6.0f);
            look.tailAlpha = (std::clamp)(look.tailAlpha, 0.0f, 1.0f);
            look.brightness = (std::clamp)(look.brightness, 0.0f, 4.0f);
            look.nearGlow = (std::clamp)(look.nearGlow, 0.0f, 4.0f);
            look.bloom = (std::clamp)(look.bloom, 0.0f, 2.0f);
        }
        if (glow.contains("tank") && glow.at("tank").is_object()) {
            const auto& tank = glow.at("tank");
            auto& look = out.tank;
            if (tank.contains("enabled") && tank.at("enabled").is_boolean()) {
                look.enabled = tank.at("enabled").get<bool>();
            }
            number(tank, "line", look.line);
            number(tank, "brightness", look.brightness);
            number(tank, "nearGlow", look.nearGlow);
            number(tank, "scale", look.scale);
            number(tank, "turn", look.turn);
            number(tank, "flow", look.flow);
            number(tank, "red", look.color[0]);
            number(tank, "green", look.color[1]);
            number(tank, "blue", look.color[2]);
            look.line = (std::clamp)(look.line, 0.1f, 4.0f);
            look.brightness = (std::clamp)(look.brightness, 0.0f, 4.0f);
            look.nearGlow = (std::clamp)(look.nearGlow, 0.0f, 4.0f);
            look.scale = (std::clamp)(look.scale, 0.3f, 3.0f);
            look.turn = (std::clamp)(look.turn, 0.5f, 60.0f);
            look.flow = (std::clamp)(look.flow, 0.0f, 4.0f);
        }
        if (glow.contains("bossTank") && glow.at("bossTank").is_object()) {
            const auto& boss = glow.at("bossTank");
            auto& look = out.bossTank;
            if (boss.contains("enabled") && boss.at("enabled").is_boolean()) {
                look.enabled = boss.at("enabled").get<bool>();
            }
            number(boss, "scale", look.scale);
            number(boss, "brightness", look.brightness);
            number(boss, "red", look.color[0]);
            number(boss, "green", look.color[1]);
            number(boss, "blue", look.color[2]);
            number(boss, "bulletScale", look.bulletScale);
            number(boss, "bulletSpeed", look.bulletSpeed);
            number(boss, "bulletRed", look.bulletColor[0]);
            number(boss, "bulletGreen", look.bulletColor[1]);
            number(boss, "bulletBlue", look.bulletColor[2]);
            look.scale = (std::clamp)(look.scale, 0.5f, 4.0f);
            look.brightness = (std::clamp)(look.brightness, 0.0f, 4.0f);
            look.bulletScale = (std::clamp)(look.bulletScale, 0.5f, 4.0f);
            look.bulletSpeed = (std::clamp)(look.bulletSpeed, 0.2f, 2.0f);
        }
    }
    if (data.contains("elites") && data.at("elites").is_object()) {
        const auto& elites = data.at("elites");
        number(elites, "fromStage", config.elites.fromStage);
        number(elites, "erraticRatio", config.elites.erraticRatio);
        number(elites, "erraticStrength", config.elites.erraticStrength);
        number(elites, "erraticFrequency", config.elites.erraticFrequency);
        number(elites, "healerFirst", config.elites.healerFirst);
        number(elites, "healerInterval", config.elites.healerInterval);
        number(elites, "healerMaxAlive", config.elites.healerMaxAlive);
        number(elites, "healerHpScale", config.elites.healerHpScale);
        number(elites, "healerSpeed", config.elites.healerSpeed);
        number(elites, "healInterval", config.elites.healInterval);
        number(elites, "healRadius", config.elites.healRadius);
        number(elites, "healRatio", config.elites.healRatio);
        number(elites, "warperFirst", config.elites.warperFirst);
        number(elites, "warperInterval", config.elites.warperInterval);
        number(elites, "warperMaxAlive", config.elites.warperMaxAlive);
        number(elites, "warperHpScale", config.elites.warperHpScale);
        number(elites, "warpInterval", config.elites.warpInterval);
        number(elites, "warpDistance", config.elites.warpDistance);
        number(elites, "mineLayerFirst", config.elites.mineLayerFirst);
        number(elites, "mineLayerInterval", config.elites.mineLayerInterval);
        number(elites, "mineLayerMaxAlive", config.elites.mineLayerMaxAlive);
        number(elites, "mineLayerHpScale", config.elites.mineLayerHpScale);
        number(elites, "layInterval", config.elites.layInterval);
        number(elites, "mineMaxAlive", config.elites.mineMaxAlive);
        number(elites, "mineHp", config.elites.mineHp);
        number(elites, "mineArmSeconds", config.elites.mineArmSeconds);
        number(elites, "mineLifeSeconds", config.elites.mineLifeSeconds);
        number(elites, "mineTriggerRadius", config.elites.mineTriggerRadius);
        number(elites, "mineBlastRadius", config.elites.mineBlastRadius);
        number(elites, "mineDamage", config.elites.mineDamage);
    }
    return true;
}

/// @brief 設定を path に書き出す。元のファイルの説明（comment）や知らない項目は残し、項目の順番は決まった並びにする。
/// @note 調整パネルの保存に使う。数値は小数4桁に丸める。
inline bool SaveSpawnConfig(const std::string& path, const SpawnConfig& config, std::string& error)
{
    nlohmann::json data = nlohmann::json::object();
    if (std::ifstream input(path); input) {
        nlohmann::json existing = nlohmann::json::parse(input, nullptr, false);
        if (!existing.is_discarded() && existing.is_object()) {
            data = std::move(existing);
        }
    }
    auto round = [](float value) {
        return std::round(static_cast<double>(value) * 10000.0) / 10000.0;
    };
    auto section = [&](const char* key) -> nlohmann::json& {
        if (!data[key].is_object()) {
            data[key] = nlohmann::json::object();
        }
        return data[key];
    };
    auto timed = [&](nlohmann::json& object, const SpawnConfig::Timed& value, bool withMaxAlive) {
        object["from"] = round(value.from);
        object["interval"] = round(value.interval);
        if (withMaxAlive) {
            object["maxAlive"] = value.maxAlive;
        }
    };

    data["exitOpenSeconds"] = round(config.exitOpenSeconds);
    data["arenaMap"] = config.arenaMap;
    data["exitRadius"] = round(config.exitRadius);
    auto& ring = section("spawnRing");
    ring["minDistance"] = round(config.ringMinDistance);
    ring["maxDistance"] = round(config.ringMaxDistance);
    ring["maxPerSecond"] = round(config.maxSpawnsPerSecond);
    ring["screenEdge"] = config.ringScreenEdge;
    // 前のファイルに書き足す作りなので、既定値に戻した項目も、前の値が残っていれば書く（残ると次の読み込みで戻ってしまう）。
    if (config.spawnForward + config.spawnSide + config.spawnBack > 0.0f || ring.contains("forward") || ring.contains("side") ||
        ring.contains("back")) {
        ring["forward"] = round(config.spawnForward);
        ring["side"] = round(config.spawnSide);
        ring["back"] = round(config.spawnBack);
    }
    if (config.separation.radiusScale != 1.0f || config.separation.strength != 0.5f || config.separation.maxPush > 0.0f ||
        data.contains("separation")) {
        auto& separation = section("separation");
        separation["radiusScale"] = round(config.separation.radiusScale);
        separation["strength"] = round(config.separation.strength);
        separation["maxPush"] = round(config.separation.maxPush);
    }
    auto& shapes = section("shapes");
    if (config.shapeChase[0].second > 0.0f || config.shapeChase[1].second > 0.0f || config.shapeChase[2].second > 0.0f) {
        static constexpr std::array<const char*, 3> kChaseKeys{"square", "triangle", "pentagon"};
        for (size_t i = 0; i < kChaseKeys.size(); ++i) {
            shapes["chase"][kChaseKeys[i]] = {round(config.shapeChase[i].first), round(config.shapeChase[i].second)};
        }
    }
    shapes["targetAlive"] = nlohmann::json::array();
    for (const auto& [seconds, alive] : config.shapeTargetAlive) {
        shapes["targetAlive"].push_back({round(seconds), round(alive)});
    }
    shapes["overtimePerMinute"] = round(config.shapeOvertimePerMinute);
    if (config.growth.enabled || shapes.contains("growth")) {
        auto& growth = shapes["growth"];
        growth["enabled"] = config.growth.enabled;
        growth["points"] = nlohmann::json::array();
        for (const auto& point : config.growth.points) {
            growth["points"].push_back({round(point.at), round(point.interval), round(point.count), round(point.maxAlive)});
        }
        growth["hpPerMinute"] = round(config.growth.hpPerMinute);
        growth["speedPerMinute"] = round(config.growth.speedPerMinute);
        growth["speedMax"] = round(config.growth.speedMax);
    }
    shapes["weights"] = nlohmann::json::array();
    for (const auto& entry : config.shapeWeights) {
        shapes["weights"].push_back({{"from", round(entry.from)},
                                     {"square", round(entry.weights[0])},
                                     {"triangle", round(entry.weights[1])},
                                     {"pentagon", round(entry.weights[2])}});
    }
    auto& swarm = section("triangleSwarm");
    timed(swarm, config.swarm, false);
    swarm["count"] = config.swarmCount;
    swarm["spread"] = round(config.swarmSpread);
    swarm["acceleration"] = round(config.swarmAcceleration);
    swarm["maxSpeed"] = round(config.swarmMaxSpeed);
    auto& tanks = section("tanks");
    timed(tanks, config.tanks, true);
    tanks["types"] = config.tankTypes;
    auto& experience = section("experience");
    experience["magnetRadius"] = round(config.magnetRadius);
    experience["collectRadius"] = round(config.collectRadius);
    experience["valuePerShard"] = config.valuePerShard;
    experience["maxShards"] = config.maxShards;
    experience["maxLevel"] = config.maxLevel;
    experience["levelCurve"] = {{"base", round(config.levelBase)}, {"growth", round(config.levelGrowth)}, {"power", round(config.levelPower)}};
    auto& numbers = section("damageNumbers");
    numbers["enabled"] = config.damageNumbers.enabled;
    numbers["maxActive"] = config.damageNumbers.maxActive;
    numbers["lifeSeconds"] = round(config.damageNumbers.lifeSeconds);
    numbers["scale"] = round(config.damageNumbers.scale);
    numbers["bigRatio"] = round(config.damageNumbers.bigRatio);
    numbers["mergeSeconds"] = round(config.damageNumbers.mergeSeconds);
    numbers["critScale"] = round(config.damageNumbers.critScale);
    numbers["alpha"] = round(config.damageNumbers.alpha);
    numbers["bigScale"] = round(config.damageNumbers.bigScale);
    numbers["nearRadius"] = round(config.damageNumbers.nearRadius);
    numbers["nearAlpha"] = round(config.damageNumbers.nearAlpha);
    numbers["enemyHpBars"] = config.damageNumbers.enemyHpBars;
    if (config.hud.compact || config.hud.hurtNumbers || config.hud.levelUpScreen || config.hud.levelUpEffect || data.contains("hud")) {
        auto& hud = section("hud");
        hud["compact"] = config.hud.compact;
        hud["scale"] = round(config.hud.scale);
        hud["offset"] = round(config.hud.offset);
        hud["levelUpScreen"] = config.hud.levelUpScreen;
        hud["levelUpEffect"] = config.hud.levelUpEffect;
        hud["levelUpSlow"] = round(config.hud.levelUpSlow);
        hud["hurtNumbers"] = config.hud.hurtNumbers;
        hud["hurtScale"] = round(config.hud.hurtScale);
        hud["hurtEdge"] = round(config.hud.hurtEdge);
        hud["hurtShake"] = round(config.hud.hurtShake);
        hud["blastShake"] = round(config.hud.blastShake);
        hud["cinematicTilt"] = round(config.hud.cinematicTilt);
    }
    auto& heat = section("heat");
    heat["max"] = round(config.heat.maxHeat);
    heat["perShot"] = round(config.heat.heatPerShot);
    heat["coolDelay"] = round(config.heat.coolDelay);
    heat["coolPerSecond"] = round(config.heat.coolPerSecond);
    heat["coolPerSecondWhileFiring"] = round(config.heat.coolPerSecondWhileFiring);
    heat["overheatSeconds"] = round(config.heat.overheatSeconds);
    auto& forms = section("forms");
    for (const auto& form : config.forms) {
        auto& item = forms[form.key];
        item["reloadScale"] = round(form.reloadScale);
        item["damageScale"] = round(form.damageScale);
        item["speedScale"] = round(form.speedScale);
        item["heatScale"] = round(form.heatScale);
        item["barrelLength"] = round(form.barrelLength);
        if (form.fanAngle > 0.0f) {
            item["fanAngle"] = round(form.fanAngle);
        }
        if (form.spreadDeg >= 0.0f) {
            item["spreadDeg"] = round(form.spreadDeg);
        }
        if (form.wallBounces > 0) {
            item["wallBounces"] = form.wallBounces;
        }
        if (form.markDetonation) {
            item["markHits"] = form.markHits;
        }
        if (form.chainExtraTargets > 0) {
            item["chainExtraTargets"] = form.chainExtraTargets;
            item["chainRadiusScale"] = round(form.chainRadiusScale);
        }
        if (form.railPierce > 0 || form.railWidth != 1.0f) {
            item["railWidth"] = round(form.railWidth);
            item["railPierce"] = form.railPierce;
        }
        if (form.railCharge) {
            item["railPower"] = round(form.railPower);
            item["railHeatBase"] = round(form.railHeatBase);
            item["railHeatPerCharge"] = round(form.railHeatPerCharge);
        }
    }
    auto& weapons = section("weapons");
    for (const auto& weapon : config.weapons) {
        auto& item = weapons[weapon.key];
        item["name"] = weapon.name;
        item["form"] = weapon.form == FormId::Count ? "basic" : config.forms[static_cast<size_t>(weapon.form)].key;
        for (const char* old : {"ammo", "rarity", "magazine", "swapSeconds", "reloadSeconds", "chipSlots", "starter"}) {
            item.erase(old);
        }
        item["railAmmoCost"] = weapon.railAmmoCost;
        item["damageScale"] = round(weapon.damageScale);
        item["reloadScale"] = round(weapon.reloadScale);
        item["speedScale"] = round(weapon.speedScale);
        item["heatScale"] = round(weapon.heatScale);
        if (weapon.spreadDeg >= 0.0f) {
            item["spreadDeg"] = round(weapon.spreadDeg);
        }
        if (weapon.blastRadius > 0.0f) {
            item["blastRadius"] = round(weapon.blastRadius);
            item["blastCenter"] = round(weapon.blastCenter);
            item["blastSplash"] = round(weapon.blastSplash);
        }
        if (weapon.heavyBarrel) {
            item["heavyBarrel"] = true;
        }
        if (weapon.railCharge) {
            item["railCharge"] = true;
        }
        if (weapon.homingPower > 0.0f) {
            item["homingPower"] = round(weapon.homingPower);
        }
    }
    auto& heroes = section("heroes");
    heroes["enabled"] = config.heroes.enabled;
    heroes["start"] = config.heroes.start;
    heroes["moveScale"] = round(config.heroes.moveScale);
    if (config.heroes.single || heroes.contains("single")) {
        heroes["single"] = config.heroes.single;
    }
    heroes["autoFire"] = config.heroes.autoFire;
    heroes["levelUps"] = config.heroes.levelUps;
    if (config.heroes.walkSpeed > 0.0f) {
        heroes["walkSpeed"] = config.heroes.walkSpeed;
    }
    heroes["subWeapons"] = config.heroes.subWeapons;
    if (config.heroes.heroSkills) {
        heroes["heroSkills"] = true;
    }
    if (config.heroes.perkMaxTier > 1) {
        heroes["perkMaxTier"] = config.heroes.perkMaxTier;
    }
    if (config.heroes.subWeaponSlots > 0) {
        heroes["subWeaponSlots"] = config.heroes.subWeaponSlots;
    }
    if (config.heroes.perkSlots > 0) {
        heroes["perkSlots"] = config.heroes.perkSlots;
    }
    if (config.heroes.fillerHeal > 0.0f || config.heroes.fillerMaxHp > 0 || config.heroes.fillerPower > 0.0f ||
        heroes.contains("fillerHeal")) {
        heroes["fillerHeal"] = round(config.heroes.fillerHeal);
        heroes["fillerMaxHp"] = config.heroes.fillerMaxHp;
        heroes["fillerPower"] = round(config.heroes.fillerPower);
    }
    if (config.heroes.healDropHeal > 0.0f || heroes.contains("healDropHeal")) {
        heroes["healDropChance"] = round(config.heroes.healDropChance);
        heroes["healDropHeal"] = round(config.heroes.healDropHeal);
        heroes["healDropLife"] = round(config.heroes.healDropLife);
        heroes["healDropMax"] = config.heroes.healDropMax;
    }
    if (config.heroes.mainOfferPity > 0 || heroes.contains("mainOfferPity")) {
        heroes["mainOfferPity"] = config.heroes.mainOfferPity;
    }
    if (config.heroes.subWeaponPower != 1.0f || heroes.contains("subWeaponPower")) {
        heroes["subWeaponPower"] = round(config.heroes.subWeaponPower);
    }
    for (const auto& hero : config.heroes.heroes) {
        auto& item = heroes[hero.key];
        item["name"] = hero.name;
        item["primary"] = hero.primary;
        item["ultimateCharge"] = round(hero.ultimateCharge);
        item["primaryHeatScale"] = round(hero.primaryHeatScale);
        item["maxHp"] = hero.maxHp;
        item["unlockCost"] = hero.unlockCost;
        item["unlockFirst"] = hero.unlockFirst;
        // 機体ごとの速さ・会心率・固有パッシブ（計画書 p13 の A1）。既定のままなら書かない。
        if (hero.walkSpeed > 0.0f || item.contains("walkSpeed")) {
            item["walkSpeed"] = round(hero.walkSpeed);
        }
        if (hero.critChance > 0.0f || item.contains("critChance")) {
            item["critChance"] = round(hero.critChance);
        }
        if (!hero.innatePerk.empty() || item.contains("innatePerk")) {
            item["innatePerk"] = hero.innatePerk;
            item["innatePerkTier"] = hero.innatePerkTier;
        }
        auto writeAbility = [&](const AbilityDefinition& ability, nlohmann::json& abilityItem) {
            abilityItem["kind"] = AbilityKindKey(ability.kind);
            abilityItem["name"] = ability.name;
            abilityItem["cooldown"] = round(ability.cooldown);
            abilityItem["duration"] = round(ability.duration);
            abilityItem["power"] = round(ability.power);
            abilityItem["radius"] = round(ability.radius);
            abilityItem["rate"] = round(ability.rate);
            abilityItem["size"] = round(ability.size);
            // 斬撃とドローンだけが使う値は、使っているときだけ書く。
            if (ability.count > 0.0f || abilityItem.contains("count")) {
                abilityItem["count"] = round(ability.count);
            }
            if (ability.angle > 0.0f || abilityItem.contains("angle")) {
                abilityItem["angle"] = round(ability.angle);
            }
            if (ability.push > 0.0f || abilityItem.contains("push")) {
                abilityItem["push"] = round(ability.push);
            }
        };
        if (hero.primaryAbility.kind != AbilityKind::None || item.contains("primaryAbility")) {
            writeAbility(hero.primaryAbility, item["primaryAbility"]);
        }
        writeAbility(hero.ultimate, item["ultimate"]);
        if (!hero.text.empty() || item.contains("text")) {
            item["text"] = hero.text;
        }
        if (hero.trait.kind != TraitKind::None || item.contains("trait")) {
            auto& trait = item["trait"];
            trait["kind"] = TraitKindKey(hero.trait.kind);
            trait["name"] = hero.trait.name;
            trait["value"] = round(hero.trait.value);
            trait["limit"] = round(hero.trait.limit);
            trait["seconds"] = round(hero.trait.seconds);
            trait["radius"] = round(hero.trait.radius);
        }
        if (!hero.look.shape.empty() || hero.look.HasColor() || item.contains("look")) {
            auto& look = item["look"];
            look["shape"] = hero.look.shape;
            look["red"] = round(hero.look.color[0]);
            look["green"] = round(hero.look.color[1]);
            look["blue"] = round(hero.look.color[2]);
            look["slashFill"] = hero.look.slashFill == SlashFill::Glow ? "glow" : "dark";
        }
    }
    auto& big = section("bigPentagon");
    timed(big, config.bigPentagon, true);
    big["scale"] = round(config.bigPentagonScale);
    big["hp"] = config.bigPentagonHp;
    big["exp"] = config.bigPentagonExp;
    auto& threat = section("threat");
    threat["stageSeconds"] = round(config.threat.stageSeconds);
    threat["maxStage"] = config.threat.maxStage;
    threat["enemyHpPerStage"] = round(config.threat.enemyHpPerStage);
    threat["swarmCountPerStage"] = config.threat.swarmCountPerStage;
    threat["swarmIntervalScalePerStage"] = round(config.threat.swarmIntervalScalePerStage);
    threat["swarmSpeedPerStage"] = round(config.threat.swarmSpeedPerStage);
    threat["tankMaxAlivePerStage"] = config.threat.tankMaxAlivePerStage;
    threat["ringFromStage"] = config.threat.ringFromStage;
    threat["ringInterval"] = round(config.threat.ringInterval);
    threat["ringCount"] = config.threat.ringCount;
    threat["ringRadius"] = round(config.threat.ringRadius);
    auto& telegraph = section("telegraph");
    telegraph["lead"] = round(config.telegraph.lead);
    telegraph["maxChasers"] = config.telegraph.maxChasers;
    auto& heavy = section("heavySquare");
    heavy["fromStage"] = config.heavySquare.fromStage;
    heavy["interval"] = round(config.heavySquare.interval);
    heavy["count"] = config.heavySquare.count;
    heavy["scale"] = round(config.heavySquare.scale);
    heavy["hpScale"] = round(config.heavySquare.hpScale);
    heavy["acceleration"] = round(config.heavySquare.acceleration);
    heavy["maxSpeed"] = round(config.heavySquare.maxSpeed);
    auto& lunge = section("lungePentagon");
    lunge["fromStage"] = config.lungePentagon.fromStage;
    lunge["chance"] = round(config.lungePentagon.chance);
    lunge["acceleration"] = round(config.lungePentagon.acceleration);
    lunge["maxSpeed"] = round(config.lungePentagon.maxSpeed);
    lunge["lungeSpeed"] = round(config.lungePentagon.lungeSpeed);
    lunge["interval"] = round(config.lungePentagon.interval);
    lunge["windup"] = round(config.lungePentagon.windup);
    lunge["duration"] = round(config.lungePentagon.duration);
    auto& stages = section("stages");
    stages.erase("exitSeconds");
    stages.erase("threatOffset");
    stages.erase("enemyHp");
    stages.erase("bossMaterials");
    stages.erase("tier");
    stages["swarmScale"] = round(config.stages.swarmScale);
    if (!config.timeline.empty() || data.contains("timeline")) {
        auto& timeline = data["timeline"];
        timeline = nlohmann::json::array();
        for (const SpawnConfig::TimelineEvent& event : config.timeline) {
            timeline.push_back({{"at", round(event.at)}, {"kind", event.kind}, {"shape", event.shape}, {"side", event.side}, {"count", event.count},
                                {"speed", round(event.speed)}, {"radius", round(event.radius)}, {"hp", event.hp}, {"scale", round(event.scale)},
                                {"exp", event.exp}, {"rewards", event.rewards}, {"text", event.text}});
            if (event.kind == "surge") {
                auto& surge = timeline.back();
                surge["duration"] = round(event.duration);
                surge["intervalScale"] = round(event.intervalScale);
                surge["countScale"] = round(event.countScale);
                surge["maxAliveAdd"] = event.maxAliveAdd;
            }
            if (event.gap > 0.0f) {
                timeline.back()["gap"] = round(event.gap);
                timeline.back()["warn"] = round(event.warn);
            }
        }
    }
    auto& waves = section("waves");
    waves["count"] = config.waves.count;
    waves["seconds"] = round(config.waves.seconds);
    waves["bossDelay"] = round(config.waves.bossDelay);
    waves["threatOffset"] = nlohmann::json::array();
    for (int offset : config.waves.threatOffset) {
        waves["threatOffset"].push_back(offset);
    }
    waves["enemyHp"] = nlohmann::json::array();
    for (float scale : config.waves.enemyHp) {
        waves["enemyHp"].push_back(round(scale));
    }
    auto& points = waves["points"];
    points["triangle"] = config.waves.triangle;
    points["square"] = config.waves.square;
    points["pentagon"] = config.waves.pentagon;
    points["heavySquare"] = config.waves.heavySquare;
    points["bigPentagon"] = config.waves.bigPentagon;
    points["tank"] = config.waves.tank;
    points["boss"] = config.waves.boss;
    auto& score = waves["score"];
    score["perWave"] = round(config.waves.scorePerWave);
    score["perPoint"] = round(config.waves.scorePerPoint);
    score["boss"] = round(config.waves.scoreBoss);
    score["firstClear"] = round(config.waves.scoreFirstClear);
    auto& health = section("health");
    health["maxHitRatio"] = round(config.health.maxHitRatio);
    health["maxPerSecondRatio"] = round(config.health.maxPerSecondRatio);
    health["sameSourceSeconds"] = round(config.health.sameSourceSeconds);
    health["woundRatio"] = round(config.health.woundRatio);
    health["repairCost"] = config.health.repairCost;
    health["repairHeal"] = config.health.repairHeal;
    health["contactKnockback"] = round(config.health.contactKnockback);
    health["hurtInvincible"] = round(config.health.hurtInvincible);
    auto& shop = section("shop");
    shop["offerCount"] = config.shop.offerCount;
    shop["rerollCost"] = config.shop.rerollCost;
    shop["rerollStep"] = config.shop.rerollStep;
    shop["upgradePrices"] = nlohmann::json::array();
    for (int price : config.shop.upgradePrices) {
        shop["upgradePrices"].push_back(price);
    }
    shop["perks"] = WritePerks(config.shop.perks);
    WriteSubWeapons(section("subWeapons"), config.subWeapons);
    auto& audio = section("audio");
    audio["musicVolume"] = round(config.audio.musicVolume);
    audio["effectsVolume"] = round(config.audio.effectsVolume);
    audio["fadeSeconds"] = round(config.audio.fadeSeconds);
    audio["duckRatio"] = round(config.audio.duckRatio);
    auto writeCues = [&](const char* key, const std::map<std::string, AudioCue>& cues) {
        audio[key] = nlohmann::json::object();
        for (const auto& [name, cue] : cues) {
            audio[key][name] = {{"file", cue.file}, {"volume", round(cue.volume)}, {"pitch", round(cue.pitch)}, {"pitchJitter", round(cue.pitchJitter)},
                                {"cooldown", round(cue.cooldown)}, {"voices", cue.voices}};
        }
    };
    writeCues("music", config.audio.music);
    writeCues("cues", config.audio.cues);
    auto& glow = section("glow");
    glow["trailBloomIntensity"] = round(config.glow.trailBloomIntensity);
    glow["trailBloomGain"] = round(config.glow.trailBloomGain);
    glow["trailBloomScatter"] = round(config.glow.trailBloomScatter);
    glow["trailBloomRadius"] = round(config.glow.trailBloomRadius);
    glow["trailTailBrightness"] = round(config.glow.trailTailBrightness);
    glow["trailFadeCurve"] = round(config.glow.trailFadeCurve);
    glow["trailTailWidth"] = round(config.glow.trailTailWidth);
    glow["trailSeconds"] = round(config.glow.trailSeconds);
    glow["lootRingRadius"] = round(config.glow.lootRingRadius);
    glow["lootRingWidth"] = round(config.glow.lootRingWidth);
    glow["lootTrailSeconds"] = round(config.glow.lootTrailSeconds);
    glow["lootTrailWidth"] = round(config.glow.lootTrailWidth);
    glow["collectFlashSeconds"] = round(config.glow.collectFlashSeconds);
    glow["collectFlashRadius"] = round(config.glow.collectFlashRadius);
    if (config.glow.neon.enabled || glow.contains("neon")) {
        const auto& look = config.glow.neon;
        auto& neon = glow["neon"];
        neon["enabled"] = look.enabled;
        neon["enemyCoreWhite"] = round(look.enemyCoreWhite);
        neon["enemyCoreIntensity"] = round(look.enemyCoreIntensity);
        neon["enemyHaloIntensity"] = round(look.enemyHaloIntensity);
        neon["enemyHaloWidth"] = round(look.enemyHaloWidth);
        neon["enemyColor"] = round(look.enemyColor);
        neon["flatBody"] = look.flatBody;
        neon["enemyLine"] = round(look.enemyLine);
        neon["nebula"] = round(look.nebula);
        neon["colorShift"] = round(look.colorShift);
        neon["persistence"] = round(look.persistence);
        neon["scanline"] = round(look.scanline);
        neon["enemyGrid"] = round(look.enemyGrid);
        neon["temporal"] = look.temporal;
        neon["nearGlow"] = round(look.nearGlow);
        neon["nearGlowRadius"] = round(look.nearGlowRadius);
        // 線を隠していた前の塗り（p9 の H1）の値は、前のファイルに残っていれば消す。
        neon.erase("darkFill");
        neon.erase("fillScale");
        neon["worldGrid"] = round(look.worldGrid);
        neon["localGrid"] = round(look.localGrid);
        neon["walls"] = round(look.walls);
        neon["floorLight"] = round(look.floorLight);
        neon["bloom"] = round(look.bloom);
        neon["crowdBloom"] = round(look.crowdBloom);
        neon["crowdCount"] = round(look.crowdCount);
    }
    if (config.glow.effects.enabled || glow.contains("effects")) {
        const auto& look = config.glow.effects;
        auto& effects = glow["effects"];
        effects["enabled"] = look.enabled;
        effects["line"] = round(look.line);
        effects["brightness"] = round(look.brightness);
        effects["debris"] = round(look.debris);
        effects["sparks"] = round(look.sparks);
        effects["ring"] = round(look.ring);
        effects["clearRadius"] = round(look.clearRadius);
        effects["clearAlpha"] = round(look.clearAlpha);
        effects["glow"] = round(look.glow);
        effects["edgeSpeed"] = round(look.edgeSpeed);
        effects["edgeVary"] = round(look.edgeVary);
        effects["edgeHold"] = round(look.edgeHold);
        effects["edgeGap"] = round(look.edgeGap);
        effects["edgeShift"] = round(look.edgeShift);
        effects["edgeBright"] = round(look.edgeBright);
        effects["edgeDrag"] = round(look.edgeDrag);
        effects["edgeLong"] = round(look.edgeLong);
        effects["soft"] = round(look.soft);
        effects["softLife"] = round(look.softLife);
        effects["overlap"] = round(look.overlap);
        effects["edgeBlink"] = look.edgeBlink;
        effects["calmBlink"] = look.calmBlink;
        effects["birth"] = round(look.birth);
        effects["flash"] = round(look.flash);
        effects["edges"] = look.edges;
        effects["crowd"] = round(look.crowd);
        effects["plate"] = round(look.plate);
        effects["plateFeather"] = round(look.plateFeather);
        effects["topMost"] = look.topMost;
    }
    if (config.glow.needle.enabled || glow.contains("needle")) {
        const auto& look = config.glow.needle;
        auto& needle = glow["needle"];
        needle["enabled"] = look.enabled;
        needle["line"] = round(look.line);
        needle["back"] = round(look.back);
        needle["front"] = round(look.front);
        needle["tail"] = round(look.tail);
        needle["tailAlpha"] = round(look.tailAlpha);
        needle["brightness"] = round(look.brightness);
        needle["nearGlow"] = round(look.nearGlow);
        needle["bloom"] = round(look.bloom);
    }
    if (config.glow.tank.enabled || glow.contains("tank")) {
        const auto& look = config.glow.tank;
        auto& tank = glow["tank"];
        tank["enabled"] = look.enabled;
        tank["line"] = round(look.line);
        tank["brightness"] = round(look.brightness);
        tank["nearGlow"] = round(look.nearGlow);
        tank["scale"] = round(look.scale);
        tank["turn"] = round(look.turn);
        tank["flow"] = round(look.flow);
        tank["red"] = round(look.color[0]);
        tank["green"] = round(look.color[1]);
        tank["blue"] = round(look.color[2]);
    }
    if (config.glow.bossTank.enabled || glow.contains("bossTank")) {
        const auto& look = config.glow.bossTank;
        auto& boss = glow["bossTank"];
        boss["enabled"] = look.enabled;
        boss["scale"] = round(look.scale);
        boss["brightness"] = round(look.brightness);
        boss["red"] = round(look.color[0]);
        boss["green"] = round(look.color[1]);
        boss["blue"] = round(look.color[2]);
        boss["bulletScale"] = round(look.bulletScale);
        boss["bulletSpeed"] = round(look.bulletSpeed);
        boss["bulletRed"] = round(look.bulletColor[0]);
        boss["bulletGreen"] = round(look.bulletColor[1]);
        boss["bulletBlue"] = round(look.bulletColor[2]);
    }
    auto& elites = section("elites");
    elites["fromStage"] = config.elites.fromStage;
    elites["erraticRatio"] = round(config.elites.erraticRatio);
    elites["erraticStrength"] = round(config.elites.erraticStrength);
    elites["erraticFrequency"] = round(config.elites.erraticFrequency);
    elites["healerFirst"] = round(config.elites.healerFirst);
    elites["healerInterval"] = round(config.elites.healerInterval);
    elites["healerMaxAlive"] = config.elites.healerMaxAlive;
    elites["healerHpScale"] = round(config.elites.healerHpScale);
    elites["healerSpeed"] = round(config.elites.healerSpeed);
    elites["healInterval"] = round(config.elites.healInterval);
    elites["healRadius"] = round(config.elites.healRadius);
    elites["healRatio"] = round(config.elites.healRatio);
    elites["warperFirst"] = round(config.elites.warperFirst);
    elites["warperInterval"] = round(config.elites.warperInterval);
    elites["warperMaxAlive"] = config.elites.warperMaxAlive;
    elites["warperHpScale"] = round(config.elites.warperHpScale);
    elites["warpInterval"] = round(config.elites.warpInterval);
    elites["warpDistance"] = round(config.elites.warpDistance);
    elites["mineLayerFirst"] = round(config.elites.mineLayerFirst);
    elites["mineLayerInterval"] = round(config.elites.mineLayerInterval);
    elites["mineLayerMaxAlive"] = config.elites.mineLayerMaxAlive;
    elites["mineLayerHpScale"] = round(config.elites.mineLayerHpScale);
    elites["layInterval"] = round(config.elites.layInterval);
    elites["mineMaxAlive"] = config.elites.mineMaxAlive;
    elites["mineHp"] = config.elites.mineHp;
    elites["mineArmSeconds"] = round(config.elites.mineArmSeconds);
    elites["mineLifeSeconds"] = round(config.elites.mineLifeSeconds);
    elites["mineTriggerRadius"] = round(config.elites.mineTriggerRadius);
    elites["mineBlastRadius"] = round(config.elites.mineBlastRadius);
    elites["mineDamage"] = config.elites.mineDamage;
    auto& rival = section("rival");
    rival["enabled"] = config.rival.enabled;
    rival["hp"] = config.rival.hp;
    rival["exp"] = config.rival.exp;
    rival["spawnCountScale"] = round(config.rival.spawnCountScale);
    rival["spawnMaxScale"] = round(config.rival.spawnMaxScale);
    rival["homingCount"] = config.rival.homingCount;
    rival["homingSpeed"] = round(config.rival.homingSpeed);
    rival["homingTurn"] = round(config.rival.homingTurn);
    rival["homingSeconds"] = round(config.rival.homingSeconds);
    rival["dashWarning"] = round(config.rival.dashWarning);
    rival["dashLine"] = round(config.rival.dashLine);
    rival["dashShake"] = round(config.rival.dashShake);

    // 上の段は決まった順に、2段目は1行ずつ（comment を先に）書く。それより深いものは1行にまとめる。
    static constexpr std::array<const char*, 32> kOrder{
        "schemaVersion", "comment",   "arenaMap", "exitOpenSeconds", "exitRadius", "spawnRing", "separation", "shapes", "triangleSwarm", "tanks",
        "threat",        "telegraph", "heavySquare", "lungePentagon", "rival",    "experience", "heat",       "forms",  "weapons",       "heroes",
        "stages",        "waves",     "health",   "shop",            "subWeapons", "elites",     "audio",     "glow",       "bigPentagon", "damageNumbers", "hud",
        "timeline"};
    std::vector<std::string> keys(kOrder.begin(), kOrder.end());
    for (const auto& item : data.items()) {
        if (std::find(keys.begin(), keys.end(), item.key()) == keys.end()) {
            keys.push_back(item.key());
        }
    }
    std::string text = "{\n";
    bool first = true;
    for (const auto& key : keys) {
        if (!data.contains(key)) {
            continue;
        }
        const nlohmann::json& value = data.at(key);
        text += std::string(first ? "" : ",\n") + "  " + nlohmann::json(key).dump() + ": ";
        first = false;
        if (!value.is_object() || value.empty()) {
            text += value.dump();
            continue;
        }
        text += "{\n";
        std::vector<std::string> inner;
        if (value.contains("comment")) {
            inner.push_back("comment");
        }
        for (const auto& item : value.items()) {
            if (item.key() != "comment") {
                inner.push_back(item.key());
            }
        }
        for (size_t i = 0; i < inner.size(); ++i) {
            const nlohmann::json& item = value.at(inner[i]);
            std::string body = item.dump();
            // パークの一覧は、手で足しやすいように1つ1行で書く。
            if (inner[i] == "perks" && item.is_array() && !item.empty()) {
                body.clear();
                for (const auto& perk : item) {
                    body += std::string(body.empty() ? "[\n" : ",\n") + "      " + perk.dump();
                }
                body += "\n    ]";
            }
            text += "    " + nlohmann::json(inner[i]).dump() + ": " + body + (i + 1 < inner.size() ? ",\n" : "\n");
        }
        text += "  }";
    }
    text += "\n}\n";
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        error = "survivor config could not be written: " + path;
        return false;
    }
    output << text;
    return static_cast<bool>(output);
}
} // namespace survivor
