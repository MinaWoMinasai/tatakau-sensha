#pragma once
#include "Struct.h"
#include "game/render/session/TubeEffects.h"
#include "game/run/SurvivorSubWeaponConfig.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <ostream>

class Collider;

namespace gameplay {
struct GameWorld;
}

// 副武器の共通の型（計画書 p15 の S1）。副武器は1種1ファイル（このフォルダーの Orbit.cpp など）で、
// 機体の技の土台（HeroAbilityCore）は一覧を回して呼ぶだけにする。
// 新しい副武器を足すとき：SurvivorSubWeapons.h の列挙と名前の表に1行ずつ、SurvivorSubWeaponConfig.h に数値の構造体と一覧の1行、
// 設定の subWeapons に説明文、このフォルダーに1ファイル、SubWeaponRegistry.cpp の一覧に1行。
namespace gameplay::subweapon {

/// @brief 副武器が使う、機体の側の働き。HeroAbilityCore が受け持つ。
class SubWeaponHost {
public:
    /// @brief 同じプレイの共有状態（自機・敵・弾・画面の表示）。
    virtual GameWorld& SubWorld() const = 0;
    /// @brief 副武器の数値（設定の subWeapons）。F2 で変わるので、控えずに毎回ここから読む。
    virtual const survivor::SubWeaponConfig& SubNumbers() const = 0;
    /// @brief ボス（world の enemy_）を狙ってよいか。
    virtual bool SubBossTarget() const = 0;
    /// @brief 主砲1発に scale を掛けた、副武器の威力（副武器の威力の倍率込み）。直接削る副武器が使う。
    virtual float SubDamageUnit(float scale) const = 0;
    /// @brief 弾・爆発に掛ける副武器の威力の倍率（自機の弾・爆発は、主砲1発の威力を自分で掛ける）。
    virtual float SubShotPower() const = 0;
    /// @brief 弾・爆発・炎・衝撃の輪の大きさの倍率（パーク「大きな弾頭」）。
    virtual float SubAreaScale() const = 0;
    /// @brief 敵（ExpEnemy かボス）に直接ダメージを与える。与えた量を返す。
    virtual uint32_t SubDealDamage(Collider* target, bool rival, uint32_t amount, const myEngine::Vector3& from) = 0;
    /// @brief origin のまわりを押し返して削る（衝撃波）。
    virtual void SubShockwave(const myEngine::Vector3& origin, float radius, float damage, float strength, bool clearBullets) = 0;
    /// @brief 機体の乱数を1つ進めて返す（拡散連射と同じ並びを使う）。
    virtual uint32_t NextSubRandom() = 0;
    /// @brief 衛星の回る角度。地雷の覚醒の爆発の向きと、反応装甲の六角の向きにも使う。
    virtual float SubSpinAngle() const = 0;
    virtual void SetSubSpinAngle(float angle) = 0;

protected:
    ~SubWeaponHost() = default;
};

/// @brief 副武器を描くときに使う物。
struct SubWeaponDraw {
    myEngine::NeonGridRenderer& renderer;
    const tubefx::Look& look;
    /// @brief 管の線で描くか（計画書 p10 の16章の M3）。真なら太さをそろえた1本の線にし、中の白い輪は描かない。
    bool tubes;
    myEngine::Vector3 cameraForward;
    /// @brief 自機の位置。
    myEngine::Vector3 self;

    /// @brief 床と平行な輪（または多角形）を描く。
    void Circle(const myEngine::Vector3& center, float radius, float width, const myEngine::Vector4& color, float phase, int sides) const
    {
        if (tubes) {
            tubefx::Circle(renderer, look, center, radius, 0.05f + width * 0.1f, tubefx::Steady(color), phase, sides, cameraForward, 0.6f);
            return;
        }
        for (int n = 0; n < sides; ++n) {
            const float a = phase + kTwoPi * static_cast<float>(n) / static_cast<float>(sides),
                        b = phase + kTwoPi * static_cast<float>(n + 1) / static_cast<float>(sides);
            renderer.QueueLine(center + myEngine::Vector3{std::cos(a) * radius, std::sin(a) * radius, kFloorOffset},
                               center + myEngine::Vector3{std::cos(b) * radius, std::sin(b) * radius, kFloorOffset}, width, color);
        }
    }

    static constexpr float kTwoPi = 6.2831853f;
    /// @brief 副武器の線を床より少し手前に出す量（床の格子に埋もれないように）。
    static constexpr float kFloorOffset = -0.3f;
};

/// @brief 副武器1種の動きと見た目。段（tier）は 0（持っていない）〜kMaxSubWeaponTier（覚醒）。
class SubWeaponBehavior {
public:
    virtual ~SubWeaponBehavior() = default;

    /// @brief 区画（ステージ）の始めの状態にする。
    virtual void Reset() {}
    /// @brief 動かす。持っていない（tier が 0）ときも呼ぶ（落ちている砲弾など、持たなくなっても続く物のため）。dt は区画の時間で正。
    virtual void Update(SubWeaponHost& host, int tier, float dt) = 0;
    /// @brief 見た目を積む。tier が 0 のときも呼ぶ。
    virtual void Draw(const SubWeaponHost& host, int tier, const SubWeaponDraw& draw) const
    {
        (void)host;
        (void)tier;
        (void)draw;
    }
    /// @brief 自動確認の記録を `,"名前":値` の形で書き足す。
    virtual void AppendRecord(std::ostream& out) const = 0;
};

/// @brief 副武器を列挙の順に全部作る（SubWeaponRegistry.cpp）。
std::array<std::unique_ptr<SubWeaponBehavior>, survivor::kSubWeaponCount> CreateAll();

/// @brief 2点の床の上の距離（高さを見ない）。
inline float Planar(const myEngine::Vector3& a, const myEngine::Vector3& b)
{
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}

/// @brief 段ごとの表から、今の段の値を取る（tier は 1 以上）。
template <class Tier>
const Tier& TierOf(const std::array<Tier, survivor::kMaxSubWeaponTier>& table, int tier)
{
    return table[static_cast<size_t>(tier - 1)];
}

/// @brief 威力を敵に与える整数にする（0 にはしない）。
inline uint32_t DamageAmount(float damage)
{
    return static_cast<uint32_t>((std::max)(1.0f, std::round(damage)));
}

/// @brief 覚醒（最後の段）か。
inline bool IsAwakened(int tier)
{
    return tier >= survivor::kMaxSubWeaponTier;
}

std::unique_ptr<SubWeaponBehavior> MakeOrbit();
std::unique_ptr<SubWeaponBehavior> MakeTurret();
std::unique_ptr<SubWeaponBehavior> MakeMine();
std::unique_ptr<SubWeaponBehavior> MakeMortar();
std::unique_ptr<SubWeaponBehavior> MakeDrone();
std::unique_ptr<SubWeaponBehavior> MakeFlame();
std::unique_ptr<SubWeaponBehavior> MakePulse();

} // namespace gameplay::subweapon
