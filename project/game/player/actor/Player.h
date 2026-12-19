#pragma once
#include "Collider.h"
#include "FixedTimestep.h"
#include "Object3d.h"
#include "game/player/PlayerDerivedStats.h"
#include "game/player/TankRunModifiers.h"
#include "game/player/TankSpecialCombat.h"
#include "game/player/actor/PlayerControls.h"
#include "game/player/actor/PlayerDash.h"
#include "game/player/actor/PlayerLook.h"
#include "game/player/actor/PlayerVitality.h"
#include "game/player/combat/PlayerWeapons.h"
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

class Stage;

/// @brief 自機。位置・速度・性能を持ち、体力・操作・射撃・ダッシュ・見た目の各担当をつなぐ。
/// @note 主砲の砲塔と撃ち方は、ランの側が武器から作って渡す（EquipMainGun）。
class Player : public Collider {
public:
    /// @brief 当たり判定で使う種類。ColliderCastで使う。
    static constexpr ColliderKind kColliderKind = ColliderKind::Player;

    /// @brief 基礎の性能の設定。範囲に収めて使う。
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
        TankBodyShape shape = TankBodyShape::Circle;
        myEngine::Vector4 outlineColor{0.50f, 1.0f, 0.35f, 1.0f};
    };

    Player() : Collider(kColliderKind) {}

    /// @brief 自機の戦闘資源・機体設定・初期位置を用意する。作った直後に1回呼ぶ。
    /// @param body 自機本体の描画オブジェクト。nullptr不可。所有権は移らず、自機の利用中は有効に保つ。
    void Initialize(myEngine::Object3d* body, const myEngine::Vector3& position);

    /// @brief 主攻撃とラン用に使う弾管理先を借用する。攻撃中は有効な管理先を保つ。
    void SetAttackControllerBulletManager(BulletManager* bulletManager)
    {
        weapons_.SetBulletManager(bulletManager);
    }

    /// @brief 自機の移動・攻撃・装備を更新する。
    /// @param deltaTime 戦闘用の経過秒。スローなどを反映した時間。
    /// @note 初期化後、有効なカメラと弾管理先を渡す。経過時間は非負とする。
    void Update(myEngine::Camera* camera, Stage& stage, float deltaTime);
    /// @brief 倒れた後の演出だけを進める。
    void UpdateDefeatPresentation(float deltaTime);
    /// @brief 自機本体・砲塔を描画する。倒れた直後は本体だけを描く。
    void DrawBodyOnly();

    /// @brief 各担当。設定と、記録・状態の読み取りは直接ここから行う。
    PlayerVitality& GetVitality()
    {
        return vitality_;
    }

    const PlayerVitality& GetVitality() const
    {
        return vitality_;
    }

    PlayerWeapons& GetWeapons()
    {
        return weapons_;
    }

    const PlayerWeapons& GetWeapons() const
    {
        return weapons_;
    }

    PlayerControls& GetControls()
    {
        return controls_;
    }

    const PlayerControls& GetControls() const
    {
        return controls_;
    }

    // ---- 位置と動き ----
    myEngine::Vector3 GetWorldPosition() const override
    {
        return worldTransform_.translate;
    }

    /// @brief ワールド座標を設定し、本体オブジェクトの変換と行列を更新する。初期化後に呼ぶ。
    void SetWorldPosition(const myEngine::Vector3& pos);
    myEngine::AABB GetAABB() const;

    /// @brief 現在の速度。60FPS相当の基準1フレームの移動量として保持する。
    myEngine::Vector3 GetMove() const
    {
        return velocity_;
    }

    void SetVelocity(const myEngine::Vector3& velocity)
    {
        velocity_ = velocity;
    }

    /// @brief 照準の向き。
    const myEngine::Vector3& GetDirection() const
    {
        return direction_;
    }

    /// @brief 今の移動の入力の向き（入力が無ければ 0）。押し返しや反動は入らない。
    const myEngine::Vector3& GetMovementInput() const
    {
        return moveInput_;
    }

    bool HasMovementInput() const;

    bool IsDashing() const
    {
        return dash_.IsDashing();
    }

    /// @brief 移動の速さに掛ける倍率（機体の「走る」など）。既定は1。
    void SetSurvivorMoveScale(float scale)
    {
        moveScale_ = (std::max)(0.0f, scale);
    }
    float GetSurvivorMoveScale() const
    {
        return moveScale_;
    }

    // ---- 当たりと体力 ----
    /// @brief 確定した接触を受け、回避・ノックバック・被ダメージを処理する。接触判定は呼び出し側で行う。
    /// @param other 接触相手。nullptr不可。
    void OnCollision(Collider* other) override;
    /// @brief ダッシュ開始直後の敵への接触を、ダメージ・押し出しへ反映する。
    /// @return 通常の接触通知を省略する場合true。同じダッシュで処理済みの対象もtrueを返す。
    bool TryDashImpact(Collider* target);
    /// @brief 受けたダメージを体力へ反映する。HP が0になれば倒れる。
    void TakeDamage(const PlayerVitality::Hit& hit);
    bool IsDead() const
    {
        return isDead_;
    }
    int GetHp() const
    {
        return vitality_.GetHp();
    }
    int GetMaxHp() const
    {
        return vitality_.GetMaxHp();
    }

    /// @brief 被弾で光っている残りの割合（0〜1）。
    float GetDamageFeedbackRatio() const
    {
        return vitality_.GetFeedbackRatio();
    }

    /// @brief EMP妨害の残り時間を、基準の秒数で割った値。1を超えることもある。
    float GetEmpRatio() const;
    /// @brief EMP妨害の残り時間を基準の秒数まで延長する。今の方が長ければ短縮しない。
    void ApplyEmpJammer();

    // ---- 性能 ----
    /// @brief 基礎の性能を設定する。
    void ApplyBalanceConfig(const BalanceConfig& config);
    /// @brief ランの間だけの主砲の効果を入れる。ためている分は捨てる。
    void SetRunModifiers(const TankRunModifiers& modifiers);

    /// @brief 今の性能とスタミナ。
    const TankPlayerStats& GetStats() const
    {
        return stats_;
    }

    /// @brief 部屋移動時に一時的な戦闘状態・イベントをリセットし、指定ワールド座標へ移す。
    /// @note 生存中だけ行う。HP・成長は保ち、スタミナを全回復して短い無敵時間を設定する。
    /// 通常入力はマウスボタンを解放するまで攻撃を待つ。生成済みの弾はここでは消去しない。
    void ResetRunRoomState(const myEngine::Vector3& position);

    // ---- 攻撃 ----
    /// @brief 主砲を替える。HP・熱・弾はそのまま。
    void EquipMainGun(const MainGunConfig& gun, const PlayerWeapons::SurvivorFormTuning& tuning);
    /// @brief 機体の技の弾を1発撃つ。熱は使わない。撃てたら真（弾の管理先が無ければ偽）。
    bool FireSurvivorShot(const PlayerWeapons::SurvivorShot& shot);
    /// @brief 指定位置で爆発を起こす（ランの派手な強化）。威力は 主砲1発 × damageScale。fuse 秒後に敵へ当たる。
    void TriggerBlastAt(const myEngine::Vector3& position, float radius, float damageScale, const myEngine::Vector4& color,
                        float fuse = 0.06f);

    /// @brief 地雷配置イベントの未処理分を取り出し、内部の保留分を消費済みにする。
    std::vector<MineDropEvent> ConsumeMineDropEvents()
    {
        return std::exchange(pendingMineDrops_, {});
    }

    /// @brief チャージ演出用に先頭砲塔の銃口のワールド座標を返す。設定がなければ照準方向の既定位置。
    myEngine::Vector3 GetRailChargeMuzzle() const
    {
        return weapons_.GetRailChargeMuzzle(GetWorldPosition(), direction_);
    }

    // ---- 描画用 ----
    std::vector<NeonBarrelLayout> GetNeonBarrelLayouts() const;
    NeonBodyLayout GetNeonBodyLayout() const;

private:
    /// @brief 照準を読み、機体の向きを合わせる。
    void UpdateAim(myEngine::Camera* camera);
    void UpdateDash(float deltaTime);
    /// @brief 入力から速度を決め、壁に当たりながら進む。
    void UpdateMovement(Stage& stage, float deltaTime);
    /// @brief 押しているボタンから射撃を進め、反動を速度に足す。
    void UpdateWeapons(float deltaTime);
    /// @brief 基礎の性能を範囲に収めて、今の性能にする。
    void RefreshStats();
    void PlaceBarrels();
    void Die();

    /// @brief 撃つときに武器へ渡す、自機の今の状態。
    PlayerWeapons::Carrier MakeCarrier() const
    {
        return {worldTransform_.translate, direction_, stats_, runModifiers_};
    }

    // 各担当。
    PlayerVitality vitality_;
    PlayerControls controls_;
    PlayerWeapons weapons_;
    PlayerDash dash_;
    PlayerLook look_;

    // 位置と動き。
    myEngine::Transform worldTransform_;
    myEngine::Vector3 direction_{};
    myEngine::Vector3 velocity_{};
    myEngine::Vector3 moveInput_{};
    float moveScale_ = 1.0f;
    float lastDeltaTime_ = myEngine::kFixedStepSeconds;

    // 性能。
    TankPlayerStats stats_;
    TankPlayerStats baseStats_;
    float minReloadSpeed_ = 3.0f;
    TankRunModifiers runModifiers_{};

    bool isDead_ = false;
    float empJammerTimer_ = 0.0f;
    std::vector<MineDropEvent> pendingMineDrops_;
};
