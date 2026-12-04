#pragma once
#include "Struct.h"
#include "game/run/SurvivorHeroSkills.h"
#include "game/run/SurvivorHeroes.h"
#include "game/run/SurvivorShop.h"
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/SurvivorSubWeapons.h"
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
/// @note 育つ戦車の試作（SurvivorRunController）がこれを受け継いで使う。遠征でも同じ処理を使えるよう、モードごとに違う所
/// （機体で遊んでいるか・ボスを狙ってよいか・時計・バリアの設定・ショップの強化の段とパーク）は仮想関数で受ける。
/// 機体を選ぶ・入力を読む・記録を書き出すのは、受け継いだ側が行う。実装は HeroAbilityCore.cpp（技）と HeroBarrier.cpp（バリア）。
class HeroAbilityCore {
public:
    explicit HeroAbilityCore(GameWorld& world) : heroWorld_(world) {}

    virtual ~HeroAbilityCore() = default;
    HeroAbilityCore(const HeroAbilityCore&) = delete;
    HeroAbilityCore& operator=(const HeroAbilityCore&) = delete;

protected:
    // モードごとに違う所。
    /// @brief 機体で遊んでいるか。偽なら技の処理（Q のゲージ・パーク・見た目）は動かさない。
    virtual bool HeroActive() const = 0;
    /// @brief 技がボス（world の enemy_）を狙ってよいか（試作では宿敵がいるか、遠征ではボス戦中か）。
    virtual bool HeroBossTargetActive() const = 0;
    /// @brief 記録に使う時計（秒）。Q のゲージが初めて満タンになった時刻に使う。
    virtual float HeroClock() const = 0;
    /// @brief 右クリックのバリアとスタミナの設定。
    virtual const survivor::SpawnConfig::BarrierConfig& HeroBarrierSettings() const = 0;

    /// @brief ショップの技の強化の段（0 主武器、1 Q。SurvivorShop.h の kUpgradeTargets）。強化の無いモードでは0。
    virtual int UpgradeTier(int target) const
    {
        (void)target;
        return 0;
    }

    /// @brief ショップのパークを持っているか。パークの無いモードでは偽。
    virtual bool HasPerk(survivor::PerkId perk) const
    {
        (void)perk;
        return false;
    }

    /// @brief パークの強さ。
    virtual float PerkValue(survivor::PerkId perk) const
    {
        (void)perk;
        return 0.0f;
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
        return 1.0f + (HasPerk(survivor::PerkId::Area) ? PerkValue(survivor::PerkId::Area) : 0.0f);
    }
    /// @brief 予備の動力で立ち直った知らせを出す。既定は文字のお知らせ（無限の場では自機の上の数字。計画書 p9 の H3）。
    virtual void ShowHeroRevived();
    /// @brief 自機の移動の速さの土台の倍率（技・パークの倍率はこれに掛ける）。試作では1、遠征では調整ファイルの heroMoveScale。
    virtual float HeroBaseMoveScale() const
    {
        return 1.0f;
    }

    /// @brief 出撃する機体の定義（HeroActive のときだけ呼ぶ）。試作ではショップの技の強化とパークを効かせた後の値。
    const survivor::HeroDefinition& Hero() const
    {
        return heroDef_;
    }

    survivor::HeroDefinition heroDef_{};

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
    /// @brief Q を使った回数（自動確認と記録）。
    int ultimateUses_ = 0;
    // Q のゲージ（0〜Hero().ultimateCharge）・初めて満タンになった時計の秒・満タンになった回数・満タンの間の脈の時間。
    float ultimateCharge_ = 0.0f;
    float ultimateFullAt_ = -1.0f;
    int ultimateFills_ = 0;
    float ultimatePulse_ = 0.0f;
    /// @brief 弾幕の間の自機のまわりの輪と、副武器を積む。
    void QueueHeroVisuals(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraForward) const;
    /// @brief 弾幕：狙う範囲の中の近い敵を順に選んで、決まった間隔で撃つ。dt は区画の時間。
    void UpdateBarrage(float dt, const survivor::AbilityDefinition& ability);
    // 弾幕：残りの秒・次の発射までの秒・狙う順番・撃った数と秒（記録）。
    float barrageTimer_ = 0.0f;
    float barrageShotTimer_ = 0.0f;
    size_t barrageTarget_ = 0;
    int barrageShots_ = 0;
    float barrageSeconds_ = 0.0f;

    /// @brief 主武器が技の部品（拡散連射）か。真なら主武器の武器の弾は撃たない。
    bool HeroPrimaryLocked() const
    {
        return HeroActive() && Hero().primaryAbility.kind != survivor::AbilityKind::None;
    }

    // 拡散連射（主武器。計画書 p7 の E5）：押している間（自動で撃つなら いつも）、決まった数を撃ってから待つ。
    void UpdateBurstGun(float dt, const survivor::AbilityDefinition& ability);
    // 今の連射の残りの発数・次の弾までの秒・撃ち終えてからの残りの待ち時間・ばらけ方の乱数・撃った数（自動確認）。
    int burstShotsLeft_ = 0;
    float burstShotTimer_ = 0.0f;
    float burstCooldown_ = 0.0f;
    uint32_t burstRandom_ = 0x9E3779B9u;
    int burstShots_ = 0;
    int burstVolleys_ = 0;
    // 専用スキル（計画書 p8 の F2）：狙いすます（落ち着いている秒）と戦場の勘（重なり・残り秒）。
    myEngine::Vector3 skillLastPosition_{};
    bool skillHasLastPosition_ = false;
    float steadyTimer_ = 0.0f;
    int battleStacks_ = 0;
    float battleTimer_ = 0.0f;
    // 自動確認の記録：狙いすますが効いた弾・戦場の勘の一番多い重なり・連射の弾の一番多い数。
    int steadyShots_ = 0;
    int battleStacksMax_ = 0;
    int burstShotsPerVolleyMax_ = 0;

public:
    /// @brief 機体の遊び方で、自機が敵を倒した（戦場の勘が重なる）。
    void OnHeroKill();

protected:

    /// @brief Q（アルティメット）が効いている間か。間は Q のゲージを溜めない。
    bool UltimateActive() const
    {
        return barrageTimer_ > 0.0f;
    }

    /// @brief 主砲1発の威力に倍率を掛けた、機体の技の威力（毎秒の威力にも使う）。
    float HeroDamageUnit(float scale) const;
    /// @brief 機体の技で、敵（ExpEnemy かボス）に直接ダメージを与える。与えた量を返す（倒れていれば0）。
    uint32_t DealHeroDamage(Collider* target, bool rival, uint32_t amount, const myEngine::Vector3& from);
    /// @brief origin のまわり半径 radius の敵を strength の強さで押し返し、damage を与える。clearBullets なら敵の弾も消す。押し返した数を返す。
    /// 予備の動力で立ち直ったときに使う。
    int TriggerShockwave(const myEngine::Vector3& origin, float radius, float damage, float strength, bool clearBullets);
    // 衝撃波の見た目：中心・半径・経った秒。与えた量（記録）。
    myEngine::Vector3 shockCenter_{};
    float shockRadius_ = 0.0f;
    float shockAge_ = 10.0f;
    uint64_t shockwaveDamage_ = 0;
    // 左クリックを押しているか（押している間の技。受け継いだ側が入力を読んで入れる）。
    bool primaryHeld_ = false;

    // 副武器（計画書 p7 の E4）。HeroSubWeapons.cpp。段が0の副武器は動かない（遠征では全部0のまま）。
    /// @brief 持っている副武器を動かす。UpdateHeroAbilities から呼ぶ。dt は区画の時間。
    void UpdateSubWeapons(float dt);
    /// @brief 迫撃砲・随伴機・火炎放射・衝撃の輪（計画書 p8 の F3）。UpdateSubWeapons から呼ぶ。
    void UpdateNewSubWeapons(float dt);
    /// @brief 共通パーク（計画書 p8 の F4）：会心・大きさを自機へ渡し、反応装甲を構え直し、予備の動力を持たせる。
    void UpdateHeroPerks(float dt);
    /// @brief 衛星の球と置いた地雷を積む。QueueHeroVisuals から呼ぶ。
    void QueueSubWeapons(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraForward) const;
    /// @brief 衛星の球の位置（段で数と輪の半径が変わる）。
    size_t OrbitPositions(std::array<myEngine::Vector3, 4>& out) const;
    int SubWeaponTier(survivor::SubWeapon weapon) const
    {
        return subWeaponTiers_[static_cast<size_t>(weapon)];
    }
    std::array<int, survivor::kSubWeaponCount> subWeaponTiers_{};
    // 衛星：回った角度・次に当てるまでの秒。見張りの砲：次に撃つまでの秒。地雷：次に置くまでの秒と、置いた地雷（位置と経った秒）。
    float orbitAngle_ = 0.0f;
    float orbitTick_ = 0.0f;
    float turretTimer_ = 0.0f;
    float mineTimer_ = 0.0f;
    struct SubMine {
        myEngine::Vector3 position{};
        float age = 0.0f;
    };
    std::vector<SubMine> mines_;
    // 迫撃砲（計画書 p8 の F3）：次に撃つまでの秒と、落ちてくる砲弾（落ちる所・落ちるまでの秒）。
    float mortarTimer_ = 0.0f;
    struct MortarShell {
        myEngine::Vector3 position{};
        float timer = 0.0f;
        float radius = 0.0f;
        float damage = 0.0f;
    };
    std::vector<MortarShell> mortarShells_;
    // 随伴機：位置（自機を追う）・回る角度・次に撃つまでの秒。
    std::array<myEngine::Vector3, 3> dronePositions_{};
    bool dronesPlaced_ = false;
    float droneAngle_ = 0.0f;
    float droneTimer_ = 0.0f;
    // 火炎放射：出している残り秒・次に出すまでの秒・次に当てるまでの秒・出している向きと経った秒（見た目）。
    float flameTimer_ = 0.0f;
    float flameWait_ = 0.0f;
    float flameTick_ = 0.0f;
    float flameAge_ = 0.0f;
    myEngine::Vector3 flameDirection_{1.0f, 0.0f, 0.0f};
    // 衝撃の輪：次に出すまでの秒。
    float pulseTimer_ = 0.0f;
    // 共通パーク（F4）：反応装甲を構え直すまでの秒・防いだ数（光らせる）・光る残り秒、予備の動力を渡したか。
    float guardTimer_ = 0.0f;
    uint32_t guardSeen_ = 0;
    float guardFlash_ = 0.0f;
    bool reviveGranted_ = false;
    // 副武器の記録（自動確認）：衛星で与えた量と消した弾、砲の発射数、地雷の爆発数。
    uint64_t orbitDamage_ = 0;
    int orbitBulletsCleared_ = 0;
    int turretShots_ = 0;
    int mineBlasts_ = 0;
    int mortarBlasts_ = 0;
    int droneShots_ = 0;
    uint64_t flameDamage_ = 0;
    int pulses_ = 0;

    // バリアとスタミナ（計画書 p3 の X3）。HeroBarrier.cpp。武器の枠の遊び方（機体なし）でも使う。
    /// @brief スタミナを増減し、wanted で張っている間は敵の弾と敵を止める。dt は区画の時間。
    void UpdateBarrier(float dt, bool wanted);
    /// @brief 位置が（margin の分だけ広げた）扇の中か。
    bool IsInsideBarrier(const myEngine::Vector3& position, float margin) const;
    /// @brief 張っている間、サッカーボールの網目の扇を積む。
    void QueueBarrier(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraForward) const;
    /// @brief 網目の線の数（自動確認）。
    size_t BarrierNetSegmentCount() const;
    float barrierStamina_ = 0.0f;
    float barrierRegenWait_ = 0.0f;
    float barrierExhausted_ = 0.0f;
    float barrierFlash_ = 0.0f;
    float barrierAge_ = 0.0f;
    bool barrierOn_ = false;
    bool barrierAwaitRelease_ = false;
    // 張った秒・止めた弾・押し返した回数・尽きた回数（自動確認と記録）。
    float barrierSeconds_ = 0.0f;
    int barrierBlocked_ = 0;
    int barrierPushes_ = 0;
    int barrierBreaks_ = 0;

    /// @brief 同じプレイの共有状態（自機・敵・弾・画面の表示）。受け継いだ側の world_ と同じもの。
    GameWorld& heroWorld_;
};
} // namespace gameplay
