#pragma once
#include "AttackController.h"
#include "Calculation.h"
#include "game/player/PlayerDerivedStats.h"
#include "game/player/TankRunModifiers.h"
#include "game/player/TankSpecialCombat.h"
#include "game/player/combat/MainGunConfig.h"
#include "game/player/combat/PlayerHeat.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

/// @brief 自機の射撃。主砲・ため撃ち・技の弾と、それに使う熱・弾・待ち時間・会心を持つ。
/// @note 自機の位置や性能は、呼ぶたびに Carrier で受け取る（自機の中身には触らない）。撃った反動は、速度に足す量として返す。
class PlayerWeapons {
public:
    /// @brief 特殊攻撃で発生するイベントの種類。
    enum class SpecialEventKind {
        RailShot,
        Parry,
        LinkHit
    };

    /// @brief 特殊戦闘の発動結果をシーン側へ渡す。
    /// @note strengthの意味はkindによる。RailShotは蓄積秒数。
    struct SpecialCombatEvent {
        SpecialEventKind kind = SpecialEventKind::RailShot;
        myEngine::Vector3 origin{}, direction{1, 0, 0};
        float strength = 1;
    };

    /// @brief 特殊戦闘の発動・命中の累積件数を保持する。
    struct SpecialCombatStats {
        uint32_t railShots = 0;
    };

    /// @brief 育つ戦車の試作の形態の、撃ち方に関わる値。
    struct SurvivorFormTuning {
        /// @brief 主砲1発の熱の倍率。
        float heatScale = 1.0f;
        /// @brief 右クリックのため撃ち（MainGunConfig::railCharge の形態）の威力の強さ。
        float railPower = 1.0f;
        /// @brief ため撃ち1発の熱。熱 = railHeatBase + railHeatPerCharge × ためた秒数（最大1秒）。
        float railHeatBase = 10.0f;
        float railHeatPerCharge = 25.0f;
        /// @brief ため撃ちの弾の太さの倍率と、貫く数に足す数（光線砲）。
        float railWidthScale = 1.0f;
        int railExtraPierce = 0;
        /// @brief 主砲とため撃ちの弾と軌跡の色（A が0なら変えない）。
        myEngine::Vector4 bulletColor{0, 0, 0, 0};
    };

    /// @brief 機体の遊び方の共通パーク：会心の確率と倍率、技の弾と爆発の大きさの倍率。既定では何も変えない。
    struct SurvivorPerkEffects {
        float critChance = 0.0f;
        float critScale = 2.0f;
        float areaScale = 1.0f;
        /// @brief 受けるダメージの倍率（機体の固有の働き）。1回と1秒の上限で削った後に掛ける。
        float damageTakenScale = 1.0f;
    };

    /// @brief 機体の技の弾（ロケット・弾幕）。威力と弾速は今の主砲1発に対する倍率。
    struct SurvivorShot {
        myEngine::Vector3 direction{1.0f, 0.0f, 0.0f};
        float damageScale = 1.0f;
        float speedScale = 1.0f;
        /// @brief 弾の大きさと軌跡の太さの倍率（0.5〜2）。
        float size = 1.0f;
        /// @brief 当たった場所の爆発（半径0なら無し）と、当たった敵・まわりの敵への倍率。
        float blastRadius = 0.0f;
        float blastCenter = 1.0f;
        float blastSplash = 0.8f;
        int pierce = 0;
        /// @brief 敵の弾とぶつかったときの弾の耐久（0 なら今の主砲のまま）。大きいほど敵の弾を多く貫く。
        float bulletHp = 0.0f;
        /// @brief 当たった敵を燃やす毎秒の威力（主砲1発に対する倍率。0 なら燃やさない）と秒。
        float burnScale = 0.0f;
        float burnSeconds = 0.0f;
        /// @brief 弾と軌跡の色（A が0なら今の主砲の色）。
        myEngine::Vector4 color{0.0f, 0.0f, 0.0f, 0.0f};
        /// @brief 真なら、自機ではなく origin から撃つ（副武器の随伴機）。
        bool useOrigin = false;
        myEngine::Vector3 origin{};
    };

    /// @brief 育つ戦車の試作の主武器の形態による、撃ち方の変化。既定では何も変えない。
    struct SurvivorPartEffects {
        /// @brief 撃ち続けるほど連射が速くなる（機関砲の形態）。
        bool loaderRamp = false;
    };

    /// @brief 撃つときの、自機の今の状態。
    struct Carrier {
        myEngine::Vector3 position{};
        /// @brief 照準の向き。
        myEngine::Vector3 direction{};
        const TankPlayerStats& stats;
        const TankRunModifiers& modifiers;
    };

    /// @brief 押しているボタン（自動操作と自動で撃つ設定も含めて、自機が決める）。
    struct Trigger {
        bool fire = false;
        bool special = false;
    };

    /// @brief 発射先の弾の管理先を借りる。所有権は移らない。
    void SetBulletManager(BulletManager* bullets);

    /// @brief 待ち時間と熱を進め、押していれば主砲かため撃ちを撃つ。
    /// @return 反動で速度に足す量。
    myEngine::Vector3 Update(const Carrier& carrier, const Trigger& trigger, float deltaTime);
    /// @brief 機体の技の弾を1発撃つ（ロケット・弾幕）。熱は使わない。弾の管理先が無ければ偽。
    bool FireShot(const Carrier& carrier, const SurvivorShot& shot);
    /// @brief 登録した対象位置と誘導能力に従って、自機の弾の向きを変える。弾の移動は行わない。
    void SteerBullets(const TankRunModifiers& modifiers, bool jammed, float deltaTime);

    /// @brief 主砲を替える。熱と弾はそのまま、待ち時間・ため・砲身の反動は始めに戻す。
    void Equip(const MainGunConfig& gun, const SurvivorFormTuning& tuning);

    const MainGunConfig& GetMainGun() const
    {
        return mainGun_;
    }

    /// @brief 部屋を移るとき：ため・待ち時間・演出の待ち・誘導の対象を空にする（熱と弾は保つ）。
    void ResetForRoom();

    /// @brief ためている分を捨てる。
    void CancelRailCharge()
    {
        railCharge_.Reset();
    }

    bool IsRailHeld() const
    {
        return railCharge_.held;
    }

    /// @brief ためた秒数。押し続けていなければ0。
    float GetRailChargeSeconds() const
    {
        return railCharge_.held ? railCharge_.seconds : 0.0f;
    }

    /// @brief ためる演出を出す、先頭の砲身の先のワールド座標。
    myEngine::Vector3 GetRailChargeMuzzle(const myEngine::Vector3& position, const myEngine::Vector3& direction) const;

    /// @brief 熱の設定を入れて0に戻す。
    void ConfigureHeat(const PlayerHeat::Config& config)
    {
        heat_.Configure(config);
    }

    /// @brief 熱の設定だけを替える（今の熱は保つ）。
    void SetHeatConfig(const PlayerHeat::Config& config)
    {
        heat_.Reconfigure(config);
    }

    void RestoreHeat(const PlayerHeat::Snapshot& snapshot)
    {
        heat_.Restore(snapshot);
    }

    void AddHeat(float amount)
    {
        heat_.AddHeat(amount);
    }

    const PlayerHeat& GetHeat() const
    {
        return heat_;
    }

    /// @brief 撃てる残りの弾（負なら数えない）と、ため撃ち1発で使う数。
    void SetAmmo(int rounds, int railCost)
    {
        rounds_ = rounds;
        railCost_ = (std::max)(1, railCost);
    }

    int GetRounds() const
    {
        return rounds_;
    }

    /// @brief 主砲もため撃ちも撃てなくする。
    void SetFireLocked(bool locked)
    {
        fireLocked_ = locked;
    }

    void SetPartEffects(const SurvivorPartEffects& effects)
    {
        partEffects_ = effects;
    }

    void SetPerkEffects(const SurvivorPerkEffects& effects)
    {
        perkEffects_ = effects;
    }

    const SurvivorPerkEffects& GetPerkEffects() const
    {
        return perkEffects_;
    }

    /// @brief 会心を引く。出たら critScale を返して数え、出なければ1（確率が0なら乱数を引かない）。
    float RollCrit();

    uint32_t GetCrits() const
    {
        return crits_;
    }

    /// @brief 誘導に使う対象のワールド座標を、先頭48件までコピーする。
    void SetHomingTargets(const std::vector<myEngine::Vector3>& targets);

    /// @brief 砲身の反動と発光を、時間の分だけ戻す。
    void UpdateBarrelKicks(float deltaTime);
    /// @brief 砲身の後退（ワールド単位）。
    float GetBarrelRecoil(size_t barrel) const;
    /// @brief 発光の残り（0〜1）。
    float GetMuzzleFlashRatio(size_t barrel) const;

    std::vector<SpecialCombatEvent> ConsumeSpecialCombatEvents();

    const SpecialCombatStats& GetSpecialCombatStats() const
    {
        return specialStats_;
    }

    /// @brief 主攻撃を実行した累積回数。弾数ではない。
    uint32_t GetPrimaryAttackCount() const
    {
        return primaryAttackCount_;
    }

private:
    /// @brief 1本の砲身の、後退と発光の残り秒。
    struct BarrelKick {
        float recoil = 0.0f;
        float flashSeconds = 0.0f;
    };

    /// @brief 主砲を撃ち、次に撃てるまでの時間を付ける。待ち時間が残っているか、自機の弾が多すぎるなら撃たずに偽。
    bool FireMainGun(const Carrier& carrier, myEngine::Vector3& push);
    /// @brief ためた秒数 charge のレール弾を撃つ。power はため撃ちの威力の強さ。
    void FireRailShot(const Carrier& carrier, float charge, float power, myEngine::Vector3& push);
    /// @brief 発射条件へ、反射・耐久・貫通・弾の色を入れる。
    void ApplyProjectileRules(const TankRunModifiers& modifiers, AttackParam& param) const;
    /// @brief 発射間隔に掛ける倍率（撃ち続けるほど速くなる主砲）。
    float GetFireIntervalScale() const;

    /// @brief 今 cost 発ぶん撃てるか。
    bool HasAmmo(int cost) const
    {
        return !fireLocked_ && (rounds_ < 0 || rounds_ >= cost);
    }

    void KickBarrel(size_t barrel, float recoil);

    AttackController attackController_;
    BulletManager* bullets_ = nullptr;

    MainGunConfig mainGun_{};
    SurvivorFormTuning formTuning_{};
    SurvivorPartEffects partEffects_{};
    SurvivorPerkEffects perkEffects_{};
    std::vector<BarrelKick> barrelKicks_ = std::vector<BarrelKick>(mainGun_.barrels.size());
    int nextBarrel_ = 0; // 次に撃つ砲身の番号

    PlayerHeat heat_;
    float coolTime_ = 0.0f; // 次に撃てるまでの秒
    float loaderRamp_ = 0.0f;
    tankspecial::RailCharge railCharge_{};
    int rounds_ = -1;
    int railCost_ = 1;
    bool fireLocked_ = false;

    std::vector<myEngine::Vector3> homingTargets_;
    std::vector<SpecialCombatEvent> pendingSpecialEvents_;
    SpecialCombatStats specialStats_{};
    uint32_t primaryAttackCount_ = 0;
    uint32_t crits_ = 0;
};
