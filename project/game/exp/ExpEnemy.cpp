#include "ExpEnemy.h"
#include "Calculation.h"
#include "Easing.h"
#include "ExpEnemyTypes.h"
#include "ExpGuardCombat.h"
#include "FixedTimestep.h"
#include "ParticleManager.h"
#include "Player.h"
#include "Stage.h"
#include "game/exp/ExpEnemyObjectPool.h"
#include "game/exp/role/ExpEnemyRolePainter.h"
#include "game/render/neon/NeonGridRenderer.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kMaxRoleStep = 0.20f;

// 押し返し。速さは60FPS基準の1フレームあたり。
constexpr float kMaxKnockbackSpeed = 0.95f;
constexpr float kKnockbackDamping = 5.0f;
constexpr float kInterruptPower = 0.30f;
constexpr float kContactKnockback = 0.05f;
constexpr float kContactInvincibleSeconds = 0.5f;

// 図形。
constexpr float kShapeSpin = 0.2f;
constexpr float kShapeDamping = 0.98f;
constexpr float kResourceSpin = 0.35f;

// 地形の補正は離散的な重なりで行うので、1回に進める変位をこの長さまでに分ける。
constexpr float kTerrainStep = 0.35f;
constexpr float kBlockedCorrection = 0.005f;

// 攻撃後の隙の間、体を水色へ寄せる。
constexpr myEngine::Vector4 kRecoveryBodyColor{0.25f, 0.70f, 0.85f, 1.0f};
constexpr float kRecoveryBodyMix = 0.65f;
constexpr float kVisualHeight = 0.38f;
} // namespace

ExpEnemy::~ExpEnemy()
{
    expenemy::ObjectPool::Shared().Return(std::move(object_));
}

ExpEnemy::BalanceConfig ExpEnemy::balanceConfig_{};
ExpEnemy::EnemyInteractionConfig ExpEnemy::enemyInteractionConfig_{};
std::function<void(uint32_t)> ExpEnemy::enemyKillCallback_{};
std::function<void(const myEngine::Vector3&)> ExpEnemy::playerDefeatCallback_{};
std::function<void(const ExpEnemy&, uint32_t)> ExpEnemy::playerExpDropCallback_{};
std::function<void(const ExpEnemy&, uint32_t)> ExpEnemy::playerDamageCallback_{};
int ExpEnemy::shapeNeonRenderMode_ = 0;

void ExpEnemy::SetBalanceConfig(const BalanceConfig& config)
{
    balanceConfig_ = config.Clamped();
}

void ExpEnemy::SetEnemyInteractionConfig(const EnemyInteractionConfig& config)
{
    enemyInteractionConfig_ = config;
}

void ExpEnemy::SetEnemyKillCallback(std::function<void(uint32_t)> callback)
{
    enemyKillCallback_ = std::move(callback);
}

void ExpEnemy::SetPlayerDefeatCallback(std::function<void(const myEngine::Vector3&)> callback)
{
    playerDefeatCallback_ = std::move(callback);
}

void ExpEnemy::SetPlayerExpDropCallback(std::function<void(const ExpEnemy&, uint32_t)> callback)
{
    playerExpDropCallback_ = std::move(callback);
}

void ExpEnemy::SetPlayerDamageCallback(std::function<void(const ExpEnemy&, uint32_t)> callback)
{
    playerDamageCallback_ = std::move(callback);
}

void ExpEnemy::SetShapeNeonRenderMode(int mode)
{
    shapeNeonRenderMode_ = (std::clamp)(mode, 0, 3);
}

bool ExpEnemy::IsShapeNeonRenderTarget() const
{
    return type_ == ExpEnemyType::Square || type_ == ExpEnemyType::Triangle || type_ == ExpEnemyType::Pentagon ||
           type_ == ExpEnemyType::Shooter || IsCombatRole();
}

void ExpEnemy::Initialize(const myEngine::Vector3& position, Player* player, ExpEnemyType type)
{
    authored_ = {};
    summonerId_ = 0;
    summonLifetime_ = 0.0f;
    isDead_ = false;
    isRunResource_ = false;
    runResourceClaimCallback_ = {};
    // 描画用の Object3d は使い回す（モデルと色は ApplyTypeParams で決め直す）。
    expenemy::ObjectPool& pool = expenemy::ObjectPool::Shared();
    pool.Return(std::move(object_));
    object_ = pool.Take();

    worldTransform_ = myEngine::InitWorldTransform();
    worldTransform_.translate = position;
    worldTransform_.scale = myEngine::Vector3(1.0f, 1.0f, 1.0f);
    baseScale_ = worldTransform_.scale;

    type_ = type;
    ApplyTypeParams();
    role_ = expenemy::MakeRole(type, position);
    if (role_) {
        object_->SetLighting(false);
    }

    // 衝突属性を設定
    SetCollisionAttribute(kCollisionAttributeExpEnemy);
    RefreshCollisionMask();

    player_ = player;
    ApplyTransform();
}

void ExpEnemy::ApplyTransform()
{
    object_->SetTransform(worldTransform_);
    object_->Update();
}

void ExpEnemy::ApplyAuthoredDefinition(const tankcontent::Enemy& definition)
{
    authored_ = expenemy::AuthoredStats::From(definition);
    hp_ = maxHp_ = (std::clamp)(definition.hp, 1, 9999);
    if (role_) {
        role_->ReloadMagazine(definition.magazineSize, definition.reloadSeconds);
    }
    expValue_ = static_cast<uint32_t>((std::clamp)(definition.creditDrop, 0, 999) * 5);
    baseColor_ = {definition.color[0], definition.color[1], definition.color[2], definition.color[3]};
    visualColor_ = baseColor_;
    object_->SetColor(baseColor_);
    SetDamage(type_ == ExpEnemyType::BladeGuard ? 0u : authored_.contactDamage);
}

void ExpEnemy::RefreshCollisionMask()
{
    uint32_t mask = kCollisionAttributePlayer | kCollisionAttributePlayerBullet;
    if (enemyInteractionConfig_.hostileToBoss || isRunResource_) {
        mask |= kCollisionAttributeEnemy;
    }
    if (isRunResource_) {
        mask |= kCollisionAttributeEnemyBullet;
    }
    SetCollisionMask(mask);
}

void ExpEnemy::ConfigureSummonedUnit(uint64_t commanderId)
{
    summonerId_ = commanderId;
    summonLifetime_ = expguard::kSummonLifetimeSeconds;
    hp_ = maxHp_ = 12;
    expValue_ = 0;
    authored_.enabled = true;
    authored_.contactDamage = 6;
    authored_.moveSpeedScale = 0.85f;
    authored_.fireIntervalScale = 1.3f;
    baseScale_ = {0.70f, 0.70f, 0.70f};
    baseColor_ = {0.85f, 0.40f, 1.4f, 0.75f};
    visualColor_ = baseColor_;
    SetDamage(authored_.contactDamage);
}

bool ExpEnemy::TryReflectProjectile(const myEngine::Vector3& attackSource)
{
    return !isDead_ && role_ && role_->TryReflect({GetWorldPosition(), aimDirection_, attackSource});
}

void ExpEnemy::SetRunResource(std::function<void(bool playerOwned)> onClaim)
{
    isRunResource_ = true;
    runResourceClaimCallback_ = std::move(onClaim);
    velocity_ = {};
    baseScale_ = {1.5f, 1.5f, 1.5f};
    worldTransform_.scale = baseScale_;
    baseColor_ = {1.0f, 0.74f, 0.20f, 1.0f};
    visualColor_ = baseColor_;
    damageFeedbackDuration_ = 0.14f;
    SetDamage(0);
    RefreshCollisionMask();
    object_->SetColor(visualColor_);
    ApplyTransform();
}

void ExpEnemy::ApplyTypeParams()
{
    const ExpEnemyTypeParams& params = GetExpEnemyTypeParams(type_);
    object_->SetModel(params.model);
    baseColor_ = params.color;
    baseScale_ = params.scale;
    hp_ = params.hp;
    expValue_ = params.expValue;
    object_->SetColor(baseColor_);
    visualColor_ = baseColor_;
    maxHp_ = hp_;
    SetDamage(type_ == ExpEnemyType::Shooter ? balanceConfig_.shooterContactDamage : balanceConfig_.contactDamage);
    if (type_ == ExpEnemyType::BladeGuard) {
        SetDamage(0);
    }
}

void ExpEnemy::Update(Stage& stage, float deltaTime)
{
    // 寿命・被弾演出を先に進め、以降の資源/戦闘役/図形/Shooterの経路を選ぶ。
    dt_ = deltaTime;

    invincibleTimer_ -= deltaTime;
    if (role_) {
        role_->AdvanceEffects(deltaTime);
    }
    if (IsSummonedUnit()) {
        summonLifetime_ -= deltaTime;
        if (summonLifetime_ <= 0) {
            DismissSummonedUnit();
            return;
        }
    }
    ApplyDamageFeedback(deltaTime);
    UpdateBurn(deltaTime);
    if (isDead_) {
        return;
    }

    if (isRunResource_) {
        // 資源は取得地点から移動させず、回転と被弾表示だけを更新する。
        velocity_ = {};
        worldTransform_.rotate.z += kResourceSpin * deltaTime;
    } else if (role_) {
        UpdateRole(stage, deltaTime);
    } else {
        UpdateShapeMovement(stage, deltaTime);
        if (type_ == ExpEnemyType::Shooter) {
            UpdateTurret(stage, deltaTime);
        } else {
            worldTransform_.rotate += myEngine::Vector3{kShapeSpin, kShapeSpin, kShapeSpin} * deltaTime;
        }
    }
    ApplyTransform();
}

void ExpEnemy::UpdateBurn(float deltaTime)
{
    if (isDead_ || isRunResource_) {
        return;
    }
    // 自機が与えたダメージとして数える。橙の火花を出す。
    const uint32_t amount = burn_.Advance(deltaTime);
    if (amount > 0) {
        myEngine::ParticleManager::GetInstance()->EmitNeonImpactEffect(GetWorldPosition(), {0.0f, 1.0f, 0.0f}, {2.2f, 0.8f, 0.2f, 0.9f}, 3);
        TakeDirectionalDamage(amount, GetWorldPosition());
    }
}

void ExpEnemy::UpdateRole(Stage& stage, float deltaTime)
{
    // 非有限時間を除外し、1回の戦闘進行を短く制限する。
    if (!std::isfinite(deltaTime)) {
        return;
    }
    const float dt = (std::clamp)(deltaTime, 0.0f, kMaxRoleStep);
    if (dt <= 0) {
        return;
    }
    expenemy::Role::Context context{*this, stage, player_, attackController_, authored_, balanceConfig_, aimDirection_, dt};
    role_->Update(context);
    // 押し返しの速度は照準固定や再装填中も残す。60FPS基準から変位へ換算し、
    // 自律移動とは別に同じ地形補正を通した後、指数的に減衰させる。
    if (myEngine::Length(velocity_) > 0.001f) {
        if (myEngine::Length(velocity_) > kMaxKnockbackSpeed) {
            velocity_ = myEngine::Normalize(velocity_) * kMaxKnockbackSpeed;
        }
        MoveInTerrain(stage, velocity_ * (dt * myEngine::kFixedStepsPerSecond));
        velocity_ = velocity_ * std::exp(-kKnockbackDamping * dt);
    }
    worldTransform_.rotate = {0, 0, std::atan2(aimDirection_.x, -aimDirection_.y)};
    role_->UpdateTelegraph(context);
    if (role_->IsRecovering()) {
        visualColor_ = myEngine::LerpColor(visualColor_, kRecoveryBodyColor, kRecoveryBodyMix);
        object_->SetColor(visualColor_);
    }
}

void ExpEnemy::UpdateShapeMovement(Stage& stage, float deltaTime)
{
    velocity_ += (velocity_ * -1.0f) * kShapeDamping * deltaTime;
    if (chase_.IsActive() && type_ != ExpEnemyType::Shooter && player_ && !player_->IsDead()) {
        chase_.Steer(velocity_, GetWorldPosition(), *player_, deltaTime);
    }
    // 60FPS基準の速度から変位へ換算し、移動戦闘役と同じ細分化した地形補正を通して、壁を飛び越えにくくする。
    MoveInTerrain(stage, velocity_ * (deltaTime * myEngine::kFixedStepsPerSecond));
}

void ExpEnemy::UpdateTurret(Stage& stage, float deltaTime)
{
    const expenemy::Turret::Context context{stage,     player_,       IsHostileToBoss() ? boss_ : nullptr, attackController_,
                                            authored_, balanceConfig_};
    if (turret_.Update(context, GetWorldPosition(), aimDirection_, deltaTime)) {
        worldTransform_.rotate = {0.0f, 0.0f, std::atan2(aimDirection_.x, -aimDirection_.y)};
    }
}

bool ExpEnemy::MoveInTerrain(Stage& stage, const myEngine::Vector3& displacement)
{
    const int steps = (std::max)(1, static_cast<int>(std::ceil(myEngine::Length(displacement) / kTerrainStep)));
    const myEngine::Vector3 step = displacement / static_cast<float>(steps);
    bool blocked = false;
    for (int i = 0; i < steps; ++i) {
        myEngine::Vector3 desired = GetWorldPosition();
        desired.x += step.x;
        SetWorldPosition(desired);
        stage.ResolveExpEnemyCollision(*this, myEngine::kX);
        blocked = blocked || std::abs(GetWorldPosition().x - desired.x) > kBlockedCorrection;
        desired = GetWorldPosition();
        desired.y += step.y;
        SetWorldPosition(desired);
        stage.ResolveExpEnemyCollision(*this, myEngine::kY);
        blocked = blocked || std::abs(GetWorldPosition().y - desired.y) > kBlockedCorrection;
        if (blocked && role_ && role_->IsDashing()) {
            break;
        }
    }
    return blocked;
}

void ExpEnemy::QueueCombatVisuals(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraRight,
                                  const myEngine::Vector3& cameraUp, const myEngine::Vector3& cameraForward, float lineWidth,
                                  bool fillOnly) const
{
    if (!role_ || isDead_) {
        return;
    }
    const expenemy::RolePainter::Pose pose{GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, kVisualHeight}, aimDirection_, visualColor_};
    role_->Draw(expenemy::RolePainter(renderer, {cameraRight, cameraUp, cameraForward}, pose, lineWidth, fillOnly));
}

void ExpEnemy::Draw(bool drawBody)
{
    if (!drawBody) {
        return;
    }
    DrawBodyOnly();
}

void ExpEnemy::DrawBodyOnly()
{
    if (shapeNeonRenderMode_ != 0 && IsShapeNeonRenderTarget()) {
        return;
    }
    object_->Draw();
}

void ExpEnemy::DrawNeonFillBodyOnly()
{
    if (shapeNeonRenderMode_ != 3 || !IsShapeNeonRenderTarget()) {
        return;
    }

    const myEngine::Vector4 savedColor = object_->GetColor();
    const bool savedLighting = object_->IsLightingEnabled();
    const float savedEnvironmentCoefficient = object_->GetEnvironmentCoefficient();

    object_->SetLighting(false);
    object_->SetEnvironmentCoefficient(0.0f);
    object_->SetColor({0.0f, 0.0f, 0.0f, 1.0f});
    object_->Draw();

    object_->SetColor(savedColor);
    object_->SetLighting(savedLighting);
    object_->SetEnvironmentCoefficient(savedEnvironmentCoefficient);
}

void ExpEnemy::OnCollision(Collider* other)
{
    // 衝突一覧を作った後でも、前の通知で対象が死亡することがある。
    // 同じフレームの後続通知からHPや撃破報酬をもう一度処理しない。
    if (isDead_) {
        return;
    }
    const uint32_t otherAttribute = other->GetCollisionAttribute();
    if (isRunResource_ && (otherAttribute == kCollisionAttributePlayer || otherAttribute == kCollisionAttributeEnemy)) {
        return;
    }
    if (isRunResource_) {
        const auto* bullet = ColliderCast<const Bullet>(other);
        if (bullet && !bullet->CanClaimRunResource()) {
            return;
        }
    }
    myEngine::Vector3 hitDir = worldTransform_.translate - other->GetWorldPosition();

    if (myEngine::Length(hitDir) < 0.0001f) {
        hitDir = {1.0f, 0.0f, 0.0f};
    }
    hitDir = myEngine::Normalize(hitDir);

    // 接触による速度加算はダメージ可否や自機接触の無敵判定より先に行う。位置は後のUpdateで進める。
    if (!isRunResource_) {
        velocity_ += hitDir * kContactKnockback * (dt_ * myEngine::kFixedStepsPerSecond);
    }
    // 突進が自機に当たったら止まる。相手への通知で使う、このフレームの接触ダメージはここでは変更しない。
    if (role_ && otherAttribute == kCollisionAttributePlayer && role_->OnTouchPlayer()) {
        velocity_ = {};
    }

    const bool fromPlayer = otherAttribute == kCollisionAttributePlayer || otherAttribute == kCollisionAttributePlayerBullet;
    const bool fromEnemy = otherAttribute == kCollisionAttributeEnemyBullet && (IsHostileToBoss() || isRunResource_);
    if (!fromPlayer && !fromEnemy) {
        return;
    }
    const bool touched = otherAttribute == kCollisionAttributePlayer;
    if (touched && invincibleTimer_ > 0.0f) {
        return;
    }

    const auto* bullet = ColliderCast<const Bullet>(other);
    uint32_t damage = other->GetDamage();
    if (fromPlayer) {
        damage = ResolveShieldDamage(damage, AttackSourceOf(*other), touched && !bullet);
        // 会心の弾は、ダメージの数字を会心の見た目にする。
        if (bullet && bullet->IsCritical()) {
            nextHitCritical_ = true;
        }
    }
    ApplyDamage(damage, fromPlayer, true);
    // 燃やす弾は、当たった敵に火を付ける。
    if (fromPlayer && !isDead_ && bullet) {
        burn_.Ignite(bullet->GetBurn().damagePerSecond, bullet->GetBurn().seconds);
    }

    // この接触経路では、ダメージ0でHPを減らせなかった場合も自機接触の再受付をしばらく抑える。
    if (touched) {
        invincibleTimer_ = kContactInvincibleSeconds;
    }
}

myEngine::Vector3 ExpEnemy::AttackSourceOf(const Collider& other) const
{
    const auto* bullet = ColliderCast<const Bullet>(&other);
    if (!bullet) {
        return other.GetWorldPosition();
    }
    // 弾の中心位置ではなく現在の入射側を盾判定に使う。特殊弾は移動前後の変位を優先し、
    // それ以外や変位がほぼ0のときは速度を使う。
    const myEngine::Vector3 sweptMovement = bullet->GetWorldPosition() - bullet->GetPreviousWorldPosition();
    const bool useSwept = bullet->GetSpecialKind() != Bullet::SpecialKind::None && myEngine::Length(sweptMovement) > 0.0001f;
    const myEngine::Vector3 movement = useSwept ? sweptMovement : bullet->GetMove();
    return myEngine::Length(movement) > 0.0001f ? GetWorldPosition() - myEngine::Normalize(movement) : other.GetWorldPosition();
}

bool ExpEnemy::TakeDamageFromEnemy(uint32_t amount)
{
    // ボスの接触処理は、返された撃破結果を使って自分で経験値敵の報酬を加算する。
    return ApplyDamage(amount, false, false);
}

bool ExpEnemy::TakeDamageFromPlayer(uint32_t amount)
{
    return TakeDirectionalDamage(amount, player_ ? player_->GetWorldPosition() : GetWorldPosition());
}

uint32_t ExpEnemy::ResolveShieldDamage(uint32_t amount, const myEngine::Vector3& attackSource, bool melee)
{
    if (!role_ || isDead_ || amount == 0) {
        return amount;
    }
    return role_->ReduceDamage(amount, {GetWorldPosition(), aimDirection_, attackSource}, melee);
}

bool ExpEnemy::TakeDirectionalDamage(uint32_t amount, const myEngine::Vector3& attackSource, bool melee)
{
    return ApplyDamage(ResolveShieldDamage(amount, attackSource, melee), true, false);
}

void ExpEnemy::ApplyKnockback(const myEngine::Vector3& direction, float power)
{
    if (isDead_ || isRunResource_ || !std::isfinite(power) || power <= 0.0f || myEngine::Length(direction) < 0.001f) {
        return;
    }
    velocity_ += myEngine::Normalize(direction) * (std::min)(kMaxKnockbackSpeed, power);
    if (myEngine::Length(velocity_) > kMaxKnockbackSpeed) {
        velocity_ = myEngine::Normalize(velocity_) * kMaxKnockbackSpeed;
    }
    // 強い衝撃では突進や短いダッシュを中断する。
    if (role_ && power >= kInterruptPower) {
        role_->Interrupt();
    }
}

bool ExpEnemy::ApplyDamage(uint32_t amount, bool playerOwned, bool reportOrdinaryEnemyKill)
{
    if (isDead_ || amount == 0) {
        nextHitCritical_ = false;
        return false;
    }
    hp_ -= static_cast<int>((std::min)(amount, static_cast<uint32_t>((std::max)(0, hp_))));
    TriggerDamageFeedback();
    if (playerOwned && !isRunResource_ && playerDamageCallback_) {
        playerDamageCallback_(*this, amount);
    }
    nextHitCritical_ = false;
    if (hp_ <= 0) {
        // 通知先からの再入や同じフレームの後続ダメージに備え、撃破通知より先に死亡を確定する。
        isDead_ = true;
        myEngine::ParticleManager::GetInstance()->EmitNeonDeathEffect(
            GetWorldPosition(),
            isRunResource_ ? myEngine::Vector4{1.35f, 0.92f, 0.28f, 1.0f}
                           : myEngine::Vector4{visualColor_.x, visualColor_.y, visualColor_.z, 1.0f},
            {0.18f, 1.10f, 1.35f, 0.0f}, isRunResource_ ? 0.46f : 0.32f);
        // 資源は取得側の通知、通常敵は自機側の経験値/撃破通知か敵側の撃破通知へ分ける。
        // 召喚個体の撃破では、これらの報酬通知を行わない。
        if (isRunResource_) {
            if (runResourceClaimCallback_) {
                runResourceClaimCallback_(playerOwned);
            }
        } else if (playerOwned && !IsSummonedUnit()) {
            if (playerExpDropCallback_) {
                playerExpDropCallback_(*this, expValue_);
            }
            if (playerDefeatCallback_) {
                playerDefeatCallback_(GetWorldPosition());
            }
        } else if (!IsSummonedUnit() && reportOrdinaryEnemyKill && enemyKillCallback_) {
            enemyKillCallback_(expValue_);
        }
        return true;
    }
    return false;
}

void ExpEnemy::TriggerDamageFeedback()
{
    damageFeedbackTimer_ = damageFeedbackDuration_;
}

void ExpEnemy::ApplyDamageFeedback(float deltaTime)
{
    if (damageFeedbackTimer_ > 0.0f) {
        damageFeedbackTimer_ = (std::max)(0.0f, damageFeedbackTimer_ - deltaTime);
    }

    const float t = damageFeedbackDuration_ > 0.0f ? damageFeedbackTimer_ / damageFeedbackDuration_ : 0.0f;

    const float impact = t * t;

    worldTransform_.scale = baseScale_ * (1.0f + impact * (isRunResource_ ? 0.22f : 0.10f));

    visualColor_ = myEngine::LerpColor(baseColor_, {1.0f, 1.0f, 1.0f, baseColor_.w}, (std::min)(1.0f, impact));

    object_->SetColor(visualColor_);
}

myEngine::AABB ExpEnemy::GetAABB()
{
    return myEngine::MakeAABB(GetWorldPosition(), kWidth, kHeight);
}
