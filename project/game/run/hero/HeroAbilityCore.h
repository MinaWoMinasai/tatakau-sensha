#pragma once
#include "Struct.h"
#include "game/run/SurvivorHeroSkills.h"
#include "game/run/SurvivorHeroes.h"
#include "game/run/SurvivorShop.h"
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/SurvivorSubWeapons.h"
#include "game/run/hero/HeroHost.h"
#include "game/run/hero/abilities/AbilityBehavior.h"
#include "game/run/hero/subweapons/SubWeaponBehavior.h"
#include "game/run/hero/traits/TraitBehavior.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

class Collider;

namespace myEngine {
class NeonGridRenderer;
}

namespace gameplay {
struct GameWorld;

/// @brief 機体（ヒーロー）の技を動かす土台（計画書 p5 の H1）。技を使う・進める・敵に当てる・見た目を積む・バリアとスタミナを持つ。
/// @note 育つ戦車の試作（SurvivorRunController）がこれを受け継いで使う。ランでも同じ処理を使えるよう、モードごとに違う所
/// （機体で遊んでいるか・ボスを狙ってよいか・時計・バリアの設定・ショップの強化の段とパーク）は仮想関数で受ける。
/// 機体を選ぶ・入力を読む・記録を書き出すのは、受け継いだ側が行う。実装は HeroAbilityCore.cpp（技）。
class HeroAbilityCore : protected HeroHost {
public:
    explicit HeroAbilityCore(GameWorld& world) : abilities_(ability::CreateAll()), traits_(trait::CreateAll()), subWeapons_(subweapon::CreateAll()), heroWorld_(world) {}

    virtual ~HeroAbilityCore() = default;
    HeroAbilityCore(const HeroAbilityCore&) = delete;
    HeroAbilityCore& operator=(const HeroAbilityCore&) = delete;

protected:
    // モードごとに違う所。
    /// @brief 機体で遊んでいるか。偽なら技の処理（Q のゲージ・パーク・見た目）は動かさない。
    virtual bool HeroActive() const = 0;
    /// @brief 技がボス（world の enemy_）を狙ってよいか（試作では宿敵がいるか、ランではボス戦中か）。
    virtual bool HeroBossTargetActive() const = 0;
    /// @brief 記録に使う時計（秒）。Q のゲージが初めて満タンになった時刻に使う。
    virtual float HeroClock() const = 0;

    /// @brief ショップの技の強化の段（0 主武器、1 Q。SurvivorShop.h の kUpgradeTargets）。強化の無いモードでは0。
    virtual int UpgradeTier(int target) const
    {
        (void)target;
        return 0;
    }

    /// @brief stat を変えるパークを持っているか。パークの無いモードでは偽。
    virtual bool HasPerkStat(survivor::PerkStat stat) const
    {
        (void)stat;
        return false;
    }

    /// @brief 持っているパークの、stat の効き目の合計（1段ぶんの強さ×段）。無ければ0。
    virtual float PerkSum(survivor::PerkStat stat) const
    {
        (void)stat;
        return 0.0f;
    }
    /// @brief 割合で増える値の倍率（1 + 合計）。
    float PerkScale(survivor::PerkStat stat) const
    {
        return 1.0f + PerkSum(stat);
    }
    /// @brief 機体専用スキルの段（0〜3。計画書 p8 の F2）。スキルの無いモードでは0。
    virtual int HeroSkillTier(survivor::HeroSkill skill) const
    {
        (void)skill;
        return 0;
    }
    /// @brief 機体の技・主武器・副武器の威力に掛ける倍率（試作のレベルアップの埋め草「威力」。計画書 p8 の F1）。
    virtual float HeroPowerScale() const
    {
        return 1.0f;
    }
    /// @brief 副武器だけの威力の倍率（計画書 p11 の B2b）。
    virtual float SubWeaponPower() const
    {
        return 1.0f;
    }
    /// @brief 副武器の威力の倍率（HeroPowerScale も含む）。
    float SubPowerScale() const
    {
        return HeroPowerScale() * SubWeaponPower();
    }
    /// @brief 大きな弾頭（計画書 p8 の F4）の、弾・爆発・炎・衝撃の輪の大きさの倍率。
    float HeroAreaScale() const
    {
        return PerkScale(survivor::PerkStat::Area);
    }
    /// @brief 予備の動力で立ち直った知らせを出す。既定は文字のお知らせ（無限の場では自機の上の数字。計画書 p9 の H3）。
    virtual void ShowHeroRevived();
    /// @brief 自機の移動の速さの土台の倍率（技・パークの倍率はこれに掛ける）。試作では1、ランでは調整ファイルの heroMoveScale。
    virtual float HeroBaseMoveScale() const
    {
        return 1.0f;
    }

    /// @brief 出撃する機体の定義（HeroActive のときだけ呼ぶ）。試作ではショップの技の強化とパークを効かせた後の値。
    const survivor::HeroDefinition& Hero() const
    {
        return heroDef_;
    }

    /// @brief 出撃する機体の定義を入れ替える。機体を選んだときと、強化・パークを効かせ直したときに呼ぶ。
    void SetHero(const survivor::HeroDefinition& hero)
    {
        heroDef_ = hero;
    }
    /// @brief 斬撃の塗り方だけを変える（見た目の見比べに使う）。
    void SetHeroSlashFill(survivor::SlashFill fill)
    {
        heroDef_.look.slashFill = fill;
    }

    /// @brief Q（必殺技）の技。
    const survivor::AbilityDefinition& Ultimate() const
    {
        return Hero().ultimate;
    }

    /// @brief Q のゲージ・弾幕・副武器などを、区画の始め（ステージの始め）の状態にする。
    void ResetHeroState();
    /// @brief 効いている時間を進め、移動の速さと表示を渡す。dt は区画の時間。
    void UpdateHeroAbilities(float dt);
    /// @brief Q を使う。空き・ゲージが足りないなら何もしない。使えたら真。
    bool UseUltimate();
    /// @brief 与えたダメージ（と回復した量）で Q のゲージを溜める。
    void AddUltimateCharge(float amount);
    /// @brief 画面の下の一行（Q のゲージ）。
    std::string DescribeHeroAbilities() const;
    /// @brief Q のゲージ（0〜Hero().ultimateCharge）。
    float GetUltimateCharge() const
    {
        return ultimateCharge_;
    }
    /// @brief Q のゲージが満タンか。
    bool IsUltimateFull() const
    {
        return ultimateCharge_ >= Hero().ultimateCharge;
    }
    /// @brief Q のゲージを、満タンに対する割合（0〜1）で決める。満タンになった回数と時刻には数えない。
    void SetUltimateRatio(float ratio)
    {
        ultimateCharge_ = Hero().ultimateCharge * (std::clamp)(ratio, 0.0f, 1.0f);
    }
    /// @brief Q を使った回数・満タンになった回数・初めて満タンになった時計の秒（まだなら負）。音・自動確認・記録に使う。
    int GetUltimateUses() const
    {
        return ultimateUses_;
    }
    int GetUltimateFills() const
    {
        return ultimateFills_;
    }
    float GetUltimateFullAt() const
    {
        return ultimateFullAt_;
    }
    /// @brief 技・衝撃波・副武器の見た目を積む。
    void QueueHeroVisuals(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraForward) const;
    /// @brief 敵の線の上に重ねる見た目（斬撃など）を、今の描画先へ直接描く。
    void DrawHeroFront(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraForward, const myEngine::Matrix4x4& viewProjection,
                       bool noDepth) const;

    /// @brief 主武器が技の部品か。真なら主武器の武器の弾は撃たない。
    bool HeroPrimaryLocked() const
    {
        return HeroActive() && Hero().primaryAbility.kind != survivor::AbilityKind::None;
    }

    /// @brief 機体に付いている技（主武器の部品と Q）。
    ability::AbilityBehavior& PrimaryBehavior() const
    {
        return *abilities_[static_cast<size_t>(Hero().primaryAbility.kind)];
    }
    ability::AbilityBehavior& UltimateBehavior() const
    {
        return *abilities_[static_cast<size_t>(Ultimate().kind)];
    }
    /// @brief 機体に付いている固有の働き。
    trait::TraitBehavior& Trait() const
    {
        return *traits_[static_cast<size_t>(Hero().trait.kind)];
    }
    /// @brief 技と固有の働きの記録（自動確認）を `,"名前":値` の形で書き足す。
    void AppendAbilityRecords(std::ostream& out) const;

public:
    /// @brief 機体の遊び方で、自機が敵を倒した。
    void OnHeroKill();

protected:
    /// @brief Q（アルティメット）が効いている間か。間は Q のゲージを溜めない。
    bool UltimateActive() const
    {
        return UltimateBehavior().SecondsLeft() > 0.0f;
    }

    /// @brief 主砲1発の威力に倍率を掛けた、機体の技の威力（毎秒の威力にも使う）。
    float HeroDamageUnit(float scale) const;
    /// @brief 機体の技で、敵（ExpEnemy かボス）に直接ダメージを与える。与えた量を返す（倒れていれば0）。
    uint32_t DealHeroDamage(Collider* target, bool rival, uint32_t amount, const myEngine::Vector3& from);
    /// @brief origin のまわり半径 radius の敵を strength の強さで押し返し、damage を与える。clearBullets なら敵の弾も消す。押し返した数を返す。
    /// 予備の動力で立ち直ったときに使う。
    int TriggerShockwave(const myEngine::Vector3& origin, float radius, float damage, float strength, bool clearBullets);
    /// @brief 衝撃波で与えた量（記録）。
    uint64_t GetShockwaveDamage() const
    {
        return shockwaveDamage_;
    }
    /// @brief 主武器を撃つ操作をしているかを入れる（受け継いだ側が入力を読む）。次の更新までの間だけ効く。
    void SetPrimaryHeld(bool held)
    {
        primaryHeld_ = held;
    }

    // 副武器（計画書 p7 の E4。p15 の S1 で1種1ファイルに分けた：subweapons/）。HeroSubWeapons.cpp。段が0の副武器は動かない（ランでは全部0のまま）。
    /// @brief 持っている副武器を動かす。UpdateHeroAbilities から呼ぶ。dt は区画の時間。
    void UpdateSubWeapons(float dt);
    /// @brief 共通パーク（計画書 p8 の F4）：会心・大きさを自機へ渡し、反応装甲を構え直し、予備の動力を持たせる。
    void UpdateHeroPerks(float dt);
    /// @brief 副武器と反応装甲の見た目を積む。QueueHeroVisuals から呼ぶ。
    void QueueSubWeapons(const HeroPartDraw& draw) const;
    /// @brief 副武器を区画の始めの状態にする。ResetHeroState から呼ぶ。
    void ResetSubWeapons();
    /// @brief 副武器の記録（自動確認）を `,"名前":値` の形で書き足す。
    void AppendSubWeaponRecords(std::ostream& out) const;
    int SubWeaponTier(survivor::SubWeapon weapon) const
    {
        return subWeaponTiers_[static_cast<size_t>(weapon)];
    }
    /// @brief 副武器の段の表（列挙の順）。読むだけ。
    const std::array<int, survivor::kSubWeaponCount>& GetSubWeaponTiers() const
    {
        return subWeaponTiers_;
    }
    /// @brief 副武器の段を決める。0〜kMaxSubWeaponTier に収める。index は列挙の番号。
    void SetSubWeaponTier(size_t index, int tier)
    {
        subWeaponTiers_[index] = (std::clamp)(tier, 0, survivor::kMaxSubWeaponTier);
    }
    /// @brief 副武器の段を、全部同じにする。
    void SetAllSubWeaponTiers(int tier)
    {
        subWeaponTiers_.fill((std::clamp)(tier, 0, survivor::kMaxSubWeaponTier));
    }
    /// @brief 持っている（段が1以上の）副武器の数。
    int CountOwnedSubWeapons() const
    {
        return static_cast<int>(std::count_if(subWeaponTiers_.begin(), subWeaponTiers_.end(), [](int tier) { return tier > 0; }));
    }

    // 技と副武器に渡す、機体の側の働き（HeroHost）。
    GameWorld& HostWorld() const override { return heroWorld_; }
    bool BossTarget() const override { return HeroBossTargetActive(); }
    float DamageUnit(float scale) const override { return HeroDamageUnit(scale); }
    float ShotPower() const override { return HeroPowerScale(); }
    float AreaScale() const override { return HeroAreaScale(); }
    uint32_t DealDamage(Collider* target, bool rival, uint32_t amount, const myEngine::Vector3& from) override
    {
        return DealHeroDamage(target, rival, amount, from);
    }
    void Shockwave(const myEngine::Vector3& origin, float radius, float damage, float strength, bool clearBullets) override
    {
        TriggerShockwave(origin, radius, damage, strength, clearBullets);
    }
    uint32_t NextRandom() override;
    int SkillTier(survivor::HeroSkill skill) const override { return HeroSkillTier(skill); }
    bool PrimaryHeld() const override { return primaryHeld_; }
    myEngine::Vector4 HeroColor() const override;
    survivor::SlashFill HeroSlashFill() const override { return Hero().look.slashFill; }
    std::vector<myEngine::Vector3> Companions() const override;
    float SubDamageUnit(float scale) const override { return HeroDamageUnit(scale * SubWeaponPower()); }
    float SubShotPower() const override { return SubPowerScale(); }
    float SpinAngle() const override { return orbitAngle_; }
    void SetSpinAngle(float angle) override { orbitAngle_ = angle; }

private:
    survivor::HeroDefinition heroDef_{};

    // Q のゲージ・使った回数・初めて満タンになった時計の秒・満タンになった回数・満タンの間の脈の時間。
    float ultimateCharge_ = 0.0f;
    int ultimateUses_ = 0;
    float ultimateFullAt_ = -1.0f;
    int ultimateFills_ = 0;
    float ultimatePulse_ = 0.0f;

    // 技と固有の働き：種類の順に1つずつ。動かすのは、機体に付いている技2つと、固有の働き1つだけ。
    ability::AbilityList abilities_;
    trait::TraitList traits_;
    bool primaryHeld_ = false;

    // 衝撃波の見た目：中心・半径・経った秒。与えた量（記録）。
    myEngine::Vector3 shockCenter_{};
    float shockRadius_ = 0.0f;
    float shockAge_ = 10.0f;
    uint64_t shockwaveDamage_ = 0;

    // 副武器の段と働きを、列挙の順に1つずつ。
    std::array<int, survivor::kSubWeaponCount> subWeaponTiers_{};
    std::array<std::unique_ptr<subweapon::SubWeaponBehavior>, survivor::kSubWeaponCount> subWeapons_;
    // 衛星の回った角度。地雷の覚醒の爆発の向きと、反応装甲の六角の向きにも使う。
    float orbitAngle_ = 0.0f;
    // ばらけ方などの乱数（xorshift で十分）。技と副武器で同じ並びを使う。
    uint32_t random_ = 0x9E3779B9u;

    // 共通パーク（F4）：反応装甲を構え直すまでの秒・防いだ数（光らせる）・光る残り秒、予備の動力を渡したか。
    float guardTimer_ = 0.0f;
    uint32_t guardSeen_ = 0;
    float guardFlash_ = 0.0f;
    bool reviveGranted_ = false;

    /// @brief 同じプレイの共有状態（自機・敵・弾・画面の表示）。受け継いだ側の world_ と同じもの。
    GameWorld& heroWorld_;
};
} // namespace gameplay
