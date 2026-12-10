#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

// パーク（計画書 p15 の S3）。どの機体でも出る。
// パークは「どの値を、1段でいくつ変えるか」の効き目を1つ以上持つデータで、設定（survivor_endless.json の shop.perks）にだけある。
// 今ある効き目の組み合わせなら、json か調整パネル（F2）だけで新しいパークを足せる。
// 新しい「変えられる値」を足すときは、PerkStat と下の表に1行ずつ足し、その値を使う所で PerkSum か PerkScale を読む。
namespace survivor {

/// @brief パークで変えられる値。同じ値を変えるパークが2つあれば、足し合わせて効く。
enum class PerkStat {
    Lifesteal, // 与えたダメージの value 倍を回復する
    Armor,     // 最大HPを value 増やす
    Speed,     // 移動の速さを value 倍だけ上げる（0.12 なら +12%）
    Magnet,    // 欠片とスパナを引き寄せる範囲を value 倍だけ広げる
    UltCharge, // Q のゲージの溜まり方を value 倍だけ増やす
    Crit,      // 弾・爆発・直接の削りが、value の確率で2倍になる（会心）
    Area,      // 弾・爆発・炎・衝撃の輪の大きさを value 倍だけ広げる
    ExpGain,   // レベルの経験値を value 倍だけ多く入れる（ポイントは増えない）
    Guard,     // (kGuardBaseCooldown - value) 秒ごとに1回、当たりを防ぐ
    Revive,    // 1回だけ、倒れる当たりで HP を最大の value 倍にして立ち直る
    HealDrop,  // 敵がスパナ（回復。計画書 p8 の F5）を落とす確率を value 倍だけ上げる
    Count
};
inline constexpr size_t kPerkStatCount = static_cast<size_t>(PerkStat::Count);

/// @brief 当たりを防ぐ間隔の土台と下限（秒）。間隔は 土台 - 効き目の合計。
inline constexpr float kGuardBaseCooldown = 16.0f;
inline constexpr float kGuardMinCooldown = 3.0f;
inline float GuardCooldown(float value)
{
    return (std::max)(kGuardMinCooldown, kGuardBaseCooldown - value);
}
/// @brief 会心の威力の倍率。
inline constexpr float kCritScale = 2.0f;

/// @brief 変えられる値1つの、設定での名前と、画面での書き方。
struct PerkStatInfo {
    /// @brief 設定での名前。アイコン（perk_○○.png）と、強化の画面の試し見せの動きも、この名前で選ぶ。
    const char* key;
    const char* name;
    /// @brief 強化の札の1行（「前 → 後」）と、今の合計の説明。{v} に数字が入る。
    const char* change;
    const char* total;
    const char* sign;
    const char* unit;
    /// @brief 画面に出すときに掛ける数（割合なら100）。
    float scale;
    /// @brief 今の合計を小数1桁まで書くか（書かないときは四捨五入）。
    bool totalDecimal;
    /// @brief 1段ぶんの強さの上限（調整パネルと読み込みで止める）。
    float max;
};

inline const PerkStatInfo& GetPerkStatInfo(PerkStat stat)
{
    static constexpr std::array<PerkStatInfo, kPerkStatCount> kStats{{
        {"lifesteal", "与えたダメージで回復（割合）", "与えたダメージの {v} を回復", "与えたダメージの {v} で回復", "", "%", 100.0f, true, 1.0f},
        {"armor", "最大HP", "最大HP {v}", "最大HP {v}", "+", "", 1.0f, false, 1000.0f},
        {"speed", "移動の速さ（割合）", "移動 {v}", "移動の速さ {v}", "+", "%", 100.0f, false, 5.0f},
        {"magnet", "引き寄せる範囲（割合）", "引き寄せる範囲 {v}", "欠片を引き寄せる範囲 {v}", "+", "%", 100.0f, false, 20.0f},
        {"ultCharge", "Q の溜まり方（割合）", "Q の溜まり方 {v}", "Q のゲージの溜まり方 {v}", "+", "%", 100.0f, false, 10.0f},
        {"crit", "会心の確率", "会心 {v}（威力2倍）", "{v} の確率で威力2倍", "", "%", 100.0f, false, 1.0f},
        {"area", "弾と爆発の大きさ（割合）", "弾と爆発の大きさ {v}", "弾・爆発の大きさ {v}", "+", "%", 100.0f, false, 5.0f},
        {"expGain", "経験値（割合）", "経験値 {v}", "経験値 {v}", "+", "%", 100.0f, false, 10.0f},
        {"guard", "当たりを防ぐ間隔を縮める（秒）", "当たりを防ぐ {v}ごと", "{v}ごとに1回、当たりを防ぐ", "", "秒", 1.0f, false, 13.0f},
        {"revive", "立ち直る HP（割合）", "倒れても1回、HP {v} で立ち直る", "倒れても1回、HP {v} で立ち直る", "", "%", 100.0f, false, 1.0f},
        {"healDrop", "スパナが落ちる率（割合）", "スパナが落ちる率 {v}", "スパナの落ちやすさ {v}", "+", "%", 100.0f, false, 20.0f},
    }};
    return kStats[static_cast<size_t>(stat)];
}

/// @brief 設定での名前から、変えられる値を探す。無ければ Count。
inline PerkStat FindPerkStat(const std::string& key)
{
    for (size_t i = 0; i < kPerkStatCount; ++i) {
        if (key == GetPerkStatInfo(static_cast<PerkStat>(i)).key) {
            return static_cast<PerkStat>(i);
        }
    }
    return PerkStat::Count;
}

/// @brief 効き目1つ：stat を、1段ごとに value だけ変える。
struct PerkEffect {
    PerkStat stat = PerkStat::Armor;
    float value = 0.0f;
};

/// @brief パーク1つ。
struct PerkDefinition {
    /// @brief 設定での名前。機体の固有パッシブ（heroes の innatePerk）も、この名前で選ぶ。
    std::string key;
    std::string name;
    std::string text;
    int price = 150;
    /// @brief 段の上限（0 なら設定の perkMaxTier。予備の動力のような1回きりの物は1）。
    int maxTier = 0;
    std::vector<PerkEffect> effects;

    bool Changes(PerkStat stat) const
    {
        return std::any_of(effects.begin(), effects.end(), [stat](const PerkEffect& effect) { return effect.stat == stat; });
    }
    /// @brief アイコンと試し見せの名前。始めに書いた効き目の物を使う。
    std::string Icon() const
    {
        return std::string("perk_") + (effects.empty() ? "default" : GetPerkStatInfo(effects.front().stat).key);
    }
};

/// @brief 名前からパークを探す。無ければ nullptr。
inline const PerkDefinition* FindPerk(const std::vector<PerkDefinition>& perks, const std::string& key)
{
    const auto it = std::find_if(perks.begin(), perks.end(), [&](const PerkDefinition& perk) { return perk.key == key; });
    return it != perks.end() ? &*it : nullptr;
}

/// @brief 効き目1つの説明。change なら「前 → 後」（tier は今の段。0 なら後の値だけ）、そうでなければ段 tier での合計。
inline std::string PerkEffectText(const PerkEffect& effect, int tier, bool change)
{
    const PerkStatInfo& info = GetPerkStatInfo(effect.stat);
    // whole なら四捨五入した整数、そうでなければ小数1桁まで（ちょうどの数なら小数は書かない。decimal ならいつも書く）。
    auto number = [&](int at, bool whole, bool decimal) {
        const float total = effect.value * static_cast<float>(at);
        const float shown = effect.stat == PerkStat::Guard ? GuardCooldown(total) : total * info.scale;
        const int tenths = whole ? static_cast<int>(std::round(shown)) * 10 : static_cast<int>(std::round(shown * 10.0f));
        return info.sign + std::to_string(tenths / 10) + (decimal || tenths % 10 != 0 ? "." + std::to_string(tenths % 10) : std::string()) + info.unit;
    };
    const std::string value = !change ? number(tier, !info.totalDecimal, info.totalDecimal)
                                      : (tier > 0 ? number(tier, false, false) + " → " : std::string()) + number(tier + 1, false, false);
    std::string text = change ? info.change : info.total;
    return text.replace(text.find("{v}"), 3, value);
}

/// @brief パーク全体の説明。効き目が2つ以上なら separator でつなぐ。効き目が無ければ説明文。
inline std::string PerkText(const PerkDefinition& perk, int tier, bool change, const char* separator)
{
    std::string text;
    for (const PerkEffect& effect : perk.effects) {
        text += (text.empty() ? "" : separator) + PerkEffectText(effect, tier, change);
    }
    return text.empty() ? perk.text : text;
}

/// @brief 強化の札に出す文（tier は今の段）。効き目ごとに1行。
inline std::string PerkChangeText(const PerkDefinition& perk, int tier)
{
    return PerkText(perk, tier, true, "\n");
}

/// @brief 段 tier での合計の説明。
inline std::string PerkTotalText(const PerkDefinition& perk, int tier)
{
    return PerkText(perk, tier, false, "・");
}

/// @brief 設定の shop.perks（並び）を読む。並びの順に、ショップと持ち物の画面に出る。
/// @note 名前の無い物・同じ名前の2つ目・知らない効き目は読まない（効き目の無くなったパークは、調整パネルで分かるように残す）。
inline void ReadPerks(const nlohmann::json& root, std::vector<PerkDefinition>& perks)
{
    if (!root.is_array()) {
        return;
    }
    auto text = [](const nlohmann::json& item, const char* key) {
        return item.contains(key) && item.at(key).is_string() ? item.at(key).get<std::string>() : std::string();
    };
    auto number = [](const nlohmann::json& item, const char* key, int fallback, int high) {
        return item.contains(key) && item.at(key).is_number() ? (std::clamp)(item.at(key).get<int>(), 0, high) : fallback;
    };
    perks.clear();
    for (const auto& item : root) {
        if (!item.is_object()) {
            continue;
        }
        PerkDefinition perk;
        perk.key = text(item, "key");
        if (perk.key.empty() || FindPerk(perks, perk.key)) {
            continue;
        }
        perk.name = text(item, "name");
        perk.text = text(item, "text");
        perk.price = number(item, "price", perk.price, 10000);
        perk.maxTier = number(item, "maxTier", 0, 9);
        if (item.contains("effects") && item.at("effects").is_array()) {
            for (const auto& entry : item.at("effects")) {
                const PerkStat stat = entry.is_object() ? FindPerkStat(text(entry, "stat")) : PerkStat::Count;
                if (stat != PerkStat::Count && entry.contains("value") && entry.at("value").is_number()) {
                    perk.effects.push_back({stat, (std::clamp)(entry.at("value").get<float>(), 0.0f, GetPerkStatInfo(stat).max)});
                }
            }
        }
        perks.push_back(std::move(perk));
    }
}

inline nlohmann::json WritePerks(const std::vector<PerkDefinition>& perks)
{
    nlohmann::json root = nlohmann::json::array();
    for (const PerkDefinition& perk : perks) {
        nlohmann::json item = {{"key", perk.key}, {"name", perk.name}, {"text", perk.text}, {"price", perk.price}, {"effects", nlohmann::json::array()}};
        if (perk.maxTier > 0) {
            item["maxTier"] = perk.maxTier;
        }
        for (const PerkEffect& effect : perk.effects) {
            nlohmann::json entry = nlohmann::json::object();
            entry["stat"] = GetPerkStatInfo(effect.stat).key;
            entry["value"] = std::round(static_cast<double>(effect.value) * 10000.0) / 10000.0;
            item["effects"].push_back(std::move(entry));
        }
        root.push_back(std::move(item));
    }
    return root;
}
} // namespace survivor
