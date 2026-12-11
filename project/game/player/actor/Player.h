#pragma once
#include "game/weapon/CombatTypes.h"
#include "FixedTimestep.h"
#define NOMINMAX
#include <Windows.h>
#include <algorithm>
#include <array>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "Calculation.h"
#include "Collider.h"
#include "CollisionConfig.h"
#include "Object3d.h"
#include "Sprite.h"
#include "TextLabel.h"
#include "Easing.h"
#include "ParticleManager.h"
#include "game/ui/NeonProgressBar.h"
#include "game/ui/NeonSegmentedBar.h"
#include "game/ui/NeonTextEffect.h"
#include "game/player/TankRunModifiers.h"
#include "game/player/PlayerDerivedStats.h"
#include "game/player/combat/PlayerWeapons.h"
#include "game/player/TankSpecialCombat.h"
#include "game/run/TankEnemyCatalog.h"

class EnemyManager;
class Enemy;
class ExpEnemy;

class Stage;

namespace myEngine {
class ObjectPostEffect;
}

/// @brief 自機の移動・攻撃・装備と成長状態を管理する。主砲の砲塔と撃ち方は、ランの側が武器から作って渡す（EquipMainGun）。
class Player : public Collider {
public:
    /// @brief 当たり判定で使う種類。ColliderCastで使う。
    static constexpr ColliderKind kColliderKind = ColliderKind::Player;

    /// @brief 自機の画面状態と表示担当を生成する。
    Player();
    using BodyShape = TankBodyShape;

    /// @brief 自機の性能値と現在のスタミナを保持する。基礎値と補正後の実行値の両方に使う。
    /// @note reloadSpeedは発射間隔の60FPS相当の基準フレーム数。bulletSpeed・moveSpeedは基準1フレームの移動量。
    using PlayerStats = TankPlayerStats;

    /// @brief ゲームの性能調整用の数値をまとめる。実行中の状態とは分けて扱う。
    struct BalanceConfig {
        int maxHp = 10000;
        float reloadSpeed = 10.0f;
        float bulletDamage = 1.0f;
        float bulletSpeed = 0.3f;
        float moveSpeed = 0.2f;
        float staminaRecovery = 1.0f;
        float maxStamina = 3.0f;
        uint32_t bodyDamage = 3;
        float minReloadSpeed = 3.0f;
        bool healToFull = false;
    };

    /// @brief 地雷の配置位置と性能を戦闘側へ渡す。
    /// @note fuseTime・lifeTimeは秒。radiusはワールド座標の半径。
    struct MineDropEvent {
        myEngine::Vector3 position{};
        float radius = 3.2f;
        float fuseTime = 0.45f;
        float lifeTime = 5.0f;
        uint32_t damage = 1;
        myEngine::Vector4 color{1.0f, 0.25f, 0.95f, 1.0f};
    };

    /// @brief ダッシュ衝突の位置・方向と、ボス・強化攻撃の有無を演出へ渡す。
    struct DashImpactEvent {
        myEngine::Vector3 origin{}, direction{1.0f, 0.0f, 0.0f};
        bool boss = false;
        bool powered = false;
    };

    // 射撃の型は PlayerWeapons が持つ。
    using SpecialEventKind = PlayerWeapons::SpecialEventKind;
    using SpecialCombatEvent = PlayerWeapons::SpecialCombatEvent;
    using SpecialCombatStats = PlayerWeapons::SpecialCombatStats;
    using SurvivorFormTuning = PlayerWeapons::SurvivorFormTuning;
    using SurvivorPerkEffects = PlayerWeapons::SurvivorPerkEffects;
    using SurvivorShot = PlayerWeapons::SurvivorShot;
    using SurvivorPartEffects = PlayerWeapons::SurvivorPartEffects;

    /// @brief EMP妨害の残り時間を基準2.5秒で割った値を返す。
    /// @note 0～1への制限はなく、3秒の妨害を適用した直後は1.2になる。
    float GetEmpRatio() const
    {
        return empJammerTimer_ / kEmpJammerSeconds;
    }

    /// @brief EMP妨害の残り時間を延長する。現在より短い要求では短縮しない。
    /// @param seconds 要求する残り時間（秒）。0～3秒に制限する。
    void ApplyEmpJammer(float seconds = kEmpJammerSeconds)
    {
        empJammerTimer_ = tankspecial::EmpDuration(empJammerTimer_, seconds);
    }

    /// @brief レール砲の押下中の蓄積時間（秒）を返す。押下継続状態でなければ0。
    /// @note 最大時間で割る正規化は行わない。現在のkRailMaxChargeSecondsが1秒のため、比率と同じ数値になる。
    float GetRailChargeRatio() const
    {
        return weapons_.GetRailChargeSeconds();
    }

    /// @brief チャージ演出用に先頭砲塔の銃口のワールド座標を返す。設定がなければ照準方向の既定位置。
    myEngine::Vector3 GetRailChargeMuzzle() const
    {
        return weapons_.GetRailChargeMuzzle(worldTransform_.translate, dir_);
    }

    /// @brief 特殊戦闘の累積集計への読み取り専用参照を返す。
    const SpecialCombatStats& GetSpecialCombatStats() const
    {
        return weapons_.GetSpecialCombatStats();
    }

    /// @brief 特殊戦闘イベントの未処理分を取り出し、内部の保留分を消費済みにする。
    std::vector<SpecialCombatEvent> ConsumeSpecialCombatEvents()
    {
        return weapons_.ConsumeSpecialCombatEvents();
    }
    /// @brief ダッシュ開始直後の敵への接触を、ダメージ・押し出し・演出イベントへ反映する。
    /// @return 通常の接触通知を省略する場合true。同じダッシュで処理済みの対象もtrueを返す。
    /// @note nullptr、死亡中、ダッシュ外、対象外の敵にはfalse。処理済みでなければ受付時間も確認する。
    bool TryDashImpact(Collider* target);
    /// @brief ダッシュ衝撃イベントの未処理分を取り出し、内部の保留分を消費済みにする。
    std::vector<DashImpactEvent> ConsumeDashImpactEvents();

    /// @brief 主攻撃を実行した累積回数を返す。弾数ではない。
    uint32_t GetPrimaryAttackCount() const
    {
        return weapons_.GetPrimaryAttackCount();
    }

    /// @brief 所有する装備とUI資源を破棄する。Initializeで借用した本体オブジェクトの所有権は持たない。
    ~Player();

    /// @brief マウスから求めたZ=0平面の位置、またはデモの照準位置へ機体の向きを更新する。
    /// @note 初期化後に呼ぶ。通常入力ではviewProjectionに有効なカメラが必要。
    void RotateToMouse(myEngine::Camera* viewProjection);

    /// @brief 自機の戦闘資源・機体設定・初期位置を用意する。
    /// @param objectBullet 自機本体の描画オブジェクト。nullptr不可。所有権は移らず、自機の利用中は有効に保つ。
    /// @param position ワールド座標での初期位置。
    /// @note 初回生成に使う。
    void Initialize(myEngine::Object3d* objectBullet, const myEngine::Vector3& position);

    /// @brief 自機の移動・攻撃・装備を更新する。
    /// @param deltaTime 戦闘用の経過秒。スローなどを反映した時間。
    /// @note 初期化後、有効なカメラと弾管理先を渡す。経過時間は非負とする。
    void Update(myEngine::Camera* viewProjection, Stage& stage, float deltaTime);

    /// @brief 自機本体・砲塔を描画する。
    /// @param drawBody 偽なら何もしない。
    void Draw(bool drawBody = true);
    /// @brief 自機本体・砲塔を描画する。死亡時の溜め演出中は本体だけ描画する。
    void DrawBodyOnly();

    /// @brief 確定した接触を受け、回避・ノックバック・被ダメージを処理する。接触判定は呼び出し側で行う。
    /// @param other 接触相手。nullptr不可。
    void OnCollision(Collider* other) override;

    // ワールド座標を取得

    // 半径
    static inline const float kRadius = 0.8f;

    /// @brief ワールド座標での位置を返す。
    myEngine::Vector3 GetWorldPosition() const override;

    /// @brief 現在の速度を値で返す。60FPS相当の基準1フレームの移動量として保持する。
    myEngine::Vector3 GetMove()
    {
        return velocity_;
    }

    /// @brief 現在の速度を設定する。単位は60FPS相当の基準1フレームの移動量。
    void SetVelocity(const myEngine::Vector3& v)
    {
        velocity_ = v;
    }

    /// @brief ワールド座標を設定し、本体オブジェクトの変換と行列を更新する。初期化後に呼ぶ。
    void SetWorldPosition(const myEngine::Vector3& pos)
    {
        worldTransform_.translate = pos;
        object_->SetTransform(worldTransform_);
        object_->Update();
    }

    /// @brief AABBを返す。
    myEngine::AABB GetAABB();

    /// @brief 無敵時間を0.45秒としてTakeDamageへ渡す。既定のダメージ量はダメージブロック用。
    void Damage(uint32_t amount = kDamageBlockDamage);
    /// @brief 受けたダメージをHPなどの戦闘状態へ反映する。
    /// @param invincibleTime 適用後に設定する無敵時間（秒）。
    /// @note 死亡中、amountが0、無敵中、無傷の開発設定中は何もしない。
    /// HPが0になれば死亡演出を開始する。
    void TakeDamage(uint32_t amount, float invincibleTime = 0.45f);

    /// @brief Depth専用の傾斜カメラでは、表示中のVPから安全にZ=0の照準を求める。
    void SetFloorAimEnabled(bool enabled)
    {
        floorAimEnabled_ = enabled;
    }

    /// @brief 成立済みの敵対床hazard接触を既存回避・無敵・被弾処理へ渡し、実HP損失を返す。
    /// @param dodgeable trueなら既存perfect-dodgeの弾と同じ受付条件を使う。
    /// @note 方向ゼロを被弾除外にせず、接触shapeは呼出元のGameplay計画を正とする。
    uint32_t ReceiveHostileHazard(uint32_t amount, bool dodgeable = true);
    /// @brief 性能調整設定を現在の状態へ適用する。
    void ApplyBalanceConfig(const BalanceConfig& config);

    /// @brief ラン補正をコピーして性能・装備へ反映する。補正の有効化・無効化に伴う状態も初期化する。
    void SetRunModifiers(const TankRunModifiers& modifiers);

    /// @brief 自動で撃つ（ランの機体、計画書 p6）。有効なら、左クリックを押さなくても、向いている方へ主砲を撃ち続ける
    /// （撃つ間隔と熱はふつうのまま）。向きはふつうどおりマウスか右スティックで決め、右スティックを離している間は動いている方を向く。
    void SetAutoFire(bool enabled)
    {
        autoFireEnabled_ = enabled;
    }
    /// @brief 自動で撃っているか。
    bool IsAutoFiring() const
    {
        return autoFireEnabled_;
    }

    /// @brief デモ用の移動・ワールド座標の照準・射撃・ダッシュ入力を設定する。
    /// @note 有効にすると部屋移動後の入力解放待ちを解除する。
    void SetDemoInput(bool enabled, const myEngine::Vector2& move, const myEngine::Vector3& aimWorld, bool shoot, bool dash)
    {
        demoInputEnabled_ = enabled;
        demoMove_ = move;
        demoAim_ = aimWorld;
        demoShoot_ = shoot;
        demoDash_ = dash;
        if (enabled) {
            runRoomAwaitInputRelease_ = false;
        }
    }

    /// @brief 自機のHPを回復する。
    /// @note amountが正で生存中の場合、最大HPまで回復する。
    void HealRunPlayer(int amount);
    /// @brief 自機のHPを費用として消費する。
    /// @return 正のamountを支払ってHPが1以上残る場合true。ラン補正無効・死亡中・支払不可なら変更せずfalse。
    bool SpendRunHealth(int amount);

    /// @brief 誘導に使う対象のワールド座標を、先頭48件までコピーする。
    void SetRunHomingTargets(const std::vector<myEngine::Vector3>& targets)
    {
        weapons_.SetHomingTargets(targets);
    }

    /// @brief 部屋移動時に一時的な戦闘状態・イベントをリセットし、指定ワールド座標へ移す。
    /// @note ラン補正有効かつ生存中に行う。HP・成長は保ち、スタミナを全回復して短い無敵時間を設定する。
    /// 通常入力はマウスボタンを解放するまで攻撃を待つ。生成済みの弾はここでは消去しない。
    void ResetRunRoomState(const myEngine::Vector3& position);

    /// @brief 被ダメージを無効化する開発用設定を切り替える。
    void SetDebugNoDamage(bool enabled)
    {
        debugNoDamage_ = enabled;
    }

    /// @brief 被ダメージを無効化する開発用設定が有効かを返す。
    bool IsDebugNoDamage() const
    {
        return debugNoDamage_;
    }

    /// @brief 育つ戦車の試作のシールド。最大HPに比例した上限を持ち、被弾でHPより先に減る。
    struct ShieldConfig {
        bool enabled = false;
        /// @brief シールドの上限の、最大HPに対する割合。
        float maxHpRatio = 0.2f;
        /// @brief 最後に被弾してから回復が始まるまでの秒数。
        float regenDelay = 3.0f;
        /// @brief 回復中に毎秒戻る量の、シールドの上限に対する割合。
        float regenPerSecond = 0.25f;
    };
    /// @brief 熱とシールドを設定し、熱を0・シールドを満タンにする。既定ではどちらも無効。
    void ConfigureSurvivorResources(const PlayerHeat::Config& heat, const ShieldConfig& shield);
    const PlayerHeat& GetHeat() const
    {
        return weapons_.GetHeat();
    }
    /// @brief 今のシールドの量。無効なら0。
    float GetShield() const
    {
        return shieldConfig_.enabled ? shield_ : 0.0f;
    }
    /// @brief シールドの上限。無効なら0。
    float GetShieldMax() const
    {
        return shieldConfig_.enabled ? stats_.maxHp * shieldConfig_.maxHpRatio : 0.0f;
    }

    /// @brief 主砲を替える。HP・熱・弾はそのまま。
    void EquipMainGun(const MainGunConfig& gun, const SurvivorFormTuning& tuning);
    /// @brief 今の主砲。武器を入れる前は基本砲。
    const MainGunConfig& GetMainGun() const
    {
        return weapons_.GetMainGun();
    }
    /// @brief Shift でダッシュできるようにする（育つ戦車の試作。右クリックを形態の技に使うため）。
    /// @brief 右クリックでのダッシュを許すか（育つ戦車の試作の武器の遊び方では、右クリックはバリア）。
    void SetRightClickDashEnabled(bool enabled)
    {
        rightClickDashEnabled_ = enabled;
    }
    void SetShiftDashEnabled(bool enabled)
    {
        shiftDashEnabled_ = enabled;
    }
    /// @brief 移動の速さに掛ける倍率（育つ戦車の試作の機体の「走る」）。既定は1。
    void SetSurvivorMoveScale(float scale)
    {
        survivorMoveScale_ = (std::max)(0.0f, scale);
    }
    float GetSurvivorMoveScale() const
    {
        return survivorMoveScale_;
    }

    /// @brief 機体の遊び方の体力の決まり（計画書 p4 の H6・H7）。enabled なら被弾の後の無敵時間を使わず、
    /// 1回の被弾・1秒に受ける量・同じ相手から当たる間隔に上限を付け、受けたダメージの一部を「傷」にする。
    struct SurvivorDamageRules {
        bool enabled = false;
        /// @brief 1回の被弾の上限（最大HPに対する割合）。
        float maxHitRatio = 0.2f;
        /// @brief 1秒に受けるダメージの上限（最大HPに対する割合）。
        float maxPerSecondRatio = 0.3f;
        /// @brief 同じ相手から当たる間隔（秒）。
        float sameSourceSeconds = 0.5f;
        /// @brief 受けたダメージのうち、傷になる割合（治すまで HP はそこまでしか戻らない）。
        float woundRatio = 0.3f;
        /// @brief 敵に触れたときに自機が押される強さの倍率（計画書 p11 の B4。1 で今まで、0 で押されない。敵の弾は変えない）。
        float contactKnockback = 1.0f;
        /// @brief ダメージを受けた後、どの相手からも受けない秒（計画書 p11 の B4。0 で無し）。
        float hurtInvincible = 0.0f;
    };
    /// @brief 体力の決まりを入れ、傷と上限の記録を0に戻す。
    void ConfigureSurvivorDamageRules(const SurvivorDamageRules& rules);
    /// @brief source（当たり判定の id）から amount の被弾。同じ相手から当たる間隔を見る（体力の決まりが無効なら TakeDamage と同じ）。
    void TakeSurvivorHit(uint64_t source, uint32_t amount);
    /// @brief 今の傷（HP の上限から引かれる量）。
    int GetSurvivorWound() const
    {
        return static_cast<int>(survivorWound_);
    }
    /// @brief 体力の決まりを通った最後の被弾の相手の名前（死因。機体の遊び方だけ記録する）。
    const std::string& GetSurvivorLastHit() const
    {
        return survivorLastHit_;
    }
    /// @brief 機体の遊び方で、実際に戻った HP の合計（記録用）。
    uint64_t GetSurvivorHealed() const
    {
        return survivorHealed_;
    }
    /// @brief 傷を全部治す（ショップの修理）。
    void ClearSurvivorWound()
    {
        survivorWound_ = 0.0f;
    }
    /// @brief 体力の決まりを通った被弾の合計（無敵の自動確認でも数える）、上限で削った量、当たった回数、間隔で弾いた回数。
    uint64_t GetSurvivorDamageTaken() const
    {
        return survivorDamageTaken_;
    }
    /// @brief 被弾で実際に減った HP の合計（計画書 p9 の H3。シールドや反応装甲で防いだ分は入らない）。
    uint64_t GetSurvivorHpLost() const
    {
        return survivorHpLost_;
    }
    uint64_t GetSurvivorDamageCapped() const
    {
        return survivorDamageCapped_;
    }
    uint32_t GetSurvivorHits() const
    {
        return survivorHits_;
    }
    /// @brief 共通の無敵時間で防いだ回数。
    uint32_t GetSurvivorInvincibleBlocked() const
    {
        return survivorInvincibleBlocked_;
    }
    uint32_t GetSurvivorSameSourceBlocked() const
    {
        return survivorSameSourceBlocked_;
    }
    /// @brief 最大HPを hp にする（機体の最大HP。0 なら元の値に戻す）。heal なら満タンにし、そうでなければ今の HP を保つ。
    void SetSurvivorMaxHp(int hp, bool heal = true);
    /// @brief 傷を amount だけ治す（修理など）。
    void ReduceSurvivorWound(float amount)
    {
        survivorWound_ = (std::max)(0.0f, survivorWound_ - amount);
    }

    void SetSurvivorPerkEffects(const SurvivorPerkEffects& effects)
    {
        weapons_.SetPerkEffects(effects);
    }
    /// @brief 会心を引く。出たら critScale を返して数え、出なければ1（確率が0なら乱数を引かない）。
    float RollSurvivorCrit()
    {
        return weapons_.RollCrit();
    }
    /// @brief パークの会心が出た回数（自動確認用）。
    uint32_t GetSurvivorCrits() const
    {
        return weapons_.GetCrits();
    }
    /// @brief 反応装甲：ready なら、次の当たりを1回だけ防ぐ（防いだら0.5秒の無敵）。
    void SetSurvivorGuardReady(bool ready)
    {
        survivorGuardReady_ = ready;
    }
    bool IsSurvivorGuardReady() const
    {
        return survivorGuardReady_;
    }
    uint32_t GetSurvivorGuardBlocks() const
    {
        return survivorGuardBlocks_;
    }
    /// @brief 予備の動力：count 回、倒れる当たりで HP を最大の hpRatio 倍にして立ち直る（2秒の無敵）。
    void SetSurvivorRevives(int count, float hpRatio)
    {
        survivorRevives_ = (std::max)(0, count);
        survivorReviveHp_ = hpRatio;
    }
    uint32_t GetSurvivorRevivesUsed() const
    {
        return survivorRevivesUsed_;
    }
    /// @brief 立ち直った直後なら真を返し、偽に戻す（演出を一度だけ出す）。
    bool ConsumeSurvivorRevived()
    {
        const bool revived = survivorRevived_;
        survivorRevived_ = false;
        return revived;
    }

    /// @brief 自動操作で、右クリック（形態の技）を押し続けているかを渡す。
    void SetDemoSpecialHold(bool held)
    {
        demoSpecialHold_ = held;
    }
    /// @brief 右クリックをため撃ちに使う形態か。
    bool HasRailChargeForm() const
    {
        return weapons_.GetMainGun().railCharge;
    }
    /// @brief 育つ戦車の試作の武器の弾（計画書 p3 の W1）。rounds は撃てる残り（負なら数えない＝既定）、
    /// railCost はため撃ち1発で使う数。主砲1回で1つ、ため撃ち1回で railCost 減る。
    void SetSurvivorAmmo(int rounds, int railCost)
    {
        weapons_.SetAmmo(rounds, railCost);
    }
    /// @brief 撃てる残りを返す（数えていなければ負）。
    int GetSurvivorRounds() const
    {
        return weapons_.GetRounds();
    }
    /// @brief 武器の切り替えやリロードの間、主砲もため撃ちも撃てなくする（ためている分も捨てる）。
    void SetSurvivorFireLocked(bool locked)
    {
        weapons_.SetFireLocked(locked);
    }
    /// @brief 機体の技の弾を1発撃つ。熱は使わない。撃てたら真（弾の管理先が無ければ偽）。
    bool FireSurvivorShot(const SurvivorShot& shot);
    /// @brief 指定位置で爆発を起こす（ランの派手な強化）。威力は 主砲1発 × damageScale。fuse 秒後に敵へ当たる。
    void TriggerBlastAt(const myEngine::Vector3& position, float radius, float damageScale, const myEngine::Vector4& color,
                        float fuse = 0.06f);
    /// @brief 熱を amount だけ足す（ランの強化の代償）。熱が無効なら何もしない。
    void AddHeat(float amount)
    {
        weapons_.AddHeat(amount);
    }

    void SetSurvivorPartEffects(const SurvivorPartEffects& effects)
    {
        weapons_.SetPartEffects(effects);
    }
    /// @brief 熱を控えた値に戻す（育つ戦車の試作で、武器を切り替えたとき）。
    void RestoreHeat(const PlayerHeat::Snapshot& snapshot)
    {
        weapons_.RestoreHeat(snapshot);
    }

    /// @brief 熱の設定だけを替える（今の熱は保つ）。
    void SetHeatConfig(const PlayerHeat::Config& config)
    {
        weapons_.SetHeatConfig(config);
    }
    /// @brief シールドの設定だけを替える（今のシールドは保ち、上限は次の更新で合わせる）。
    void SetShieldConfig(const ShieldConfig& config)
    {
        shieldConfig_ = config;
    }

    /// @brief 死亡状態にして死亡演出を開始する。既に死亡中なら何もしない。
    void Die();

    /// @brief 死亡済みで、死亡演出が終了した場合trueを返す。
    bool IsFinished();

    /// @brief 死亡状態かを返す。
    bool IsDead() const
    {
        return isDead_;
    }

    /// @brief 現在のHPを返す。
    int GetHp() const
    {
        return hp_;
    }

    /// @brief 現在の最大HPを整数へ変換して返す。
    int GetMaxHp() const
    {
        return static_cast<int>(stats_.maxHp);
    }

    /// @brief 撃破画面演出を更新する。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void UpdateDefeatPresentation(float deltaTime);

    /// @brief 照準方向への読み取り専用参照を返す。
    const myEngine::Vector3& GetDirection() const
    {
        return dir_;
    }

    /// @brief ダッシュ中かを返す。
    bool IsDashing() const
    {
        return isDashing_;
    }

    /// @brief 移動入力が存在するか判定する。
    bool HasMovementInput() const
    {
        return myEngine::Length(inputDir_) > 0.05f;
    }

    /// @brief 今の移動の入力の向き（入力が無ければ 0）。押し返しや反動は入らない。
    const myEngine::Vector3& GetMovementInput() const
    {
        return inputDir_;
    }

    /// @brief ネオン描画する砲塔の位置・方向・形状を表す。
    struct NeonBarrelLayout {
        myEngine::Vector3 offset{};
        myEngine::Vector3 scale{1.25f, 0.24f, 0.24f};
        float angleRad = 0.0f;
        float recoilOffset = 0.0f;
        float muzzleFlashRatio = 0.0f;
        BarrelShape shape = BarrelShape::Box;
        myEngine::Vector4 outlineColor{0.55f, 1.0f, 0.35f, 1.0f};
    };

    /// @brief ネオン描画する機体本体の形状・輪郭の色を表す。
    struct NeonBodyLayout {
        BodyShape shape = BodyShape::Circle;
        myEngine::Vector4 outlineColor{0.50f, 1.0f, 0.35f, 1.0f};
    };

    /// @brief ネオン描画用の砲身の配置を値で返す。
    std::vector<NeonBarrelLayout> GetNeonBarrelLayouts() const;
    /// @brief ネオン描画用の本体情報を値で返す。
    NeonBodyLayout GetNeonBodyLayout() const;
    /// @brief 被ダメージ演出の残り時間を継続時間で割り、0～1に制限して返す。継続時間が0以下なら0。
    float GetDamageFeedbackRatio() const;

    /// @brief 主攻撃とラン用に使う弾管理先を借用する。
    /// @note 所有権は移らない。攻撃中は有効な管理先を保つ。
    void SetAttackControllerBulletManager(BulletManager* bulletManager)
    {
        weapons_.SetBulletManager(bulletManager);
    }

    /// @brief 補正後の性能と現在のスタミナへの読み取り専用参照を返す。
    const PlayerStats& GetStats() const
    {
        return stats_;
    }

#if defined(USE_IMGUI) && !defined(NDEBUG)
    /// @brief 主攻撃入力を継続させる開発用設定を切り替える。
    void SetDebugAutoFireEnabled(bool enabled)
    {
        debugAutoFireEnabled_ = enabled;
    }

    /// @brief 主攻撃入力を継続させる開発用設定が有効かを返す。
    bool IsDebugAutoFireEnabled() const
    {
        return debugAutoFireEnabled_;
    }
#endif
    /// @brief 地雷配置イベントの未処理分を取り出し、内部の保留分を消費済みにする。
    std::vector<MineDropEvent> ConsumeMineDropEvents();

private:

    // ワールド変換データ
    myEngine::Transform worldTransform_;

    // モデル
    myEngine::Object3d* object_ = nullptr;

    /// @brief 1砲塔の描画オブジェクトを所有し、変換・配置・反動・発光時間を保持する。
    struct BarrelModel {
        std::unique_ptr<myEngine::Object3d> object;
        myEngine::Transform transform;
        myEngine::Vector3 localOffset;
    };

    std::vector<BarrelModel> barrels_;

    // キーボード入力
    myEngine::Input* input_ = nullptr;

    myEngine::Vector3 dir_;

    // キャラクターの当たり判定サイズ
    static inline const float kWidth = 1.6f;
    static inline const float kHeight = 1.6f;

    myEngine::Vector3 velocity_{0, 0, 0}; // 現在速度
    myEngine::Vector3 inputDir_{0, 0, 0}; // 入力方向

    float accel_ = 2.5f;     // 加速
    float decel_ = 3.5f;     // 減速（ブレーキ）

    static constexpr uint32_t kDamageBlockDamage = 75;
    int hp_ = 10000;

    // 射撃。
    PlayerWeapons weapons_;

    // シールド。既定では無効。
    ShieldConfig shieldConfig_{};
    float shield_ = 0.0f;
    float shieldRegenWait_ = 0.0f;
    float shieldAbsorbed_ = 0.0f;
    // 機体の「走る」の間の、移動の速さの倍率。
    float survivorMoveScale_ = 1.0f;
    // 機体の遊び方の体力の決まりと、傷・時計・最近当たった相手（id と時刻）・最近1秒の被弾（時刻と量）・記録。
    SurvivorDamageRules survivorDamageRules_{};
    float survivorWound_ = 0.0f;
    float survivorClock_ = 0.0f;
    uint64_t survivorDamageSource_ = 0;
    // 今受けている被弾の相手の名前（OnCollision と ReceiveHostileHazard が入れる）と、通った最後の被弾の相手の名前。
    std::string survivorPendingHit_;
    std::string survivorLastHit_;
    uint64_t survivorHealed_ = 0;
    std::vector<std::pair<uint64_t, float>> survivorRecentSources_;
    std::vector<std::pair<float, uint32_t>> survivorRecentDamage_;
    // 共通の無敵時間が終わる時刻（survivorClock_）と、それで防いだ回数（計画書 p11 の B4）。
    float survivorInvincibleUntil_ = -1.0f;
    uint32_t survivorInvincibleBlocked_ = 0;
    uint64_t survivorDamageTaken_ = 0;
    uint64_t survivorHpLost_ = 0;
    uint64_t survivorDamageCapped_ = 0;
    uint32_t survivorHits_ = 0;
    uint32_t survivorSameSourceBlocked_ = 0;
    int survivorMaxHp_ = 0;
    /// @brief 体力の決まりで amount を削る（同じ相手の間隔・1回の上限・1秒の上限）。当たらないなら0。
    uint32_t LimitSurvivorDamage(uint32_t amount);
    // 反応装甲、予備の動力の残りと立ち直る HP の割合、記録。
    bool survivorGuardReady_ = false;
    uint32_t survivorGuardBlocks_ = 0;
    int survivorRevives_ = 0;
    float survivorReviveHp_ = 0.5f;
    uint32_t survivorRevivesUsed_ = 0;
    bool survivorRevived_ = false;
    bool shiftDashEnabled_ = false;
    bool rightClickDashEnabled_ = true;
    bool demoSpecialHold_ = false;

    // 無敵時間
    float invincibleTimer_ = 0.0f;
    bool debugNoDamage_ = false;
    float damageFeedbackTimer_ = 0.0f;
    float damageFeedbackDuration_ = 0.18f;
    myEngine::Vector4 baseVehicleColor_{1.0f, 1.0f, 1.0f, 1.0f};
    myEngine::Vector4 baseBarrelColor_{0.48f, 0.86f, 0.22f, 1.0f};

    bool isDead_ = false;

    bool isExploding_ = false;
    float deathEffectTimer_ = 0.0f;
    float deathChargeTimer_ = 0.0f;
    float deathChargeDuration_ = 0.28f;

    std::vector<MineDropEvent> pendingMineDrops_;
    std::vector<DashImpactEvent> pendingDashImpacts_;
    std::vector<uint64_t> dashImpactTargets_;
    uint32_t dashStartedCount_ = 0, damageTakenCount_ = 0;
    float empJammerTimer_ = 0;

    PlayerStats stats_;
    PlayerStats baseStats_;
    TankRunModifiers runModifiers_{};
    bool demoInputEnabled_ = false, demoShoot_ = false, demoDash_ = false;
    // 自動で撃つ（SetAutoFire）。
    bool autoFireEnabled_ = false;
    myEngine::Vector2 demoMove_{};
    myEngine::Vector3 demoAim_{};
    myEngine::Vector3 runAimWorld_{};
    bool floorAimEnabled_ = false;
    bool runRoomAwaitInputRelease_ = false;
    float minReloadSpeed_ = 3.0f;

    /// @brief 待ち時間・スタミナ・移動方向の条件を満たせばダッシュを開始し、trueを返す。
    bool TryStartDash();
    /// @brief 押しているボタンから射撃を進め、反動を速度に足す。
    void UpdateWeapons(float deltaTime);
    /// @brief 今の主砲から砲塔の描画オブジェクトを作り直す。
    void InitializeBarrels();
    /// @brief 砲塔の反動・発光時間をdt_秒進め、機体の位置と照準に合わせて配置を更新する。
    void UpdateBarrelLayout();
    /// @brief 砲塔を描画する。
    void DrawBarrels();
    /// @brief 被ダメージの色補正を含む本体・砲塔の色に、指定した透明度を設定する。
    void SetVehicleAlpha(float alpha);
    /// @brief ダメージフィードバックを発動させる。
    void TriggerDamageFeedback();

    /// @brief 基礎性能を範囲に収めて、今の性能にする。
    /// @param healToFull HPを新しい最大値まで回復するか。
    /// @note falseでも再計算前が満タンなら新しい最大HPにする。それ以外は新しい上限内に保つ。
    void RecalculateStatsFromBase(bool healToFull);
    /// @brief 死亡用パーティクルを発生させ、本体の溜め時間と演出終了タイマーを設定する。
    void SpawnParticles();
    /// @brief 死亡演出のタイマーを進め、終了時に爆発演出中のフラグを解除する。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void UpdateParticles(float deltaTime = myEngine::kFixedStepSeconds);

    /// @brief 移動方向の後方へ煙とネオンの移動演出を発生させる。
    void SpawnAfterimage();

    float angle_ = 0.0f;

    // ダッシュ関連
    bool isDashing_ = false;
    float dashTimer_ = 0.0f;    // ダッシュ持続時間
    float dashCooldown_ = 0.0f; // 再使用までの時間
    float movementParticleTimer_ = 0.0f;
    float movementParticleInterval_ = 0.08f;
    static constexpr float kEmpJammerSeconds = 2.5f;
    static constexpr float kDashDuration = 0.3f; // ダッシュしている時間（秒）
    static constexpr float kDashCooldown = 0.3f; // クールタイム（秒）
    static constexpr float kDashSpeed = 0.3f;    // ダッシュの強さ

    static constexpr float kDashImpactWindow = 0.2f; // ダッシュ開始から何秒間、敵への体当たりになるか

    // デルタタイム
    float dt_ = myEngine::kFixedStepSeconds;

#if defined(USE_IMGUI) && !defined(NDEBUG)

    bool debugAutoFireEnabled_ = false;
#endif

    myEngine::Vector2 mousePosition_;

    /// @brief 撃つときに武器へ渡す、自機の今の状態。
    PlayerWeapons::Carrier MakeCarrier() const
    {
        return {worldTransform_.translate, dir_, stats_, runModifiers_};
    }
};
