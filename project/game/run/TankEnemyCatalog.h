#pragma once
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

// 敵戦車の種類の表（resources/configs/tank_enemies.json）。描画やシーンに依存しない。
// 不明な行動名は、黙って別の攻撃をする敵を作るのではなく、エラーとして拒否する。
namespace tankcontent {
inline constexpr const char* kCatalogPath = "resources/configs/tank_enemies.json";
inline constexpr std::size_t kMaxDefinitions = 128;

/// @brief UTF-8のファイル名をファイルシステムのパスへ変換する。
inline std::filesystem::path Utf8Path(const std::string& path)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(path.data()), path.size()));
}

/// @brief 敵の行動の種類。
enum class EnemyBehavior {
    Square,
    Triangle,
    Pentagon,
    Shooter,
    Charger,
    Sniper,
    Skirmisher,
    Flanker,
    Suppressor,
    ShieldGuard,
    BladeGuard,
    SummonerCommander,
    EMPJammer,
    ReflectArmor
};

/// @brief 敵1種類の識別子・性能・攻撃設定。実行中の敵の状態は ExpEnemy が持つ。
struct Enemy {
    std::string id, name;
    EnemyBehavior behavior = EnemyBehavior::Charger;
    int hp = 24, contactDamage = 8, bulletDamage = 10, creditDrop = 5;
    float moveSpeedScale = 1, fireIntervalScale = 1;
    int magazineSize = 0; // 0なら行動の既定値を選ぶ。
    float reloadSeconds = 0;
    std::array<float, 4> color{1.6f, 0.36f, 0.1f, 1};
};

/// @brief 敵の種類の一覧。
struct Catalog {
    std::vector<Enemy> enemies;
};

inline constexpr std::array<const char*, 14> kBehaviorIds{"Square",     "Triangle",          "Pentagon",  "Shooter",     "Charger",
                                                          "Sniper",     "Skirmisher",        "Flanker",   "Suppressor",  "ShieldGuard",
                                                          "BladeGuard", "SummonerCommander", "EMPJammer", "ReflectArmor"};
inline constexpr std::array<const char*, 14> kBehaviorNames{"四角資源",   "三角資源",   "五角資源",   "射撃砲台",   "突進兵",
                                                            "狙撃兵",     "機動射撃兵", "接近散弾兵", "制圧射撃兵", "シールド兵",
                                                            "ブレード兵", "召喚指揮兵", "EMP妨害兵",  "反射装甲兵"};

/// @brief 経験値の値を通貨へ換算する。
inline int CreditsFromExperience(int amount)
{
    return amount <= 0 ? 0 : (std::clamp)(amount / 5, 1, 100000);
}

/// @brief 敵を識別子で探す。無ければ nullptr。
inline const Enemy* FindEnemy(const Catalog& c, const std::string& id)
{
    const auto it = std::find_if(c.enemies.begin(), c.enemies.end(), [&](const Enemy& enemy) {
        return enemy.id == id;
    });
    return it == c.enemies.end() ? nullptr : &*it;
}

/// @brief ファイルが無いときに使う既定の一覧（行動ごとに1種類と、重装突進兵・高速狙撃兵）。
inline Catalog DefaultCatalog()
{
    Catalog c;
    const int hp[] = {6, 10, 24, 14, 30, 24, 28, 32, 42, 80, 65, 75, 60, 90};
    const int drops[] = {2, 3, 7, 5, 6, 6, 6, 7, 9, 12, 12, 12, 12, 14};
    const std::array<std::array<float, 4>, 14> colors{{{1, 0.86f, 0.2f, 1},
                                                       {1, 0.3f, 0.35f, 1},
                                                       {0.35f, 0.48f, 1, 1},
                                                       {0.95f, 0.25f, 0.18f, 1},
                                                       {1.6f, 0.36f, 0.1f, 1},
                                                       {1.4f, 0.16f, 0.72f, 1},
                                                       {0.2f, 1.45f, 1.75f, 1},
                                                       {1.75f, 0.25f, 0.8f, 1},
                                                       {1.6f, 0.95f, 0.16f, 1},
                                                       {.18f, 1.2f, 1.6f, 1},
                                                       {1.6f, .38f, .12f, 1},
                                                       {.85f, .45f, 1.7f, 1},
                                                       {.3f, .9f, 1.7f, 1},
                                                       {1.5f, .25f, .9f, 1}}};
    for (std::size_t i = 0; i < kBehaviorIds.size(); ++i) {
        Enemy e;
        e.id = kBehaviorIds[i];
        e.name = kBehaviorNames[i];
        e.behavior = static_cast<EnemyBehavior>(i);
        e.hp = hp[i];
        e.creditDrop = drops[i];
        e.color = colors[i];
        if (e.behavior == EnemyBehavior::Flanker) {
            e.bulletDamage = 6;
        }
        if (e.behavior == EnemyBehavior::Suppressor) {
            e.bulletDamage = 7;
        }
        if (e.behavior == EnemyBehavior::ShieldGuard) {
            e.bulletDamage = 8;
        }
        if (e.behavior == EnemyBehavior::BladeGuard) {
            e.contactDamage = 18;
        }
        if (e.behavior == EnemyBehavior::SummonerCommander) {
            e.bulletDamage = 5;
        }
        if (e.behavior == EnemyBehavior::ReflectArmor) {
            e.contactDamage = 10;
            e.bulletDamage = 8;
        }
        c.enemies.push_back(e);
    }
    auto armored = c.enemies[4];
    armored.id = "ArmoredCharger";
    armored.name = "重装突進兵";
    armored.hp = 65;
    armored.moveSpeedScale = 0.75f;
    armored.creditDrop = 12;
    armored.color = {1.4f, 0.8f, 0.1f, 1};
    c.enemies.push_back(armored);
    auto rapid = c.enemies[5];
    rapid.id = "RapidSniper";
    rapid.name = "高速狙撃兵";
    rapid.hp = 32;
    rapid.fireIntervalScale = 0.72f;
    rapid.creditDrop = 10;
    rapid.color = {0.5f, 0.3f, 1.7f, 1};
    c.enemies.push_back(rapid);
    return c;
}

/// @brief 識別子に使える文字か（英数字・_・-、64文字まで）。
inline bool ValidId(const std::string& id)
{
    return !id.empty() && id.size() <= 64 && std::all_of(id.begin(), id.end(), [](unsigned char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-';
    });
}

/// @brief 一覧を検証する。範囲外なら偽を返し、error に理由を入れる。
inline bool ValidateCatalog(const Catalog& c, std::string& error)
{
    auto fail = [&](const std::string& s) {
        error = s;
        return false;
    };
    if (c.enemies.empty() || c.enemies.size() > kMaxDefinitions) {
        return fail("敵: 件数は1〜128です。");
    }
    std::set<std::string> ids;
    for (const auto& item : c.enemies) {
        if (!ValidId(item.id) || !ids.insert(item.id).second || item.name.empty() || item.name.size() > 192) {
            return fail("敵: IDの重複・不正文字、または空の名前があります。");
        }
    }
    auto bounded = [](float v, float lo, float hi) {
        return std::isfinite(v) && v >= lo && v <= hi;
    };
    for (const auto& e : c.enemies) {
        const bool colorValid = bounded(e.color[0], 0, 4) && bounded(e.color[1], 0, 4) && bounded(e.color[2], 0, 4) && bounded(e.color[3], 0.05f, 1);
        if (e.behavior < EnemyBehavior::Square || e.behavior > EnemyBehavior::ReflectArmor || e.hp < 1 || e.hp > 9999 ||
            e.contactDamage < 0 || e.contactDamage > 999 || e.bulletDamage < 1 || e.bulletDamage > 999 || e.creditDrop < 0 ||
            e.creditDrop > 999 || !bounded(e.moveSpeedScale, 0.1f, 3) || !bounded(e.fireIntervalScale, 0.3f, 4) || e.magazineSize < 0 ||
            e.magazineSize > 8 || !bounded(e.reloadSeconds, 0, 8) || (e.reloadSeconds > 0 && e.reloadSeconds < 0.8f) || !colorValid) {
            return fail("敵: HP・速度・ダメージ・色が範囲外です。");
        }
    }
    error.clear();
    return true;
}

/// @brief JSON から一覧を読む。形が違うか範囲外なら偽を返し、error に理由を入れる（output は変えない）。
inline bool CatalogFromJson(const nlohmann::json& j, Catalog& output, std::string& error)
{
    try {
        if (!j.is_object() || !j.contains("enemies") || !j.at("enemies").is_array() || j.at("enemies").size() > kMaxDefinitions) {
            throw std::runtime_error("enemies の配列が要ります");
        }
        Catalog c;
        for (const auto& v : j.at("enemies")) {
            for (const char* key : {"hp", "contactDamage", "bulletDamage", "creditDrop"}) {
                if (!v.at(key).is_number_integer()) {
                    throw std::runtime_error(std::string("Integer field required: ") + key);
                }
            }
            Enemy e;
            e.id = v.at("id").get<std::string>();
            e.name = v.at("name").get<std::string>();
            const auto behavior = v.at("behavior").get<std::string>();
            const auto it = std::find(kBehaviorIds.begin(), kBehaviorIds.end(), behavior);
            if (it == kBehaviorIds.end()) {
                throw std::runtime_error("Unknown behavior: " + behavior);
            }
            e.behavior = static_cast<EnemyBehavior>(it - kBehaviorIds.begin());
            e.hp = v.at("hp").get<int>();
            e.contactDamage = v.at("contactDamage").get<int>();
            e.bulletDamage = v.at("bulletDamage").get<int>();
            e.creditDrop = v.at("creditDrop").get<int>();
            e.moveSpeedScale = v.at("moveSpeedScale").get<float>();
            e.fireIntervalScale = v.at("fireIntervalScale").get<float>();
            e.magazineSize = v.value("magazineSize", 0);
            e.reloadSeconds = v.value("reloadSeconds", 0.0f);
            e.color = v.at("color").get<std::array<float, 4>>();
            c.enemies.push_back(std::move(e));
        }
        if (!ValidateCatalog(c, error)) {
            return false;
        }
        output = std::move(c);
        error.clear();
        return true;
    }
    catch (const std::exception& ex) {
        error = ex.what();
        return false;
    }
}

/// @brief ファイルから一覧を読む。
inline bool LoadCatalog(const std::string& path, Catalog& output, std::string& error)
{
    try {
        std::ifstream input(Utf8Path(path));
        if (!input) {
            error = "読込できません: " + path;
            return false;
        }
        nlohmann::json j;
        input >> j;
        return CatalogFromJson(j, output, error);
    }
    catch (const std::exception& ex) {
        error = ex.what();
        return false;
    }
}
} // namespace tankcontent
