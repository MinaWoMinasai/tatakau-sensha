#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include "game/player/combat/PlayerHeat.h"
#include "game/run/SurvivorAudioConfig.h"
#include "game/run/SurvivorForms.h"
#include "game/run/SurvivorHeroes.h"
#include "game/run/SurvivorShardRules.h"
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

    /// @brief タイトルの後ろで動く見本だけの湧き方。自機はレベルが上がらないので、本番より敵を少なく保つ。
    /// 区画の時刻は from〜to 秒を行き来させる（敵の HP と、図形の種類の割合が決まる）。
    struct TitleDemo {
        float from = 120.0f;
        float to = 180.0f;
        float interval = 0.8f;
        float count = 1.2f;
        float maxAlive = 32.0f;
        /// @brief 必殺技のゲージが満タンになる量。見本で時々見せるために、機体の値の代わりに使う。
        float ultimateCharge = 500.0f;
    } titleDemo;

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
    /// @brief 欠片の拾えるまでの間・くっついて育つ段・見た目の動き。
    ShardRules shards{};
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
        /// @brief 経験値のバーを、自機の下ではなく画面の上の端いっぱいに出す。右にレベルの数字。
        bool topExpBar = false;
        /// @brief レベルが上がったとき、上の経験値のバーと広がる輪を虹色にする（切ると水色のまま）。
        bool levelUpRainbow = false;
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
        /// @brief 敵を倒したときの手ごたえ。killShake はカメラのゆれの強さ、killVibrate は振動の強さ（どちらも 0 で無し）。
        /// 長さはそれぞれ ...Seconds。続けて倒したときは killInterval 秒あけてから次を出す。
        float killShake = 0.1f;
        float killShakeSeconds = 0.06f;
        float killVibrate = 0.2f;
        float killVibrateSeconds = 0.05f;
        float killInterval = 0.12f;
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
/// @note 項目の名前と範囲は SurvivorSpawnConfig.cpp の表にある。値を足すときは、ここの宣言と、表の1行を書く。
bool LoadSpawnConfig(const std::string& path, SpawnConfig& config, std::string& error);

/// @brief 設定を path に書き出す。元のファイルの説明（comment）や知らない項目は残し、項目の順番は決まった並びにする。
/// @note 調整パネルの保存に使う。数値は小数4桁に丸める。
bool SaveSpawnConfig(const std::string& path, const SpawnConfig& config, std::string& error);

/// @brief 設定の全部の値を、保存するときと同じ文字にする（2つの設定が同じかを比べる用）。
std::string SpawnConfigText(const SpawnConfig& config);
} // namespace survivor
