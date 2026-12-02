#pragma once
#include "game/run/SurvivorParts.h"
#include "game/run/SurvivorWeapons.h"
#include <array>
#include <random>
#include <vector>

namespace survivor {
/// @brief 素材（計画書 p3 の G8）。敵の形ごとに3種類と、ボスの素材。
enum class MaterialId {
    Square,
    Triangle,
    Pentagon,
    Boss,
    Count
};

inline constexpr size_t kMaterialCount = static_cast<size_t>(MaterialId::Count);
inline constexpr size_t kRarityCount = static_cast<size_t>(Rarity::Count);

/// @brief 素材の設定での名前。
inline const char* MaterialKey(MaterialId id)
{
    static constexpr std::array<const char*, kMaterialCount> kKeys{"square", "triangle", "pentagon", "boss"};
    return kKeys[static_cast<size_t>(id)];
}

/// @brief 素材の画面に出す名前。
inline const char* MaterialName(MaterialId id)
{
    static constexpr std::array<const char*, kMaterialCount> kNames{"四角の素材", "三角の素材", "五角の素材", "ボスの素材"};
    return kNames[static_cast<size_t>(id)];
}

/// @brief 床に落ちる物の種類。どれも触れると自動で拾い、弾は予備へ、ほかは出撃中の袋へ入る（お金は欠片のまま拾う）。
enum class LootKind {
    Ammo,
    Material,
    Chip,
    Weapon
};

/// @brief 落とす物の確率と量（計画書 p3 の W3。数値は仮。survivor_proto.json の loot で変える）。
/// @note 確率は敵1体を倒したときのもの。大きな敵（敵戦車・大五角・重い四角）は bigScale 倍になる。
struct LootConfig {
    /// @brief 欠片1つの経験値を、お金に換える倍率。
    float moneyPerExp = 0.1f;
    /// @brief 倒した形の素材を落とす確率（敵戦車は四角・三角・五角のどれか）。
    float materialChance = 0.15f;
    /// @brief 敵戦車がボスの素材を落とす確率（ボスは W8。それまでの仮の入手先）。
    float bossMaterialChance = 0.3f;
    /// @brief 弾を落とす確率と、1つで増える数（ライト・ヘビー・エネルギーの順）。
    std::array<float, kAmmoTypeCount> ammoChance{0.10f, 0.05f, 0.04f};
    std::array<int, kAmmoTypeCount> ammoAmount{30, 4, 15};
    /// @brief 予備の弾の上限。
    std::array<int, kAmmoTypeCount> reserveMax{900, 60, 450};
    float chipChance = 0.01f;
    float weaponChance = 0.004f;
    float bigScale = 5.0f;
    /// @brief チップと武器のレア度の重み（コモン〜レジェンド）。
    std::array<float, kRarityCount> rarityWeights{60.0f, 25.0f, 10.0f, 4.0f, 1.0f};
    /// @brief 落ちている物が寄ってくる距離（ワールド単位）。
    float magnetRadius = 5.0f;
    /// @brief 弾と素材が床に残る秒（チップと武器は消えない）。
    float lifetime = 45.0f;
    /// @brief 休憩部屋で売る値段（W6）。武器とチップはレア度ごと（コモン〜レジェンド）、素材は1つごと（四角・三角・五角・ボス）。
    std::array<int, kRarityCount> weaponPrice{30, 60, 120, 240, 480};
    std::array<int, kRarityCount> chipPrice{10, 20, 40, 80, 160};
    std::array<int, kMaterialCount> materialPrice{2, 2, 3, 20};
};

/// @brief 光り方（武器の枠を使う遊び方だけ）。弾の軌跡のにじみと、拾い物の輪・光の尾・拾ったときの光。
struct GlowConfig {
    /// @brief 弾の軌跡のにじみ（強さ・明るさ・広がり 0〜0.9・半径 0.25〜2）。
    float trailBloomIntensity = 2.4f;
    float trailBloomGain = 1.9f;
    float trailBloomScatter = 0.72f;
    float trailBloomRadius = 1.5f;
    /// @brief 弾の軌跡の尾。tailBrightness は先端に対する尾の明るさ（1 で先端と同じ色合い）、
    /// fadeCurve は色と不透明さの薄れ方（1 で一定に薄れ、大きいほど尾の近くまで先端の色を保って最後に消える）、
    /// tailWidth は先端に対する尾の太さ、seconds は軌跡が残る秒。
    float trailTailBrightness = 1.0f;
    float trailFadeCurve = 2.2f;
    float trailTailWidth = 0.35f;
    float trailSeconds = 0.24f;
    /// @brief 拾い物を囲む輪の半径と太さ（0 で輪を描かない）。敵と見分けるための印。
    float lootRingRadius = 0.5f;
    float lootRingWidth = 0.05f;
    /// @brief 吸い込まれる物の光の尾（残る秒と、根元の太さ）。
    float lootTrailSeconds = 0.14f;
    float lootTrailWidth = 0.2f;
    /// @brief 拾ったときに広がる光の輪（秒と、最後の半径）。
    float collectFlashSeconds = 0.25f;
    float collectFlashRadius = 1.3f;
    /// @brief ネオン管の見た目（計画書 p9 の H1 を p10 で直した物。無限の場）：暗い所に、細い芯と、外ほど濃い色のにじみで管を描く。
    /// enabled のときだけ効く。敵の輪郭は 芯の白さ・芯の明るさ・にじみの明るさ・にじみの幅、色の明るさ（倍）。
    /// 背景の格子・自機と敵のまわりの格子・壁・床の明かりの明るさ（倍）。
    /// ブルームの強さ（倍）と、敵が crowdCount 体いるときに crowdBloom 倍まで弱める自動の露出合わせ。
    struct NeonLook {
        bool enabled = false;
        float enemyCoreWhite = 0.45f;
        float enemyCoreIntensity = 2.8f;
        float enemyHaloIntensity = 0.5f;
        float enemyHaloWidth = 2.1f;
        float enemyColor = 1.0f;
        /// @brief 敵の中を、陰影も反射も無い黒い平面にする（線より先に描くので、線は隠れない。計画書 p10 の8章）。
        bool flatBody = false;
        /// @brief 敵の線の太さ（倍）。背景の雲の濃さ（倍）。画面の端の色ずれ（倍）。
        float enemyLine = 1.0f;
        float nebula = 1.0f;
        float colorShift = 1.0f;
        /// @brief 画面全体の残像（前のコマの光が残る量）と走査線（倍）。動く敵の線が二重になるので、無限の場では切る（計画書 p10 の13章）。
        float persistence = 1.0f;
        float scanline = 1.0f;
        /// @brief 前のコマと混ぜてなじませる処理（TAA）を使うか。動く敵の線が少しずれて重なるので、無限の場では切る。
        bool temporal = true;
        /// @brief 敵の線のまわりの近いにじみ：強さ（0 で無し）と、線の真ん中からの広さ（ワールド単位）。線の太さとは別に決める。
        float nearGlow = 0.0f;
        float nearGlowRadius = 0.5f;
        float worldGrid = 1.0f;
        float localGrid = 1.0f;
        /// @brief 敵のまわりの格子（localGrid にさらに掛ける倍。0 で描かない。計画書 p10 の16章の M0）。
        float enemyGrid = 1.0f;
        float walls = 1.0f;
        float floorLight = 1.0f;
        float bloom = 1.0f;
        float crowdBloom = 1.0f;
        float crowdCount = 100.0f;
    } neon;
    /// @brief 自機の履帯戦車（計画書 p10 の16章の M1。無限の場）：車体は進む向き、砲塔は狙う向きに回り、履帯の光が速さに合わせて流れる。
    /// 光り方は敵の管と同じ芯・にじみを使い、線の太さ（倍）・明るさ（倍）・近いにじみ（倍）・大きさ（倍）と、色を決める。
    /// 形は player_tank_shape.json。neon.enabled のときだけ効く。
    struct TankLook {
        bool enabled = false;
        float line = 1.0f;
        float brightness = 1.0f;
        float nearGlow = 0.6f;
        float scale = 1.0f;
        /// @brief 車体が進む向きへ回る速さ（毎秒、指数の追いつき）。履帯の光の流れ（倍）。
        float turn = 10.0f;
        float flow = 0.55f;
        float color[3]{0.25f, 1.0f, 0.55f};
    } tank;
    /// @brief 宿敵（ボス）を、自機と同じ履帯戦車の形で描く（計画書 p12 の E1。無限の場）。enabled が false なら 3D のボスのまま。
    /// 大きさ（自機の見た目に対する倍）・明るさ・色と、弾（自機と同じ針）の大きさ（自機の弾に対する倍）・速さ（倍）・色。当たりは変えない。
    struct BossTankLook {
        bool enabled = false;
        float scale = 1.8f;
        float brightness = 1.0f;
        float color[3]{2.0f, 0.25f, 0.2f};
        float bulletScale = 1.6f;
        float bulletSpeed = 0.7f;
        float bulletColor[3]{2.2f, 0.35f, 0.25f};
    } bossTank;
    /// @brief 自機の弾を細い針で描く（計画書 p10 の16章の M2。無限の場）。芯・にじみは敵の管と同じ。線の太さ（敵の線に対する倍）・
    /// 先の長さ（中心から後ろ・前）・尾の長さ・尾の明るさ・色の明るさ（倍）・近いにじみ（敵に対する倍）と、軌跡のブルーム（強さと明るさの倍）。
    struct NeedleLook {
        bool enabled = false;
        float line = 1.0f;
        float back = 0.7f;
        float front = 0.3f;
        float tail = 1.5f;
        float tailAlpha = 0.5f;
        float brightness = 1.0f;
        float nearGlow = 0.6f;
        float bloom = 0.3f;
    } needle;
    /// @brief 爆発・破片・副武器を管の線で描く（計画書 p10 の16章の M3。無限の場）：白い玉を出さず、広がる輪と線だけにする。
    /// 線の太さ・明るさ（倍）、破片と火花の数（割合）、倒したときの輪の大きさ（倍）と、自機のまわりを薄くする半径と残す濃さ。
    /// topMost は、自機の黒い面と線を光の後にもう一度重ね、まわりの光が中へにじまないようにする。
    struct EffectLook {
        bool enabled = false;
        float line = 1.0f;
        float brightness = 0.9f;
        float debris = 0.45f;
        float sparks = 0.5f;
        float ring = 0.6f;
        float clearRadius = 3.2f;
        float clearAlpha = 0.2f;
        bool topMost = true;
        /// @brief 近いにじみ（敵の近いにじみに対する倍）、生まれた瞬間の明るさ（倍、0.1秒で戻る）、撃破の閃光の強さ（0 で無し）、
        /// 割れた管の辺を飛ばすか、敵が crowdCount 体いるときの破片と火花の数（倍。glow.neon の crowdCount を使う）。
        float glow = 0.8f;
        float birth = 2.5f;
        float flash = 0.5f;
        bool edges = true;
        float crowd = 0.5f;
        /// @brief 撃破の主役の、割れて飛ぶ辺（計画書 p10 の23章）：飛ぶ速さと、速さ・向き・回り方のばらつき（割合）、光っている秒、
        /// 消える前にちかちかする回数と暗い間の秒、消える時刻の辺ごとのずれ（秒）、明るさ（倍）、減速、大きい敵で光っている秒を伸ばす上限（倍）。
        /// calmBlink は点滅を弱める（ちかちかせず、0.12秒で薄くなる）。
        float edgeSpeed = 9.0f;
        float edgeVary = 0.6f;
        float edgeHold = 0.42f;
        int edgeBlink = 2;
        float edgeGap = 0.07f;
        float edgeShift = 0.18f;
        float edgeBright = 1.15f;
        float edgeDrag = 3.2f;
        float edgeLong = 1.3f;
        bool calmBlink = false;
        /// @brief 脇役（輪・欠け・火花）の明るさ（倍）と、欠け・火花の寿命（倍）。同じ時刻の撃破が重なったときに、生まれた瞬間の強さを割り引く強さ。
        float soft = 0.7f;
        float softLife = 0.75f;
        float overlap = 0.6f;
        /// @brief 自機の黒い面の濃さ（1 で真っ黒）と、縁をぼかす幅（ワールド単位）。
        float plate = 0.85f;
        float plateFeather = 0.16f;
    } effects;
};

/// @brief 床に落ちる物1つの中身。id は弾の種類・素材・部品・武器の番号（kind による）。
struct LootItem {
    LootKind kind = LootKind::Ammo;
    int id = 0;
    Rarity rarity = Rarity::Common;
    int amount = 1;
};

/// @brief 出撃中の袋（数の制限なし）。整理・捨てる・売るは休憩部屋で（W6）。死ぬと全部失う（G4）。
struct LootBag {
    struct Chip {
        PartId part = PartId::Warhead;
        Rarity rarity = Rarity::Common;

        bool operator==(const Chip&) const = default;
    };
    struct Weapon {
        /// @brief SpawnConfig::weapons の番号。
        int weapon = 0;
        Rarity rarity = Rarity::Common;
    };
    int money = 0;
    std::array<int, kMaterialCount> materials{};
    std::vector<Chip> chips;
    std::vector<Weapon> weapons;
};

/// @brief 重みからレア度を1つ選ぶ。
inline Rarity RollRarity(const std::array<float, kRarityCount>& weights, std::mt19937& random)
{
    float total = 0.0f;
    for (float weight : weights) {
        total += (std::max)(0.0f, weight);
    }
    if (total <= 0.0f) {
        return Rarity::Common;
    }
    float pick = std::uniform_real_distribution<float>(0.0f, total)(random);
    for (size_t i = 0; i < kRarityCount; ++i) {
        pick -= (std::max)(0.0f, weights[i]);
        if (pick <= 0.0f) {
            return static_cast<Rarity>(i);
        }
    }
    return Rarity::Legendary;
}

/// @brief 武器に付けられるチップの数：武器の chipSlots に、レア度の分を足す（コモン +0・アンコモン +1・レア +1・エピック +2・レジェンド +3）。
inline int ChipSlots(const WeaponDefinition& weapon, Rarity rarity)
{
    static constexpr std::array<int, kRarityCount> kBonus{0, 1, 1, 2, 3};
    return weapon.chipSlots + kBonus[static_cast<size_t>(rarity)];
}

/// @brief チップ1つが部品の何段になるか（コモン 1 〜 レジェンド 5。部品の最大の段まで）。
inline int ChipLevel(Rarity rarity)
{
    return static_cast<int>(rarity) + 1;
}

/// @brief チップになる部品か（G7：今の部品をチップに移す。Q で使う部品と合体の部品、効かなくなったダッシュとシールドの部品は除く）。
inline bool IsChipPart(const PartDefinition& part)
{
    const bool removed = part.id == PartId::DashBurst || part.id == PartId::ShieldCapacity || part.id == PartId::RamShield;
    return !part.qSkill && !IsFusion(part) && !removed;
}
} // namespace survivor
