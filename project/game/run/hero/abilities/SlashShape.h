#pragma once
#include "game/run/SurvivorHeroes.h"
#include "game/run/hero/abilities/AbilityCommon.h"

// 斬撃の形（三日月）と当たり。三日月斬りと大回転斬りで使う（計画書 p16 の A1）。
// 先端が先に走り、後ろの端が追いかけて消える。真ん中が太く、両端は細い。
namespace gameplay::ability {

/// @brief 1振り。角度はラジアン、距離はワールド単位。
struct Slash {
    /// @brief 中心（自機に付いて動く物は、毎回入れ直す）。
    myEngine::Vector3 center{};
    /// @brief 真ん中の向きと、片側の広がり。
    float angle = 0.0f;
    float half = 1.0f;
    float reach = 5.0f;
    /// @brief 振る向き（+1 で左回り、-1 で右回り）。
    float turn = 1.0f;
    float age = 0.0f;
    float life = 0.18f;
    /// @brief 飛ぶ斬撃の速さ（0 なら自機に付いて動く）。
    myEngine::Vector3 velocity{};
    float damage = 1.0f;
    float push = 0.0f;
    /// @brief 敵の弾を斬って消すか。
    bool cutsBullets = false;
    /// @brief もう当てた相手（1振りで1回だけ当てる）。
    std::vector<const void*> hit;

    bool IsFlying() const
    {
        return velocity.x != 0.0f || velocity.y != 0.0f;
    }
    float Progress() const
    {
        return (std::clamp)(age / (std::max)(0.001f, life), 0.0f, 1.0f);
    }
    /// @brief 先端の位置（0〜1）。始めの半分で走りきる。
    float Lead() const
    {
        if (IsFlying()) {
            return 1.0f;
        }
        const float t = 1.0f - (std::min)(1.0f, Progress() / 0.5f);
        return 1.0f - t * t * t;
    }
    /// @brief 後ろの端の位置（0〜1）。遅れて追いかけ、終わりに先端へ着く。
    float Tail() const
    {
        if (IsFlying()) {
            return 0.0f;
        }
        const float t = (std::clamp)((Progress() - 0.25f) / 0.75f, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }
    float AngleAt(float along) const
    {
        return angle + turn * half * (2.0f * along - 1.0f);
    }
};

/// @brief 先端が通った所にいる、まだ当てていない敵を削って押す。与えた量を返す。当てた数を hits に足す。
uint64_t HitSlash(HeroHost& host, Slash& slash, int& hits);
/// @brief 通った所の敵の弾を消す。消した数を返す。
int CutBullets(const HeroHost& host, const Slash& slash);
/// @brief 斬撃を、敵の線の上に描く。fill は中の塗り方。
void DrawSlash(const Slash& slash, const myEngine::Vector4& color, survivor::SlashFill fill, const HeroFrontDraw& draw);

} // namespace gameplay::ability
