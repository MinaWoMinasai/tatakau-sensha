#pragma once
#include "AttackController.h"
#include "Collider.h"
#include "Object3d.h"
#include "game/enemy/boss/BossDefeatEffect.h"
#include "game/enemy/boss/BossGrowth.h"
#include "game/enemy/boss/BossGun.h"
#include "game/enemy/boss/BossNavigator.h"
#include "game/enemy/boss/BossRoamer.h"
#include "game/enemy/boss/RivalPilot.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>

class BulletManager;
class EnemyManager;
class Player;
class Stage;

/// @brief ボスの体。HP・当たり判定・押し返し・生死を持ち、動きと射撃は game/enemy/boss のクラスに任せる。
/// @note 機体モデル・Player・Stage・各管理クラスは借用し、利用中は呼び出し側で有効に保つ。
class Enemy : public Collider {
public:
    /// @brief 当たり判定で使う種類。ColliderCastで使う。
    static constexpr ColliderKind kColliderKind = ColliderKind::Enemy;

    using BossAttackConfig = boss::AttackConfig;
    using EnemyProgressConfig = boss::GrowthConfig;
    using RivalCombatStatus = boss::RivalPilot::Status;

    /// @brief 種類を設定して作る。
    Enemy() : Collider(kColliderKind) {}

    /// @brief 借用する機体モデルと地形を設定し、衝突属性を準備する。
    /// @note objectは有効なモデルが必要。遭遇戦の再開にはResetRunEncounterを使う。
    void Initialize(myEngine::Object3d* object, const myEngine::Vector3& position, Stage* stage);
    /// @brief Playerを借用する。更新・照準・射撃で参照する間は有効に保つ。
    void SetPlayer(Player* player)
    {
        player_ = player;
    }
    /// @brief 獲物をさがすEnemyManagerを借用する。nullptrでは獲物をさがさない。
    void SetEnemyManager(EnemyManager* enemyManager)
    {
        enemyManager_ = enemyManager;
    }
    /// @brief 射撃と回避判定で使うBulletManagerを借用し、AttackControllerにも渡す。
    void SetAttackControllerBulletManager(BulletManager* bulletManager)
    {
        bulletManager_ = bulletManager;
        attackController_.SetBulletManager(bulletManager);
    }
    /// @brief HPが減ったときに、位置と量を受け取る共有コールバックを設定する（ダメージの数字）。空の関数で解除する。
    static void SetDamageCallback(std::function<void(const myEngine::Vector3&, uint32_t)> callback)
    {
        damageCallback_ = std::move(callback);
    }

    /// @brief 生存中だけ行動・射撃・地形衝突付きの移動を更新する。死亡後は演出だけを進める。
    /// @note 遭遇戦が無効なら何もしない。Player・Stage・弾管理は先に設定する。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void Update(float deltaTime);
    /// @brief 倒れた後の演出だけを進める。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void UpdateDefeatPresentation(float deltaTime);
    /// @brief 機体を描画する。死亡後は演出中だけ表示する。
    void DrawBodyOnly();

    myEngine::Vector3 GetWorldPosition() const override
    {
        return worldTransform_.translate;
    }
    /// @brief ワールド座標の位置を設定し、借用モデルの姿勢・行列も更新する。
    void SetWorldPosition(const myEngine::Vector3& pos);
    float GetRadius() const override
    {
        return radius_;
    }
    myEngine::AABB GetAABB() const;
    myEngine::Vector3 GetAimDirection() const
    {
        return {std::cos(worldTransform_.rotate.z), std::sin(worldTransform_.rotate.z), 0.0f};
    }

    /// @brief 成立済みの接触を受け、通常敵へのダメージ、自機による押し返し、弾によるHP減算を行う。
    /// @note 遭遇戦が無効または死亡済みなら何もしない。致死ダメージは直ちに死亡を確定する。
    void OnCollision(Collider* other) override;
    /// @brief 有効な遭遇戦で未死亡かつamountが0でなければ、HPを減らして被弾演出を開始する。
    /// @note 致死ダメージではHPを0にし、その通知中に死亡を確定する。
    void TakeDamage(uint32_t amount);
    /// @brief 有効な遭遇戦で未死亡なら、押し返しの速度を加える。強さと速さには上限がある。
    /// @note 位置はUpdateで進める。ゼロに近いdirectionは無視し、現在の攻撃状態は中断しない。
    void ApplyKnockback(const myEngine::Vector3& direction, float power);

    bool IsDead() const
    {
        return isDead_;
    }
    int GetHp() const
    {
        return hp_;
    }
    int GetMaxHp() const
    {
        return maxHp_;
    }
    /// @brief 被弾で光っている残りの割合（0〜1）。
    float GetDamageFeedbackRatio() const;

    /// @brief ボスを指定位置・HPの遭遇戦として復活させ、移動・死亡演出・成長・行動を初期化する。
    /// @note Initialize後、アクター更新・衝突通知の外で呼ぶ。借用先と射撃設定は保持し、ダメージは初回に保存した基準値へ戻す。
    /// 宿敵の操縦は無効化し、必要ならEnableRivalで別に初期化する。
    void ResetRunEncounter(const myEngine::Vector3& position, int hp);
    /// @brief ボスの遭遇戦を切り替える。無効化時は移動速度と獲物の追跡を解除する。
    /// @note HP・死亡フラグ・射撃設定・宿敵の行動状態は保持する。再開時の初期化はResetRunEncounterを使う。
    void SetRunEncounterEnabled(bool enabled);
    bool IsRunEncounterEnabled() const
    {
        return runEncounterEnabled_;
    }
    /// @brief 同じアクターを再利用する遭遇戦の世代。Visualが過去の死亡状態を引き継がないための識別値。
    uint64_t GetEncounterGeneration() const
    {
        return encounterGeneration_;
    }
    /// @brief 現在の遭遇戦で発行した射撃要求の回数。単発攻撃が同一更新内でRecoveryへ戻っても観測できる。
    unsigned GetShotsFired() const
    {
        return shotsFired_;
    }

    /// @brief ふつうの射撃の設定。範囲に収めて使う。
    void SetBossAttackConfig(const BossAttackConfig& config)
    {
        gun_.SetConfig(config);
    }
    const BossAttackConfig& GetBossAttackConfig() const
    {
        return gun_.GetConfig();
    }

    /// @brief 捕食・成長の設定。範囲に収めて使い、通常敵への衝突マスクも切り替える。
    void SetEnemyProgressConfig(const EnemyProgressConfig& config);
    const EnemyProgressConfig& GetEnemyProgressConfig() const
    {
        return growth_.GetConfig();
    }
    /// @brief 通常敵を1体倒した。捕食による回復・成長を反映する。
    void RegisterExpEnemyKill(uint32_t expValue);
    int GetLevel() const
    {
        return growth_.GetLevel();
    }
    uint32_t GetEnemyExp() const
    {
        return growth_.GetExp();
    }
    /// @brief 今、自機ではなく獲物を追っているか。
    bool IsLevelingModeActive() const
    {
        return roamer_.IsHunting();
    }

    /// @brief 宿敵の操縦に切り替える（または戻す）。行動の時計・移動は最初からになる。
    /// @note ResetRunEncounterの後に呼ぶ。有効化時は通常敵への敵対・捕食を止める。無効化だけでは捕食設定を復元しない。
    void EnableRival(bool enabled);
    RivalCombatStatus GetRivalCombatStatus() const;
    /// @brief 宿敵の弾の速さの倍率。次に撃つ弾から効く。
    void SetRivalBulletSpeedScale(float scale)
    {
        rival_.SetBulletSpeedScale(scale);
    }
    /// @brief 宿敵の弾の当たりの半径（0で既定値）。次に撃つ弾から効く。
    void SetRivalBulletRadius(float radius)
    {
        rival_.SetBulletRadius(radius);
    }
    /// @brief 宿敵の誘導弾と突進の予告の調整。
    void SetRivalTuning(const RivalBossCombat::Tuning& tuning)
    {
        rival_.SetTuning(tuning);
    }

private:
    /// @brief 捕食で強くなる前の、ダメージの基準。
    struct BaseDamage {
        uint32_t contact = 0;
        uint32_t bullet = 0;
    };

    /// @brief 遭遇戦の中で、まだ生きているか。
    bool IsFighting() const
    {
        return runEncounterEnabled_ && !isDead_ && hp_ > 0;
    }
    void UpdateRival(float deltaTime);
    void UpdateRoaming(float deltaTime);
    /// @brief 向かっている相手へ、ふつうの射撃をする。
    void FireGun();
    /// @brief 地形に当たりながら、速度と押し返しのぶん進む。
    void MoveInTerrain(float deltaTime);
    /// @brief 被弾の光とふくらみを進める。
    void UpdateDamageFeedback(float deltaTime);
    void TouchExpEnemy(Collider& other);
    void BounceFromPlayer(const Collider& player);
    void Die();

    // 借用する物。
    myEngine::Object3d* object_ = nullptr;
    Player* player_ = nullptr;
    EnemyManager* enemyManager_ = nullptr;
    BulletManager* bulletManager_ = nullptr;
    Stage* stage_ = nullptr;
    static inline std::function<void(const myEngine::Vector3&, uint32_t)> damageCallback_{};

    // 体。
    myEngine::Transform worldTransform_;
    myEngine::Vector3 baseScale_{1.0f, 1.0f, 1.0f};
    float radius_ = 2.0f;
    int hp_ = 200;
    int maxHp_ = 200;
    bool isDead_ = false;
    float damageFeedbackTimer_ = 0.0f;
    // 自分で動く速度と、押し返された速度（どちらも60FPS基準の1フレームあたり）。
    myEngine::Vector3 velocity_{};
    myEngine::Vector3 impactVelocity_{};

    // 遭遇戦。
    bool runEncounterEnabled_ = true;
    uint64_t encounterGeneration_ = 0;
    unsigned shotsFired_ = 0;
    std::optional<BaseDamage> baseDamage_;

    // 行動。
    AttackController attackController_;
    boss::Navigator navigator_;
    boss::Roamer roamer_;
    boss::Gun gun_;
    boss::Growth growth_;
    bool rivalEnabled_ = false;
    boss::RivalPilot rival_;
    boss::DefeatEffect defeatEffect_;
};
