#pragma once
#include "Struct.h"
#include "game/render/session/TubeEffects.h"
#include "game/run/SurvivorHeroSkills.h"
#include "game/run/SurvivorHeroes.h"
#include "game/run/SurvivorSubWeaponConfig.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

class Collider;

namespace gameplay {
struct GameWorld;

/// @brief 機体の部品（技 abilities/・副武器 subweapons/）が使う、機体の側の働き。HeroAbilityCore が受け持つ。
/// 部品は機体の中身を直接さわらず、ここにある物だけを使う（計画書 p16 の3章）。
class HeroHost {
public:
    /// @brief 同じプレイの共有状態（自機・敵・弾・画面の表示）。
    virtual GameWorld& HostWorld() const = 0;
    /// @brief ボス（world の enemy_）を狙ってよいか。
    virtual bool BossTarget() const = 0;
    /// @brief 主砲1発に scale を掛けた威力。直接削る技が使う。
    virtual float DamageUnit(float scale) const = 0;
    /// @brief 技の弾・爆発に掛ける威力の倍率（自機の弾・爆発は、主砲1発の威力を自分で掛ける）。
    virtual float ShotPower() const = 0;
    /// @brief 弾・爆発・炎・衝撃の輪・斬撃の大きさの倍率（パーク「大きな弾頭」）。
    virtual float AreaScale() const = 0;
    /// @brief 敵（ExpEnemy かボス）に直接ダメージを与える。与えた量を返す。
    virtual uint32_t DealDamage(Collider* target, bool rival, uint32_t amount, const myEngine::Vector3& from) = 0;
    /// @brief origin のまわりを押し返して削る（衝撃波）。
    virtual void Shockwave(const myEngine::Vector3& origin, float radius, float damage, float strength, bool clearBullets) = 0;
    /// @brief 機体の乱数を1つ進めて返す。
    virtual uint32_t NextRandom() = 0;
    /// @brief 機体専用スキルの段（0 は持っていない）。
    virtual int SkillTier(survivor::HeroSkill skill) const = 0;
    /// @brief 主武器を撃つ操作をしているか（自動で撃つなら いつも）。
    virtual bool PrimaryHeld() const = 0;
    /// @brief 機体の色（斬撃・ドローンなど、機体の技の色）と、斬撃の塗り方。
    virtual myEngine::Vector4 HeroColor() const = 0;
    virtual survivor::SlashFill HeroSlashFill() const = 0;
    /// @brief 出ている機体のドローンの位置（主武器と必殺技の分）。
    virtual std::vector<myEngine::Vector3> Companions() const = 0;

    // 副武器だけが使う物。
    /// @brief 副武器の数値（設定の subWeapons）。F2 で変わるので、控えずに毎回ここから読む。
    virtual const survivor::SubWeaponConfig& SubNumbers() const = 0;
    /// @brief DamageUnit と ShotPower の、副武器の威力の倍率込みの物。
    virtual float SubDamageUnit(float scale) const = 0;
    virtual float SubShotPower() const = 0;
    /// @brief 衛星の回る角度。地雷の覚醒の爆発の向きと、反応装甲の六角の向きにも使う。
    virtual float SpinAngle() const = 0;
    virtual void SetSpinAngle(float angle) = 0;

protected:
    ~HeroHost() = default;
};

/// @brief 機体の部品を描くときに使う物。
struct HeroPartDraw {
    myEngine::NeonGridRenderer& renderer;
    const tubefx::Look& look;
    /// @brief 管の線で描くか（計画書 p10 の16章の M3）。真なら太さをそろえた1本の線にし、中の白い輪は描かない。
    bool tubes;
    myEngine::Vector3 cameraForward;
    /// @brief 自機の位置。
    myEngine::Vector3 self;

    static constexpr float kTwoPi = 6.2831853f;
    /// @brief 線を床より少し手前に出す量（床の格子に埋もれないように）。
    static constexpr float kFloorOffset = -0.3f;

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

    /// @brief 自機のまわりに、残りの時間（left は 0〜1）の分だけの弧を描く（計画書 p12 の U2）。
    /// 真上を始まりに、減るほど先の端から欠けていく。空いた所は薄い輪で残す（全体の長さが分かるように）。
    void RemainingArc(float left, const myEngine::Vector4& color) const
    {
        constexpr float kRadius = 2.6f;
        constexpr int kSides = 48;
        constexpr float kTop = 1.5707964f;
        Circle(self, kRadius, 0.1f, {color.x, color.y, color.z, 0.18f}, 0.0f, 40);
        left = (std::clamp)(left, 0.0f, 1.0f);
        const int lit = static_cast<int>(std::ceil(static_cast<float>(kSides) * left));
        for (int n = 0; n < lit; ++n) {
            const float a = kTop + kTwoPi * static_cast<float>(n) / kSides;
            const float b = kTop + kTwoPi * (std::min)(static_cast<float>(n + 1), static_cast<float>(kSides) * left) / kSides;
            const myEngine::Vector3 from = self + myEngine::Vector3{std::cos(a) * kRadius, std::sin(a) * kRadius, kFloorOffset};
            const myEngine::Vector3 to = self + myEngine::Vector3{std::cos(b) * kRadius, std::sin(b) * kRadius, kFloorOffset};
            if (tubes) {
                renderer.QueueContourLine(from, to, (0.05f + 0.016f) * look.effectLine, tubefx::Color(look, tubefx::Steady(color), 0.6f), cameraForward,
                                          tubefx::Style(look));
            } else {
                renderer.QueueLine(from, to, 0.16f, color);
            }
        }
    }
};

/// @brief 敵の線を描き終えた後に、その上へ描くときに使う物。線と塗りを重ねる順に、積んでは描く。
struct HeroFrontDraw : HeroPartDraw {
    const myEngine::Matrix4x4& viewProjection;
    bool noDepth;
    /// @brief まだ描いていない頂点の始まり。
    mutable uint32_t start;

    /// @brief 積んだ物を、光として足して描く。
    void Lines() const
    {
        renderer.DrawRange(start, renderer.GetVertexCount() - start, viewProjection, noDepth);
        start = renderer.GetVertexCount();
    }
    /// @brief 積んだ物を、塗りとして重ねて描く（黒で下を隠せる）。
    void Solid() const
    {
        renderer.DrawRangeSolid(start, renderer.GetVertexCount() - start, viewProjection);
        start = renderer.GetVertexCount();
    }
};

/// @brief 2点の床の上の距離（高さを見ない）。
inline float Planar(const myEngine::Vector3& a, const myEngine::Vector3& b)
{
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}

/// @brief 威力を敵に与える整数にする（0 にはしない）。
inline uint32_t DamageAmount(float damage)
{
    return static_cast<uint32_t>((std::max)(1.0f, std::round(damage)));
}
} // namespace gameplay
