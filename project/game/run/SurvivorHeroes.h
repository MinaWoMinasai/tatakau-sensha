#pragma once
#include <array>
#include <string>
#include <vector>

namespace survivor {
/// @brief 技の部品の種類（計画書 p4 の4章）。今の遊び方で使う物だけ残す（計画書 p14 の C2）。
enum class AbilityKind {
    None,     // 何もしない（空きの枠。主武器なら primary の武器で撃つ）
    Barrage,  // 自動で狙う弾幕（Q）：duration 秒、半径 radius の中の敵へ毎秒 rate 発、主砲1発の power 倍の弾を撃つ（熱は使わない）
    BurstGun, // 拡散連射（主武器。計画書 p7 の E5）：押している間（自動で撃つなら いつも）、毎秒 rate 発で duration 発を撃ち、撃ち終えたら
              // cooldown 秒待つ。弾は向いている方から ±radius 度ばらけ、威力は主砲1発の power 倍、大きさは size 倍。
              // 強化は7段（SurvivorShop.h の BurstGunAt）で、貫通・待ち時間・連射・爆発・覚醒（燃える）が付く
    Count
};

/// @brief 技の種類の設定での名前。
inline const char* AbilityKindKey(AbilityKind kind)
{
    static constexpr std::array<const char*, static_cast<size_t>(AbilityKind::Count)> kKeys{"none", "barrage", "burstGun"};
    return kKeys[static_cast<size_t>(kind)];
}

/// @brief 設定での名前から技の種類を探す。無ければ None。
inline AbilityKind FindAbilityKind(const std::string& key)
{
    for (size_t i = 0; i < static_cast<size_t>(AbilityKind::Count); ++i) {
        if (key == AbilityKindKey(static_cast<AbilityKind>(i))) {
            return static_cast<AbilityKind>(i);
        }
    }
    return AbilityKind::None;
}

/// @brief 1つの技（部品＋数値）。どの値を使うかは種類で決まる。
struct AbilityDefinition {
    AbilityKind kind = AbilityKind::None;
    /// @brief 画面と案内に出す名前。
    std::string name;
    /// @brief 撃ち終えてから次の連射までの秒（拡散連射。Q は使わず、ゲージで決まる）。
    float cooldown = 0.0f;
    /// @brief 効いている秒（弾幕）・一度の連射の弾の数（拡散連射）。
    float duration = 0.0f;
    /// @brief 主砲1発に対する威力の倍率。
    float power = 1.0f;
    /// @brief 弾幕の狙う範囲（ワールド単位）・拡散連射のばらけ（度）。
    float radius = 0.0f;
    /// @brief 1秒あたりの発射数。
    float rate = 0.0f;
    /// @brief 弾の大きさの倍率（拡散連射）。
    float size = 0.0f;
};

/// @brief 機体（ヒーロー）。主武器は weapons のキーか技の部品で、必殺技は Q の1つ（計画書 p4 の4章、p14 の C2）。
struct HeroDefinition {
    std::string key;
    std::string name;
    /// @brief 主武器（左クリック）。設定の weapons のキー。弾倉とリロードは使わず、熱だけで撃つ。
    std::string primary = "cannon";
    /// @brief 主武器の1発の熱の倍率の上書き（0 なら武器の値のまま）。弾を数えないので、撃ち続けられる長さはこれで決まる。
    float primaryHeatScale = 0.0f;
    /// @brief 主武器を技の部品にする（拡散連射）。kind が None なら primary の武器で撃つ。
    /// 部品のときも primary の武器は車体と砲塔の見た目に使い、弾は撃たない。
    AbilityDefinition primaryAbility{};
    /// @brief Q（コントローラーは B）の必殺技。
    AbilityDefinition ultimate{};
    /// @brief Q のゲージが満タンになるまでに要る量（与えたダメージ＋回復した量）。
    float ultimateCharge = 600.0f;
    /// @brief 最大HP（0 なら自機の値のまま）。
    int maxHp = 0;
    /// @brief 歩きの最高速度（毎秒。0 なら全機体共通の heroes.walkSpeed。計画書 p13 の A1）。
    float walkSpeed = 0.0f;
    /// @brief 会心率の土台（パーク「会心の照準」の値に足す。合計の上限は 0.9）。
    float critChance = 0.0f;
    /// @brief 固有パッシブ：最初から持っているパークの鍵（空なら無し）と段。その機体では、パークの段にこの段を足す。
    std::string innatePerk;
    int innatePerkTier = 1;
    /// @brief 解放に要る解放ポイント（0 なら最初から使える。計画書 p4 の K6）。
    int unlockCost = 0;
    /// @brief 最初に解放する機体か（まだなら、次に解放できるのはこの機体だけ）。
    bool unlockFirst = false;
};

/// @brief 古い機体の鍵を今の鍵へ読み替える（2026-11 に、標準型を "standard" に替えた）。
/// 古いセーブ・設定・環境変数 MYENGINE_SURVIVOR_HERO も読めるように、読む所で通す。
inline std::string CanonicalHeroKey(const std::string& key)
{
    if (key == "soldier") {
        return "standard";
    }
    return key;
}

/// @brief 機体の設定。enabled なら、武器の枠の遊び方の上で機体を使う（枠は主武器1つ、ホイールとリロードなし）。
struct HeroesConfig {
    bool enabled = true;
    /// @brief 出撃する機体（K6 で拠点の選ぶ画面にする）。
    std::string start = "standard";
    std::vector<HeroDefinition> heroes;
    /// @brief 機体の移動の速さの倍率（計画書 p7。敵とほぼ同じ速さにする。1 で今までと同じ）。
    float moveScale = 1.0f;
    /// @brief 機体の歩きの最高速度（ワールド単位/秒）。0 より大きければ moveScale の代わりにこれを使う（計画書 p7。自機の土台の速さ
    /// （毎秒17.4ほど）によらず、毎秒いくつと直接決める）。技とパークの倍率は、これに掛ける。
    float walkSpeed = 0.0f;
    /// @brief 機体を1台（start）だけにするか（計画書 p11 の D1）。機体選び・解放の画面と文字を出さず、すぐに始める。
    bool single = false;
    /// @brief 押さなくても向いている方へ主砲を撃ち続けるか（計画書 p7。遊んでいる間も F で切り替え）。
    bool autoFire = false;
    /// @brief 欠片でレベルが上がり、戦闘中に技の強化とパークの3択を選ぶか（計画書 p7 の E3。偽なら今までどおり欠片はレベルポイント）。
    bool levelUps = false;
    /// @brief レベルアップの3択に副武器（勝手に動く武器。SurvivorSubWeapons.h）も並べるか（計画書 p7 の E4。levelUps のときだけ）。
    bool subWeapons = false;
    /// @brief パークの段の上限（計画書 p8 の F1。段で強くなる）。1 なら今までどおり段なし。
    /// 段ごとに、パークの強さ（shop.perks の value）が足される（Lv3 なら value×3）。
    int perkMaxTier = 1;
    /// @brief レベルアップの3択に機体専用スキル（SurvivorHeroSkills.h。計画書 p8 の F2）も並べるか（levelUps のときだけ）。
    bool heroSkills = false;
    /// @brief 持てる副武器・パークの数（計画書 p8 の F1）。0 なら上限なし。埋まったら、持っている物の強化だけ並ぶ。
    int subWeaponSlots = 0;
    int perkSlots = 0;
    /// @brief 選ぶ物が無くなったときの埋め草（計画書 p8 の F1）。3択が3つに満たなければ足す。0 ならその埋め草は出さない。
    /// fillerHeal は最大HPに対する回復の割合（傷も同じだけ治す）、fillerMaxHp は最大HPの増え方、fillerPower は威力の増え方（0.05 で +5%）。
    float fillerHeal = 0.0f;
    int fillerMaxHp = 0;
    float fillerPower = 0.0f;
    /// @brief 途中の回復（計画書 p8 の F5）：敵が光るスパナを落とす確率（中ボスは必ず）・拾ったときの回復（最大HPに対する割合。
    /// 中ボスの物は1.5倍。傷も同じだけ治す）・消えるまでの秒（中ボスの物は消えない。0 なら消えない）・床に置ける数。healDropHeal が0なら落とさない。
    float healDropChance = 0.0f;
    float healDropHeal = 0.0f;
    float healDropLife = 45.0f;
    int healDropMax = 6;
    /// @brief 主武器の札の出方（計画書 p11 の B2b）。最初のレベルアップと、主武器が (mainOfferPity - 1) 回続けて出なかった次のレベルアップでは、
    /// 主武器の札を必ず並べる（Q の強化は主武器と別の種類にする）。0 なら何もしない。
    int mainOfferPity = 0;
    /// @brief 副武器7つの全部の威力（爆発・炎・燃えも）に掛ける倍率。
    float subWeaponPower = 1.0f;
};

/// @brief 設定ファイルが無いときの機体。標準型（K1）。
inline std::vector<HeroDefinition> DefaultHeroes()
{
    // 標準型（計画書 p4 の3章、p7 の E5）：拡散連射で撃ち、Q で自動で狙う弾幕。
    HeroDefinition standard;
    standard.key = "standard";
    standard.name = "標準型";
    standard.primary = "machineGun";
    standard.primaryHeatScale = 1.0f;
    standard.primaryAbility = {AbilityKind::BurstGun, "拡散連射", 1.0f, 5.0f, 3.5f, 8.0f, 2.5f, 1.0f};
    standard.ultimate = {AbilityKind::Barrage, "弾幕", 0.0f, 5.0f, 0.8f, 18.0f, 14.0f};
    standard.ultimateCharge = 2000.0f;
    standard.maxHp = 100;
    return {standard};
}

/// @brief キーから機体の番号を探す。無ければ -1。
inline int FindHero(const std::vector<HeroDefinition>& heroes, const std::string& key)
{
    for (size_t i = 0; i < heroes.size(); ++i) {
        if (heroes[i].key == key) {
            return static_cast<int>(i);
        }
    }
    return -1;
}
} // namespace survivor
