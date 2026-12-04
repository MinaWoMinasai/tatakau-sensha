#pragma once
#include <algorithm>
#include <array>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
#include "game/player/TankRunModifiers.h"

namespace survivor {
/// @brief 育つ戦車の試作の部品。並びは保存や設定の名前と結び付けないので、途中に足してよい。
enum class PartId {
    Armor,          // 装甲板
    Ram,            // 衝角
    Warhead,        // 弾頭
    Loader,         // 装填機
    Thruster,       // 推進器
    Collector,      // 回収器
    Cooler,         // 冷却器
    ShieldCapacity, // シールド容量
    Pierce,         // 貫通
    ChainLightning, // 連鎖放電
    KillBurst,      // 撃破バースト
    DashBurst,      // 衝撃放電
    HeavyWarhead,   // 重弾頭
    HeatVent,       // 排熱砲（Q）
    ResidualHeat,   // 余熱
    RamShield,      // 衝角シールド
    Morale,         // 戦意
    EmergencyPurge, // 緊急放出（Q、使い切り）
    ChainCollapse,  // 連鎖崩壊（合体：貫通＋撃破バースト）
    Thunderclap,    // 雷鳴（合体：連鎖放電＋戦意）
    Rampage,        // 爆走（合体：衝撃放電＋衝角シールド）
    CriticalPoint,  // 臨界点（合体：重弾頭＋余熱）
    Count
};

inline constexpr size_t kPartCount = static_cast<size_t>(PartId::Count);
/// @brief 軽い部品の挙動が変わる段。
inline constexpr int kLightChangeLevel = 3;

/// @brief 部品の分類（設計案 5.2）。形態の「得意な分類」で効きが変わる（後のカード）。
enum class PartCategory {
    Bullet,
    Drone,
    Dash,
    Ram,
    Heat,
    Shield,
    Kill,
    Shard,
    Body
};

/// @brief 部品の定義。
/// @note 軽い部品の perLevel は1段（Lv）ごとの上がり幅の割合。ほかの部品は、Lv2 から1段ごとに効果の強さ（effectPower）へ足す量。
struct PartDefinition {
    PartId id = PartId::Armor;
    const char* key = "";  // 設定ファイルでの名前
    const char* name = ""; // 画面に出す名前
    const char* stat = ""; // 軽い部品：1段ごとに上がるもの。ほかの部品：効果の説明
    PartCategory category = PartCategory::Body;
    int weight = 1;        // 積載量に使う重さ
    int maxLevel = 5;      // 軽い部品は5、ほかは3
    bool light = true;     // 軽い部品（能力値の代わり）か
    float perLevel = 0.1f;
    const char* change = ""; // 軽い部品の3段で変わること
    bool qSkill = false;     // Q で使う部品か。Q の枠は1つなので、2つ目は入れ替えになる
    // 合体の部品なら、元の2つ（両方を最大 Lv にすると3択に出る）。合体でなければ Count。
    PartId fuseA = PartId::Count;
    PartId fuseB = PartId::Count;
};

/// @brief 合体の部品か。
inline bool IsFusion(const PartDefinition& part)
{
    return part.fuseA != PartId::Count;
}

/// @brief 部品の既定値（設計案 4章・5.3）。数値は旧モードの能力値の上がり幅と、遠征のカードの強さを出発点にした。
inline std::array<PartDefinition, kPartCount> DefaultParts()
{
    return {{
        {PartId::Armor, "armor", "装甲板", "最大HP", PartCategory::Body, 1, 5, true, 0.12f, "被弾後の無敵が延びる"},
        {PartId::Ram, "ram", "衝角", "体当たりの威力", PartCategory::Ram, 1, 5, true, 0.20f, "車体にトゲ：小さなシェイプは\n触れるだけで壊れる"},
        {PartId::Warhead, "warhead", "弾頭", "弾の威力", PartCategory::Bullet, 1, 5, true, 0.10f, "会心：ときどき威力2倍"},
        {PartId::Loader, "loader", "装填機", "連射", PartCategory::Bullet, 1, 5, true, 0.12f, "撃ち続けるほど連射が速くなる"},
        {PartId::Thruster, "thruster", "推進器", "移動の速さ", PartCategory::Dash, 1, 5, true, 0.08f, "ダッシュの回数 +1"},
        {PartId::Collector, "collector", "回収器", "欠片を引き寄せる範囲", PartCategory::Shard, 1, 5, true, 0.25f, "欠片が自分から寄ってくる"},
        {PartId::Cooler, "cooler", "冷却器", "冷える速さ", PartCategory::Heat, 1, 5, true, 0.20f, "熱の上限 +30"},
        {PartId::ShieldCapacity, "shieldCapacity", "シールド容量", "シールドの上限", PartCategory::Shield, 1, 5, true, 0.25f,
         "回復が始まるまでが半分"},
        {PartId::Pierce, "pierce", "貫通", "弾が敵を1体貫く", PartCategory::Bullet, 1, 3, false, 0.5f, ""},
        {PartId::ChainLightning, "chainLightning", "連鎖放電", "当てた敵から\n別の敵へ放電する", PartCategory::Bullet, 2, 3, false, 0.5f, ""},
        {PartId::KillBurst, "killBurst", "撃破バースト", "倒した敵から\n6方向に小さな弾", PartCategory::Kill, 2, 3, false, 0.5f, ""},
        {PartId::DashBurst, "dashBurst", "衝撃放電", "ダッシュの始めに\n周りへ衝撃波", PartCategory::Dash, 1, 3, false, 0.5f, ""},
        {PartId::HeavyWarhead, "heavyWarhead", "重弾頭", "威力 +60%\n1発ごとの熱 +2", PartCategory::Heat, 1, 3, false, 0.5f, ""},
        {PartId::HeatVent, "heatVent", "排熱砲", "Q：熱を全部放ち、\n熱に比例した太い弾", PartCategory::Heat, 2, 3, false, 0.5f, "", true},
        {PartId::ResidualHeat, "residualHeat", "余熱", "熱が低いほど威力が上がる\n（熱0で +50%）", PartCategory::Heat, 1, 3, false, 0.5f, ""},
        {PartId::RamShield, "ramShield", "衝角シールド", "シールドが多いほど\n体当たりが強い（満タンで +150%）", PartCategory::Shield, 2, 3, false, 0.5f, ""},
        {PartId::Morale, "morale", "戦意", "倒すたびに主砲の威力 +0.1%\n（区画の間ずっと）", PartCategory::Kill, 1, 3, false, 0.5f, ""},
        {PartId::EmergencyPurge, "emergencyPurge", "緊急放出", "Q：一番重い部品を壊し、\n重さに比例した大爆発（1回）", PartCategory::Kill, 0, 3, false, 0.5f, "",
         true},
        {PartId::ChainCollapse, "chainCollapse", "連鎖崩壊", "小さな弾が敵を倒すと、\nもう一度6方向に弾", PartCategory::Kill, 2, 1,
         false, 0.5f, "", false, PartId::Pierce, PartId::KillBurst},
        {PartId::Thunderclap, "thunderclap", "雷鳴", "放電が5体まで届き、\n届く距離 +40%", PartCategory::Bullet, 2, 1, false, 0.5f, "", false,
         PartId::ChainLightning, PartId::Morale},
        {PartId::Rampage, "rampage", "爆走", "ダッシュの衝撃波が大きく強く、\nシールドを半分回復", PartCategory::Dash, 2, 1, false, 0.5f, "", false,
         PartId::DashBurst, PartId::RamShield},
        {PartId::CriticalPoint, "criticalPoint", "臨界点", "オーバーヒートした瞬間に、\n周りへ大爆発", PartCategory::Heat, 1, 1, false, 0.5f, "",
         false, PartId::HeavyWarhead, PartId::ResidualHeat},
    }};
}

/// @brief 合体の部品の重さを、元の2つの重さの合計から1を引いた値にそろえる（設定で元の重さを変えたときも追従する）。
inline void SyncFusionWeights(std::array<PartDefinition, kPartCount>& parts)
{
    for (auto& part : parts) {
        if (IsFusion(part)) {
            part.weight = (std::max)(0, parts[static_cast<size_t>(part.fuseA)].weight + parts[static_cast<size_t>(part.fuseB)].weight - 1);
        }
    }
}

/// @brief 部品ごとの今の Lv（0は持っていない）。
using PartLevels = std::array<int, kPartCount>;

/// @brief 効果を作るときの Lv。持っている合体の部品の、元の2つを最大 Lv として扱う（積載や表示には使わない）。
inline PartLevels EffectiveLevels(const std::array<PartDefinition, kPartCount>& parts, const PartLevels& levels)
{
    PartLevels effective = levels;
    for (size_t i = 0; i < kPartCount; ++i) {
        if (levels[i] > 0 && IsFusion(parts[i])) {
            for (PartId from : {parts[i].fuseA, parts[i].fuseB}) {
                effective[static_cast<size_t>(from)] = parts[static_cast<size_t>(from)].maxLevel;
            }
        }
    }
    return effective;
}

inline int LevelOf(const PartLevels& levels, PartId id)
{
    return levels[static_cast<size_t>(id)];
}

/// @brief 積んでいる部品（Lv1以上）の重さの合計を返す。Lv を上げても重さは変わらない。
inline int LoadOf(const std::array<PartDefinition, kPartCount>& parts, const PartLevels& levels)
{
    int load = 0;
    for (size_t i = 0; i < kPartCount; ++i) {
        if (levels[i] > 0) {
            load += parts[i].weight;
        }
    }
    return load;
}

/// @brief 積んでいる Q の部品を返す。無ければ Count。
inline PartId OwnedQSkill(const std::array<PartDefinition, kPartCount>& parts, const PartLevels& levels)
{
    for (size_t i = 0; i < kPartCount; ++i) {
        if (levels[i] > 0 && parts[i].qSkill) {
            return static_cast<PartId>(i);
        }
    }
    return PartId::Count;
}

/// @brief 軽い部品が3段に達しているか。
inline bool HasChange(const PartLevels& levels, PartId id)
{
    return LevelOf(levels, id) >= kLightChangeLevel;
}

/// @brief 軽い部品の倍率（1 + 1段ごとの割合 × Lv）。
inline float LightBonus(const std::array<PartDefinition, kPartCount>& parts, const PartLevels& levels, PartId id)
{
    const size_t index = static_cast<size_t>(id);
    return 1.0f + parts[index].perLevel * static_cast<float>(levels[index]);
}

/// @brief 軽い部品以外の効果の強さ（Lv1 で1、1段ごとに perLevel ずつ上がる）。持っていなければ0。
inline float EffectPower(const std::array<PartDefinition, kPartCount>& parts, const PartLevels& levels, PartId id)
{
    const int level = LevelOf(levels, id);
    return level <= 0 ? 0.0f : 1.0f + parts[static_cast<size_t>(id)].perLevel * static_cast<float>(level - 1);
}

/// @brief 部品の Lv から、自機の性能の倍率を作る。連射は「1秒あたりの発射数」を上げるので、間隔は割る。
inline TankPartScales MakePartScales(const std::array<PartDefinition, kPartCount>& parts, const PartLevels& levels)
{
    TankPartScales scales{};
    scales.maxHp = LightBonus(parts, levels, PartId::Armor);
    scales.bodyDamage = LightBonus(parts, levels, PartId::Ram);
    scales.bulletDamage = LightBonus(parts, levels, PartId::Warhead) * (1.0f + 0.6f * EffectPower(parts, levels, PartId::HeavyWarhead));
    scales.reloadInterval = 1.0f / LightBonus(parts, levels, PartId::Loader);
    scales.moveSpeed = LightBonus(parts, levels, PartId::Thruster);
    scales.extraStamina = HasChange(levels, PartId::Thruster) ? 1.0f : 0.0f;
    return scales;
}

/// @brief 既存のカードの効果を使う部品を、自機の強化へ反映する。強さは effectPower に入れる。
/// @note 合体の部品の元の2つも効かせるには、levels に EffectiveLevels を渡す。
inline void ApplyPartCards(const std::array<PartDefinition, kPartCount>& parts, const PartLevels& levels, TankRunModifiers& modifiers)
{
    auto apply = [&](PartId id, bool& flag, tankrun::CardId card) {
        const float power = EffectPower(parts, levels, id);
        flag = power > 0.0f;
        modifiers.effectPower[tankrun::CardIndex(card)] = flag ? power : 1.0f;
    };
    apply(PartId::Pierce, modifiers.pierce, tankrun::CardId::Pierce);
    apply(PartId::ChainLightning, modifiers.chainLightning, tankrun::CardId::ChainLightning);
    apply(PartId::KillBurst, modifiers.killBurst, tankrun::CardId::KillBurst);
    apply(PartId::DashBurst, modifiers.dashBurst, tankrun::CardId::DashBurst);
}

/// @brief 回収器による、欠片を引き寄せる範囲の倍率を返す。
inline float CollectorMagnetScale(const std::array<PartDefinition, kPartCount>& parts, const PartLevels& levels)
{
    return LightBonus(parts, levels, PartId::Collector);
}

/// @brief 3択の1枚。part が無効（Count）のときは、修理（HP回復）の札。
struct PartOffer {
    PartId part = PartId::Count;
    int nextLevel = 0;
};

} // namespace survivor
