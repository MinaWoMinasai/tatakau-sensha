#pragma once
#include "game/run/SurvivorSubWeapons.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <string>
#include <type_traits>

// 副武器の数値と説明文（計画書 p15 の S2）。resources/configs/survivor_endless.json の subWeapons から読み、調整パネル（F2）で触る。
// 値は1種1つの構造体に置き、Fields に「json の名前・画面の名前・値・下限・上限」を1行ずつ書く。
// 読み込み・保存・調整パネル・説明文の差し込みは、全部この一覧を回すので、値を足すときは Fields に1行足すだけでよい。
// 遊びながら変える値だけをここに置く。見た目の色や太さは、各副武器の cpp の名前付きの定数。
namespace survivor {

inline constexpr int kMaxOrbitBalls = 8;
inline constexpr int kMaxDrones = 6;
inline constexpr int kMaxTurretTargets = 4;

/// @brief まわる衛星。
struct OrbitNumbers {
    float spinSpeed = 2.6f;
    float hitInterval = 0.3f;
    float ballRadius = 0.65f;
    float awakenPush = 6.0f;
    struct Tier {
        int count = 0;
        float ring = 0.0f;
        float damage = 0.0f;
        template <class Self, class V> static void Fields(Self& self, V&& v)
        {
            v("count", "球の数", self.count, 1, kMaxOrbitBalls);
            v("ring", "輪の半径", self.ring, 0.5f, 15.0f);
            v("damage", "威力（主砲1発の何倍）", self.damage, 0.0f, 50.0f);
        }
    };
    // 触れないと当たらないので、1回の威力は砲より高め。
    std::array<Tier, kMaxSubWeaponTier> tiers{{{2, 3.0f, 1.2f}, {2, 3.0f, 1.5f}, {3, 3.0f, 1.6f}, {3, 3.4f, 1.9f}, {4, 4.0f, 2.0f}}};
    template <class Self, class V> static void Fields(Self& self, V&& v)
    {
        v("spinSpeed", "回る速さ（ラジアン/秒）", self.spinSpeed, 0.0f, 20.0f);
        v("hitInterval", "当てる間隔（秒）", self.hitInterval, 0.05f, 5.0f);
        v("ballRadius", "球の半径", self.ballRadius, 0.1f, 5.0f);
        v("awakenPush", "覚醒で押し返す強さ", self.awakenPush, 0.0f, 50.0f);
    }
};

/// @brief 見張りの砲。
struct TurretNumbers {
    float range = 15.0f;
    float shotSpeed = 1.6f;
    float shotSize = 0.7f;
    struct Tier {
        float interval = 1.0f;
        float damage = 0.0f;
        int targets = 1;
        int pierce = 0;
        template <class Self, class V> static void Fields(Self& self, V&& v)
        {
            v("interval", "撃つ間隔（秒）", self.interval, 0.05f, 30.0f);
            v("damage", "威力（主砲1発の何倍）", self.damage, 0.0f, 50.0f);
            v("targets", "一度に狙う数", self.targets, 1, kMaxTurretTargets);
            v("pierce", "貫く数", self.pierce, 0, 20);
        }
    };
    std::array<Tier, kMaxSubWeaponTier> tiers{{{1.0f, 1.0f, 1, 0}, {0.8f, 1.15f, 1, 0}, {0.65f, 1.3f, 1, 0}, {0.65f, 1.3f, 2, 0}, {0.55f, 1.4f, 3, 1}}};
    template <class Self, class V> static void Fields(Self& self, V&& v)
    {
        v("range", "届く範囲", self.range, 1.0f, 60.0f);
        v("shotSpeed", "弾の速さ（倍）", self.shotSpeed, 0.1f, 10.0f);
        v("shotSize", "弾の大きさ（倍）", self.shotSize, 0.1f, 5.0f);
    }
};

/// @brief 置き地雷。
struct MineNumbers {
    int maxPlaced = 6;
    float armSeconds = 0.6f;
    float triggerRadius = 1.4f;
    int clusterCount = 3;
    float clusterDistance = 0.9f;
    float clusterRadius = 0.6f;
    float clusterDamage = 0.5f;
    struct Tier {
        float interval = 1.0f;
        float damage = 0.0f;
        float radius = 0.0f;
        template <class Self, class V> static void Fields(Self& self, V&& v)
        {
            v("interval", "置く間隔（秒）", self.interval, 0.05f, 30.0f);
            v("damage", "威力（主砲1発の何倍）", self.damage, 0.0f, 50.0f);
            v("radius", "爆発の半径", self.radius, 0.1f, 20.0f);
        }
    };
    std::array<Tier, kMaxSubWeaponTier> tiers{{{2.5f, 2.5f, 2.4f}, {2.1f, 3.0f, 2.5f}, {1.7f, 3.5f, 2.6f}, {1.5f, 3.8f, 2.9f}, {1.5f, 4.0f, 3.4f}}};
    template <class Self, class V> static void Fields(Self& self, V&& v)
    {
        v("maxPlaced", "置いておける数", self.maxPlaced, 1, 50);
        v("armSeconds", "動き出すまでの秒", self.armSeconds, 0.0f, 10.0f);
        v("triggerRadius", "爆発を始める近さ", self.triggerRadius, 0.1f, 10.0f);
        v("clusterCount", "覚醒の小さな爆発の数", self.clusterCount, 0, 12);
        v("clusterDistance", "小さな爆発の離れ方（半径の何倍）", self.clusterDistance, 0.0f, 5.0f);
        v("clusterRadius", "小さな爆発の大きさ（半径の何倍）", self.clusterRadius, 0.1f, 3.0f);
        v("clusterDamage", "小さな爆発の威力（元の何倍）", self.clusterDamage, 0.0f, 5.0f);
    }
};

/// @brief 迫撃砲。
struct MortarNumbers {
    float range = 16.0f;
    float fallSeconds = 0.7f;
    float shellGap = 0.12f;
    struct Tier {
        float interval = 1.0f;
        int shells = 1;
        float damage = 0.0f;
        float radius = 0.0f;
        template <class Self, class V> static void Fields(Self& self, V&& v)
        {
            v("interval", "落とす間隔（秒）", self.interval, 0.1f, 30.0f);
            v("shells", "一度に落ちる数", self.shells, 1, 20);
            v("damage", "威力（主砲1発の何倍）", self.damage, 0.0f, 50.0f);
            v("radius", "爆発の半径", self.radius, 0.1f, 20.0f);
        }
    };
    std::array<Tier, kMaxSubWeaponTier> tiers{{{3.0f, 1, 3.0f, 2.6f}, {3.0f, 1, 3.6f, 2.9f}, {2.6f, 2, 3.6f, 2.9f}, {2.2f, 2, 4.2f, 3.0f}, {2.0f, 3, 4.5f, 3.7f}}};
    template <class Self, class V> static void Fields(Self& self, V&& v)
    {
        v("range", "届く範囲", self.range, 1.0f, 60.0f);
        v("fallSeconds", "落ちるまでの秒", self.fallSeconds, 0.05f, 10.0f);
        v("shellGap", "2発目からのずれ（秒）", self.shellGap, 0.0f, 5.0f);
    }
};

/// @brief 随伴機。
struct DroneNumbers {
    float range = 13.0f;
    float ring = 2.2f;
    float shotSpeed = 1.5f;
    float shotSize = 0.6f;
    struct Tier {
        int count = 1;
        float interval = 1.0f;
        float damage = 0.0f;
        int pierce = 0;
        template <class Self, class V> static void Fields(Self& self, V&& v)
        {
            v("count", "機体の数", self.count, 1, kMaxDrones);
            v("interval", "撃つ間隔（秒）", self.interval, 0.05f, 30.0f);
            v("damage", "威力（主砲1発の何倍）", self.damage, 0.0f, 50.0f);
            v("pierce", "貫く数", self.pierce, 0, 20);
        }
    };
    std::array<Tier, kMaxSubWeaponTier> tiers{{{1, 0.9f, 0.9f, 0}, {1, 0.7f, 1.0f, 0}, {2, 0.7f, 1.0f, 0}, {2, 0.55f, 1.2f, 1}, {3, 0.5f, 1.3f, 2}}};
    template <class Self, class V> static void Fields(Self& self, V&& v)
    {
        v("range", "届く範囲", self.range, 1.0f, 60.0f);
        v("ring", "自機からの離れ方", self.ring, 0.5f, 15.0f);
        v("shotSpeed", "弾の速さ（倍）", self.shotSpeed, 0.1f, 10.0f);
        v("shotSize", "弾の大きさ（倍）", self.shotSize, 0.1f, 5.0f);
    }
};

/// @brief 火炎放射。間隔が 0 なら出し続ける。
struct FlameNumbers {
    float hitInterval = 0.25f;
    float burnSeconds = 2.0f;
    struct Tier {
        float interval = 0.0f;
        float duration = 0.0f;
        float range = 0.0f;
        float halfAngle = 0.0f;
        float damage = 0.0f;
        float burn = 0.0f;
        template <class Self, class V> static void Fields(Self& self, V&& v)
        {
            v("interval", "次に出すまでの秒（0 で出し続ける）", self.interval, 0.0f, 30.0f);
            v("duration", "出している秒", self.duration, 0.0f, 30.0f);
            v("range", "届く長さ", self.range, 0.5f, 30.0f);
            v("halfAngle", "扇の半分の角度（度）", self.halfAngle, 1.0f, 180.0f);
            v("damage", "1回の威力（主砲1発の何倍）", self.damage, 0.0f, 50.0f);
            v("burn", "燃える毎秒の威力（主砲1発の何倍）", self.burn, 0.0f, 50.0f);
        }
    };
    std::array<Tier, kMaxSubWeaponTier> tiers{{{3.0f, 1.2f, 4.5f, 25.0f, 0.5f, 0.4f},
                                               {2.8f, 1.6f, 5.0f, 25.0f, 0.6f, 0.45f},
                                               {2.6f, 1.6f, 5.0f, 32.0f, 0.7f, 0.6f},
                                               {2.0f, 1.6f, 6.0f, 32.0f, 0.8f, 0.7f},
                                               {0.0f, 0.0f, 6.5f, 42.0f, 0.9f, 0.9f}}};
    template <class Self, class V> static void Fields(Self& self, V&& v)
    {
        v("hitInterval", "当てる間隔（秒）", self.hitInterval, 0.05f, 5.0f);
        v("burnSeconds", "燃える秒", self.burnSeconds, 0.0f, 30.0f);
    }
};

/// @brief 衝撃の輪。
struct PulseNumbers {
    struct Tier {
        float interval = 1.0f;
        float radius = 0.0f;
        float damage = 0.0f;
        float push = 0.0f;
        template <class Self, class V> static void Fields(Self& self, V&& v)
        {
            v("interval", "出す間隔（秒）", self.interval, 0.1f, 30.0f);
            v("radius", "半径", self.radius, 0.1f, 30.0f);
            v("damage", "威力（主砲1発の何倍）", self.damage, 0.0f, 50.0f);
            v("push", "押す強さ", self.push, 0.0f, 100.0f);
        }
    };
    std::array<Tier, kMaxSubWeaponTier> tiers{{{4.0f, 3.5f, 1.5f, 6.0f}, {3.5f, 3.9f, 1.8f, 7.0f}, {3.0f, 3.9f, 2.2f, 8.0f}, {2.6f, 4.5f, 2.4f, 9.0f}, {2.2f, 5.3f, 2.8f, 10.0f}}};
    // 段で変わらない値は無い。
    template <class Self, class V> static void Fields(Self&, V&&) {}
};

/// @brief 副武器1種の、段ごとの説明文（[段-1]。最後は覚醒）。json にだけ書く。
/// `{interval}` のように書くと今の値が入り、`{prev.interval}` で1つ前の段の値、`{interval:1}` で小数1桁にそろう。
struct SubWeaponText {
    /// @brief ショップなどの詳しい説明。
    std::array<std::string, kMaxSubWeaponTier> detail;
    /// @brief 強化の札の1行。
    std::array<std::string, kMaxSubWeaponTier> effect;
};

/// @brief 副武器の数値と説明文の全部。
struct SubWeaponConfig {
    OrbitNumbers orbit{};
    TurretNumbers turret{};
    MineNumbers mine{};
    MortarNumbers mortar{};
    DroneNumbers drone{};
    FlameNumbers flame{};
    PulseNumbers pulse{};
    std::array<SubWeaponText, kSubWeaponCount> texts{};

    /// @brief 全部の種類について f(種類, その数値) を呼ぶ。
    template <class Self, class F> static void ForEach(Self& self, F&& f)
    {
        f(SubWeapon::Orbit, self.orbit);
        f(SubWeapon::Turret, self.turret);
        f(SubWeapon::Mine, self.mine);
        f(SubWeapon::Mortar, self.mortar);
        f(SubWeapon::Drone, self.drone);
        f(SubWeapon::Flame, self.flame);
        f(SubWeapon::Pulse, self.pulse);
    }
};

/// @brief 設定の subWeapons を読む。無い項目は今の値のままにし、範囲の外の値は端に寄せる。
inline void ReadSubWeapons(const nlohmann::json& root, SubWeaponConfig& config)
{
    if (!root.is_object()) {
        return;
    }
    auto reader = [](const nlohmann::json& object) {
        return [&object](const char* key, const char*, auto& value, auto low, auto high) {
            if (object.contains(key) && object.at(key).is_number()) {
                value = (std::clamp)(object.at(key).template get<std::remove_reference_t<decltype(value)>>(), low, high);
            }
        };
    };
    SubWeaponConfig::ForEach(config, [&](SubWeapon weapon, auto& numbers) {
        using Numbers = std::remove_reference_t<decltype(numbers)>;
        const char* key = GetSubWeaponInfo(weapon).key;
        if (!root.contains(key) || !root.at(key).is_object()) {
            return;
        }
        const nlohmann::json& object = root.at(key);
        Numbers::Fields(numbers, reader(object));
        if (!object.contains("tiers") || !object.at("tiers").is_array()) {
            return;
        }
        SubWeaponText& text = config.texts[static_cast<size_t>(weapon)];
        const nlohmann::json& tiers = object.at("tiers");
        for (size_t i = 0; i < numbers.tiers.size() && i < tiers.size(); ++i) {
            if (!tiers[i].is_object()) {
                continue;
            }
            Numbers::Tier::Fields(numbers.tiers[i], reader(tiers[i]));
            auto readText = [&](const char* name, std::string& value) {
                if (tiers[i].contains(name) && tiers[i].at(name).is_string()) {
                    value = tiers[i].at(name).get<std::string>();
                }
            };
            readText("text", text.detail[i]);
            readText("effect", text.effect[i]);
        }
    });
}

/// @brief 設定の subWeapons へ書く（前からある comment などは残す）。
inline void WriteSubWeapons(nlohmann::json& root, const SubWeaponConfig& config)
{
    auto writer = [](nlohmann::json& object) {
        return [&object](const char* key, const char*, const auto& value, auto, auto) {
            if constexpr (std::is_integral_v<std::remove_cv_t<std::remove_reference_t<decltype(value)>>>) {
                object[key] = value;
            } else {
                object[key] = std::round(static_cast<double>(value) * 10000.0) / 10000.0;
            }
        };
    };
    SubWeaponConfig::ForEach(config, [&](SubWeapon weapon, const auto& numbers) {
        using Numbers = std::remove_cv_t<std::remove_reference_t<decltype(numbers)>>;
        const SubWeaponText& text = config.texts[static_cast<size_t>(weapon)];
        nlohmann::json& object = root[GetSubWeaponInfo(weapon).key];
        if (!object.is_object()) {
            object = nlohmann::json::object();
        }
        Numbers::Fields(numbers, writer(object));
        nlohmann::json tiers = nlohmann::json::array();
        for (size_t i = 0; i < numbers.tiers.size(); ++i) {
            nlohmann::json tier = nlohmann::json::object();
            Numbers::Tier::Fields(numbers.tiers[i], writer(tier));
            tier["text"] = text.detail[i];
            tier["effect"] = text.effect[i];
            tiers.push_back(std::move(tier));
        }
        object["tiers"] = std::move(tiers);
    });
}

/// @brief 説明文の `{…}` を今の数値に置きかえる。知らない名前はそのまま残す（書きまちがいが見えるように）。
/// @param tier 説明する段（0 が Lv1）。
inline std::string FillSubWeaponText(const SubWeaponConfig& config, SubWeapon weapon, int tier, const std::string& source)
{
    auto format = [](double value, int decimals) {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.*f", decimals >= 0 ? decimals : 2, value);
        std::string text = buffer;
        if (decimals < 0) {
            text.erase(text.find_last_not_of('0') + 1);
            if (!text.empty() && text.back() == '.') {
                text.pop_back();
            }
        }
        return text;
    };
    auto lookUp = [&](std::string name, std::string& out) {
        int decimals = -1;
        if (const size_t colon = name.find(':'); colon != std::string::npos) {
            if (colon + 2 != name.size() || name[colon + 1] < '0' || name[colon + 1] > '4') {
                return false;
            }
            decimals = name[colon + 1] - '0';
            name.erase(colon);
        }
        int at = (std::clamp)(tier, 0, kMaxSubWeaponTier - 1);
        if (name.rfind("prev.", 0) == 0) {
            name.erase(0, 5);
            at = (std::max)(0, at - 1);
        }
        bool found = false;
        auto match = [&](const char* key, const char*, const auto& value, auto, auto) {
            if (name == key) {
                out = format(static_cast<double>(value), decimals);
                found = true;
            }
        };
        SubWeaponConfig::ForEach(config, [&](SubWeapon kind, const auto& numbers) {
            if (kind == weapon) {
                using Numbers = std::remove_cv_t<std::remove_reference_t<decltype(numbers)>>;
                Numbers::Fields(numbers, match);
                Numbers::Tier::Fields(numbers.tiers[static_cast<size_t>(at)], match);
            }
        });
        return found;
    };
    std::string text;
    for (size_t i = 0; i < source.size();) {
        const size_t close = source[i] == '{' ? source.find('}', i) : std::string::npos;
        std::string value;
        if (close != std::string::npos && lookUp(source.substr(i + 1, close - i - 1), value)) {
            text += value;
            i = close + 1;
        } else {
            text += source[i++];
        }
    }
    return text.empty() ? std::string("（説明なし）") : text;
}

/// @brief 強化の札に出す1行の効果（tier は今の段。0 は手に入れるとき、最後は覚醒）。
inline std::string SubWeaponEffect(const SubWeaponConfig& config, SubWeapon weapon, int tier)
{
    const int index = (std::clamp)(tier, 0, kMaxSubWeaponTier - 1);
    return FillSubWeaponText(config, weapon, index, config.texts[static_cast<size_t>(weapon)].effect[static_cast<size_t>(index)]);
}

/// @brief 3択の札の名前（tier は今の段）。Lv で数える。
inline std::string SubWeaponOfferName(SubWeapon weapon, int tier)
{
    const SubWeaponInfo& info = GetSubWeaponInfo(weapon);
    return tier <= 0 ? std::string("副武器：") + info.name : std::string(info.name) + " Lv" + std::to_string(tier + 1);
}

/// @brief 3択の札の詳しい説明（tier は今の段）。
inline std::string SubWeaponOfferText(const SubWeaponConfig& config, SubWeapon weapon, int tier)
{
    const int index = (std::clamp)(tier, 0, kMaxSubWeaponTier - 1);
    return FillSubWeaponText(config, weapon, index, config.texts[static_cast<size_t>(weapon)].detail[static_cast<size_t>(index)]) +
           (tier <= 0 ? "（勝手に動く）" : "");
}

} // namespace survivor
