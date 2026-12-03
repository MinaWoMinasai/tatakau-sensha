#pragma once
#include "game/weapon/CombatTypes.h"
#include <Windows.h>
#include <algorithm>
#include <vector>
#include "Calculation.h"
#include "Collider.h"
#include "CollisionConfig.h"
#include <Object3d.h>
#include "TrailManager.h"
#include "game/player/TankShooterAbilities.h"

class Player;

/// @brief 弾と軌跡の色・幅・寿命・補間方法を指定する。有効状態のフラグは保持しない。
struct BulletTrailSettings {
    float playerHalfWidth = 0.26f;
    float enemyHalfWidth = 0.22f;
    float lifetime = 0.24f;
    int maxPoints = 22;
    int interpolationSteps = 5;
    float headWidthScale = 1.0f;
    float tailWidthScale = 0.15f;
    float widthCurvePower = 1.0f;
    float colorCurvePower = 1.0f;
    bool useObjectColorForTrail = true;
    float trailHeadIntensity = 1.15f;
    float trailTailIntensity = 0.45f;
    float trailHeadAlpha = 1.0f;
    float trailTailAlpha = 0.0f;
    /// @brief 自機の弾に軌跡を付けるか（針の弾では、尾を針と一緒に描くので付けない）。
    bool playerTrails = true;
    float playerTrailLifetimeScale = 1.0f;
    float playerTrailAlphaScale = 1.0f;
    myEngine::Vector4 playerObjectColor = {1.0f, 0.78f, 0.28f, 1.0f};
    myEngine::Vector4 enemyObjectColor = {1.0f, 0.22f, 0.38f, 1.0f};
    myEngine::Vector4 reflectableObjectColor = {1.0f, 1.0f, 0.0f, 1.0f};
    myEngine::Vector4 startColor = {1.0f, 0.98f, 0.78f, 1.0f};
    myEngine::Vector4 playerEndColor = {1.0f, 0.55f, 0.20f, 0.0f};
    myEngine::Vector4 enemyEndColor = {1.0f, 0.20f, 0.36f, 0.0f};
    myEngine::Vector4 reflectableEndColor = {1.0f, 1.0f, 0.22f, 0.0f};
};

/// @brief 弾1発の移動・寿命・衝突・貫通・反射と軌跡を管理する。
class Bullet : public Collider {
public:
    /// @brief 当たり判定で使う種類。ColliderCastで使う。
    static constexpr ColliderKind kColliderKind = ColliderKind::Bullet;

    /// @brief 種類を設定して作る。
    Bullet() : Collider(kColliderKind) {}

    /// @brief 特殊な弾の種類。
    enum class SpecialKind {
        None,
        Rail,
        SlashWave,
        ParryReflection,
        ArmorReflection
    };

    /// @brief 射撃系の強化効果を弾へ渡すためにまとめる。
    struct ShooterAbilities {
        bool chain = false, mark = false, boomerang = false, killBurst = false;
        float chainPower = 1, markPower = 1, boomerangPower = 1, burstPower = 1;
    };

    /// @brief 射撃強化の有効状態と強さをそのまま保持する。いずれか有効なら遠征ルールも有効にする。
    void ConfigureShooterAbilities(bool chain, bool mark, bool boomerang, bool killBurst, float chainPower = 1, float markPower = 1,
                                   float boomerangPower = 1, float burstPower = 1);

    /// @brief シューター能力を返す。
    const ShooterAbilities& GetShooterAbilities() const
    {
        return shooter_;
    }

    /// @brief 命中元ドローンの添字と自機の借用先を設定する。
    /// @note indexの負値はドローン弾以外を表す。playerはnullptrを許容し、衝突通知で使う間は有効に保つ。
    void ConfigureDroneSource(int index, Player* player)
    {
        sourceDroneIndex_ = index;
        sourcePlayer_ = player;
    }

    /// @brief 命中元ドローンの添字を返す。負値はドローン弾以外を表す。
    int GetSourceDroneIndex() const
    {
        return sourceDroneIndex_;
    }

    /// @brief 命中元の自機の借用ポインターを返す。未設定ならnullptr。
    Player* GetSourcePlayer() const
    {
        return sourcePlayer_;
    }

    /// @brief 帰還中かを返す。
    bool GetIsReturning() const
    {
        return returnFlight_.returning;
    }

    /// @brief ブーメラン能力が有効かを返す。帰還中かとは別の判定。
    bool IsBoomerang() const
    {
        return shooter_.boomerang;
    }

    /// @brief 帰還先のワールド座標をコピーする。対象アクターを保持する処理ではない。
    void SetReturnTarget(const myEngine::Vector3& target)
    {
        returnTarget_ = target;
    }

    /// @brief 装甲で反射された弾かを記録する。この関数では速度を反転しない。
    void SetArmorReflected(bool value)
    {
        armorReflected_ = value;
    }

    /// @brief 装甲による反射が既に行われた弾か判定する。
    bool WasArmorReflected() const
    {
        return armorReflected_;
    }

    /// @brief 撃破時の破裂、または命中・壁衝突による分裂の子弾として記録されているかを返す。
    bool IsBurstChild() const
    {
        return burstChild_;
    }

    /// @brief 破裂・分裂の子弾を識別するフラグを設定する。子弾を生成する処理ではない。
    /// @note trueの弾はBulletManager::NotifyPlayerHitでの連鎖・マーキング／起爆・撃破時破裂を行わない。
    /// 例外として、再発動の残り回数（SetBurstRepeats）を持つ子弾は、敵を倒したときにもう一度破裂する。
    /// 壁反射や衝突時の分裂回数を変更するフラグではない。分裂の制限はConfigureGrowthなどが別に設定する。
    void SetBurstChild(bool value)
    {
        burstChild_ = value;
    }

    /// @brief 破裂子弾が敵を倒したときに、もう一度破裂できる残りの回数を返す（育つ戦車の試作の連鎖崩壊）。
    int GetBurstRepeats() const
    {
        return burstRepeats_;
    }

    /// @brief 破裂子弾がもう一度破裂できる回数を設定する。0～2に制限する。
    void SetBurstRepeats(int value)
    {
        burstRepeats_ = (std::clamp)(value, 0, 2);
    }

    /// @brief 弾の衝突半径と軌跡幅の倍率を設定する。各入力は0.5～2に制限する。
    /// @brief 弾と軌跡の色を上書きする（A が0なら上書きしない）。軌跡を付ける（BulletManager::Add）前に呼ぶ。
    void SetColorOverride(const myEngine::Vector4& color)
    {
        colorOverride_ = color;
    }

    /// @brief 敵に当たった場所で爆発する弾にする（育つ戦車の試作の機体のロケット）。radius が0なら爆発しない（既定）。
    /// @param centerScale 当たった敵に足す威力の倍率（弾の威力に対する）。splashScale はまわりの敵への倍率。
    void ConfigureBlast(float radius, float centerScale, float splashScale)
    {
        blastRadius_ = (std::max)(0.0f, radius);
        blastCenter_ = centerScale;
        blastSplash_ = splashScale;
    }
    float GetBlastRadius() const
    {
        return blastRadius_;
    }
    /// @brief 当たった敵を燃やす弾にする（計画書 p7 の E5。拡散連射の覚醒）。damagePerSecond が0なら燃やさない（既定）。
    void ConfigureBurn(float damagePerSecond, float seconds)
    {
        burnDamagePerSecond_ = (std::max)(0.0f, damagePerSecond);
        burnSeconds_ = (std::max)(0.0f, seconds);
    }
    float GetBurnDamagePerSecond() const
    {
        return burnDamagePerSecond_;
    }
    /// @brief 会心の弾（計画書 p9 の H2）。見た目は変えず、当たった敵のダメージの数字を会心の見た目にする。
    void SetCritical(bool critical)
    {
        critical_ = critical;
    }
    bool IsCritical() const
    {
        return critical_;
    }
    float GetBurnSeconds() const
    {
        return burnSeconds_;
    }
    float GetBlastCenter() const
    {
        return blastCenter_;
    }
    float GetBlastSplash() const
    {
        return blastSplash_;
    }

    void ConfigureVisualScale(float size, float trail)
    {
        radius_ = .5f * (std::clamp)(size, .5f, 2.0f);
        visualTrailScale_ = (std::clamp)(trail, .5f, 2.0f);
    }

    /// @brief 撃たれてからの秒（見た目だけに使う）。
    float GetVisualAge() const
    {
        return visualAge_;
    }

    /// @brief 弾の特殊な命中によって発生した演出情報を表す。
    struct SpecialImpact {
        SpecialKind kind = SpecialKind::None;
        myEngine::Vector3 position{}, direction{};
        bool bulletCut = false;
    };

    /// @brief 特殊命中イベントの未処理分を取り出し、内部の保留分を消費済みにする。
    std::vector<SpecialImpact> ConsumeSpecialImpacts()
    {
        auto events = std::move(specialImpacts_);
        specialImpacts_.clear();
        return events;
    }

    /// @brief 特殊弾の種類・衝突半径・残り寿命を設定する。
    /// @param radius ワールド座標の半径。0.1～2.5に制限する。
    /// @param lifetime 残り秒数。0.05～kLifeTimeに制限する。
    void ConfigureSpecial(SpecialKind kind, float radius, float lifetime);

    /// @brief 特殊弾の種類を返す。
    SpecialKind GetSpecialKind() const
    {
        return specialKind_;
    }

    /// @brief 直前の移動更新で保存したワールド座標への読み取り専用参照を返す。
    const myEngine::Vector3& GetPreviousWorldPosition() const
    {
        return previousPosition_;
    }

    /// @brief 壁反射とアクター貫通の、管理側が未回収の発生件数を保持する。
    struct GrowthEvents {
        uint32_t wallBounces = 0;
        uint32_t actorPierces = 0;
    };

    /// @brief 描画オブジェクトを生成し、位置・速度・所有者・ダメージと戦闘履歴を初期化する。
    /// @param velocity 60FPS相当の基準1フレームの移動量。
    /// @param bulletHp 弾の耐久度。最低0.1に補正する。
    /// @param bulletPenetration 他の弾の耐久度へ与える値。最低0.1に補正する。
    void Initialize(const myEngine::Vector3& position, const myEngine::Vector3& velocity, uint32_t damage, BulletOwner owner,
                    bool reflectable, float bulletHp = 1.0f, float bulletPenetration = 1.0f);

    /// @brief 前回位置を保存し、移動・帰還・残り寿命・外観・軌跡を更新する。地形衝突と削除は管理側が行う。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void Update(float deltaTime);

    /// @brief 互換用の空の描画処理。現在、この関数は描画しない。
    void Draw();
    /// @brief 軌跡管理先から作成した軌跡と設定を借用する。管理先がnullptr、または取付済みなら何もしない。
    /// @note 所有権は移らない。ReleaseTrailまで軌跡を有効に保つ。設定のnullptrは既定の外観を使う。
    /// 設定の借用はReleaseTrail後も残るため、弾の実体を破棄するか、別の設定へ付け替えるまで有効に保つ。
    void AttachTrail(myEngine::TrailManager* trailManager, BulletTrailSettings* trailSettings);
    /// @brief 軌跡を非アクティブにし、その借用ポインターを解除する。軌跡の実体や設定は破棄しない。
    void ReleaseTrail();

    /// @brief 死亡であるか判定する。
    bool IsDead() const
    {
        return isDead_;
    }

    /// @brief 成立した接触を受け、耐久度・命中履歴・貫通・分裂予約・死亡状態を更新する。
    /// @note otherはnullptr不可。接触判定と双方への通知はCollisionManagerが行う。
    void OnCollision(Collider* other) override;

    /// @brief 現在のワールド座標を値で返す。
    myEngine::Vector3 GetWorldPosition() const override;

    /// @brief 60FPS相当の基準1フレームの移動量を値で返す。
    myEngine::Vector3 GetMove() const
    {
        return velocity_;
    }

    /// @brief 所有者・反射・特殊状態を反映した表示色を返す。戦闘状態は変更しない。
    myEngine::Vector4 GetVisualColor() const
    {
        return GetBulletColor();
    }

    /// @brief ワールド座標を設定する。移動前の記録は更新しない。
    void SetWorldPosition(const myEngine::Vector3& pos)
    {
        worldTransform_.translate = pos;
    }

    /// @brief 速度を設定する。
    void SetVelocity(const myEngine::Vector3& v)
    {
        velocity_ = v;
    }

    /// @brief 半径を返す。
    float GetRadius() const override
    {
        return radius_;
    }

    /// @brief 所有者を返す。
    BulletOwner GetOwner() const
    {
        return owner_;
    }

    /// @brief 弾の現在の耐久度を返す。
    float GetBulletHp() const
    {
        return bulletHp_;
    }

    /// @brief 衝突した他の弾の耐久度へ与える値を返す。
    float GetBulletPenetration() const
    {
        return bulletPenetration_;
    }

    /// @brief 命中時に遠征の資源取得へ算入する設定かを返す。
    bool CanClaimRunResource() const
    {
        return canClaimRunResource_;
    }

    /// @brief ボス（宿敵）が撃った弾か（見た目と、図形をすり抜けることに使う。計画書 p12 の E1・E3）。
    void MarkBossBullet(bool boss)
    {
        bossBullet_ = boss;
    }
    bool IsBossBullet() const
    {
        return bossBullet_;
    }

    /// @brief 当たりの半径を設定する。0.1～2.5に制限する。
    void SetHitRadius(float radius)
    {
        radius_ = (std::clamp)(radius, .1f, 2.5f);
    }

    /// @brief 誘導弾にする（計画書 p12 の E3）。速さは変えず、向きだけを1秒に turnDeg 度まで相手の方へ曲げる。
    /// @param target 追う相手（借用。nullptr なら曲げない）。弾が生きている間は有効に保つ。
    /// @param lifetime 0 より大きければ残り秒数にする（0.05～10）。
    void ConfigureHoming(const Collider* target, float turnDeg, float lifetime);
    /// @brief 誘導弾か。
    bool IsHoming() const
    {
        return homingTarget_ != nullptr && homingTurn_ > 0.0f;
    }

    /// @brief 命中時に遠征の資源取得へ算入するかを設定する。
    void SetCanClaimRunResource(bool enabled)
    {
        canClaimRunResource_ = enabled;
    }

    /// @brief 弾耐久度ダメージを現在の状態へ適用する。
    void ApplyBulletDurabilityDamage(float amount);
    /// @brief 壁反射・アクター貫通・分裂の残り回数と分裂威力を補正して設定する。
    /// @param maxWallBounces -1は無制限。-1～32に制限する。
    /// @param actorPierceCount 命中後も飛行を続けられる回数。0～8に制限する。
    /// @param impactSplitCount 1回だけ予約する子弾数。0～2に制限する。
    /// @note 遠征ルールのフラグも上書きする。子弾の実生成はAppendImpactChildrenで行う。
    void ConfigureGrowth(int maxWallBounces, int actorPierceCount, int impactSplitCount, float impactSplitDamageScale = 0.55f);

    /// @brief 遠征用の弾の挙動規則を適用するか判定する。
    bool UsesRunProjectileRules() const
    {
        return usesRunProjectileRules_;
    }

    /// @brief actorがnullptrでなく、現在の命中履歴に衝突IDがなければtrueを返す。状態は変更しない。
    bool CanHitActor(const Collider* actor) const;
    /// @brief 壁衝撃の通知を受けて、このオブジェクトの状態を反映する。
    void OnWallImpact(const myEngine::Vector3& safePosition, const myEngine::Vector3& normal);
    /// @brief 保留した分裂を消費し、残り枠の範囲で生成した子弾をchildrenへ所有権付きで追加する。
    /// @note 衝突走査後に呼ぶ。枠不足でも予約を消費する。子弾は再分裂せず、親の残り寿命と命中履歴を引き継ぐ。
    void AppendImpactChildren(std::vector<std::unique_ptr<Bullet>>& children, size_t availableSlots);

    /// @brief 成長イベントの未処理分を取り出し、内部の保留分を消費済みにする。
    GrowthEvents ConsumeGrowthEvents()
    {
        const auto events = growthEvents_;
        growthEvents_ = {};
        return events;
    }

    /// @brief 死亡状態にして軌跡の借用を解除する。管理配列からの削除は行わない。
    void Die();

private:
    /// @brief 軌跡を更新する。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void UpdateTrail(float deltaTime);
    /// @brief 軌跡設定を作成して返す。
    myEngine::TrailConfig MakeTrailConfig() const;
    /// @brief 弾色を返す。
    myEngine::Vector4 GetBulletColor() const;
    /// @brief 着弾時の分裂を、次の更新まで積んでおく。
    void QueueImpactSplit(const myEngine::Vector3& direction);
    /// @brief 帰還を開始する。
    void BeginReturn();
    ShooterAbilities shooter_{};
    tankshooter::ReturnFlight returnFlight_{};
    myEngine::Vector3 returnTarget_{};
    Player* sourcePlayer_ = nullptr;
    int sourceDroneIndex_ = -1;
    bool armorReflected_ = false, burstChild_ = false;
    int burstRepeats_ = 0;
    myEngine::Vector4 colorOverride_{0, 0, 0, 0};
    float visualTrailScale_ = 1;
    /// @brief 撃たれてからの秒（見た目だけ。針の弾が砲口から伸びる）。
    float visualAge_ = 0.0f;

    // ワールドトランスフォーム
    myEngine::Transform worldTransform_;

    // 速度
    myEngine::Vector3 velocity_;
    myEngine::Vector3 previousPosition_{};
    SpecialKind specialKind_ = SpecialKind::None;
    std::vector<SpecialImpact> specialImpacts_;

    // 寿命
    const float kLifeTime = 3.0f;
    // デスタイマー
    float deathTimer_ = kLifeTime;
    // デスフラグ
    bool isDead_ = false;

    // キャラクターの当たり判定サイズ
    static inline const float kWidth = 1.6f;
    static inline const float kHeight = 1.6f;

    float radius_ = 0.5f;
    // 当たった場所での爆発（ConfigureBlast。半径0なら無し）。
    float blastRadius_ = 0.0f;
    float blastCenter_ = 1.0f;
    float blastSplash_ = 0.8f;
    // 当たった敵を燃やす（ConfigureBurn。毎秒の威力が0なら無し）。
    float burnDamagePerSecond_ = 0.0f;
    float burnSeconds_ = 0.0f;
    bool critical_ = false;

    // 反射するか
    bool isReflectable_ = false;
    BulletOwner owner_;
    float bulletHp_ = 1.0f;
    float bulletPenetration_ = 1.0f;
    bool canClaimRunResource_ = true;
    bool bossBullet_ = false;
    const Collider* homingTarget_ = nullptr;
    // 1秒に曲がる角度（ラジアン）。
    float homingTurn_ = 0.0f;
    bool usesRunProjectileRules_ = false;
    int remainingWallBounces_ = -1;
    int remainingActorPierces_ = 0;
    int impactSplitCount_ = 0;
    int pendingImpactSplitCount_ = 0;
    float impactSplitDamageScale_ = 0.55f;
    myEngine::Vector3 pendingImpactDirection_{};
    myEngine::Vector3 pendingImpactPosition_{};
    myEngine::Vector3 pendingImpactWallNormal_{};
    std::vector<uint64_t> hitActorIds_;
    GrowthEvents growthEvents_{};
    myEngine::TrailInstance* trail_ = nullptr;
    BulletTrailSettings* trailSettings_ = nullptr;
};
