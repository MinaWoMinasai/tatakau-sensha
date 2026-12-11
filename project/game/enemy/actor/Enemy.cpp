#include "Enemy.h"
#include "BulletManager.h"
#include "Calculation.h"
#include "Easing.h"
#include "EnemyManager.h"
#include "ExpEnemy.h"
#include "FixedTimestep.h"
#include "Player.h"
#include "Stage.h"
#include "game/weapon/CombatTypes.h"
#include <cassert>

namespace {
// 体。
constexpr float kBodyRadius = 2.0f;
constexpr float kBodySize = 3.2f;
constexpr int kMaxEncounterHp = 1000000;
constexpr myEngine::Vector4 kBodyColor{0.0f, 0.0f, 0.0f, 1.0f};

// 体当たり・押し返し。速さは60FPS基準の1フレームあたり。
constexpr uint32_t kContactDamage = 35;
constexpr float kKnockbackScale = 0.35f;
constexpr float kMaxKnockbackPower = 0.95f;
constexpr float kMaxKnockbackSpeed = 0.34f;
constexpr float kKnockbackDamping = 5.0f;
constexpr float kExpEnemyPushSpeed = 0.05f;
constexpr float kPlayerPushSpeed = 0.18f;
constexpr float kMaxPlayerPushSpeed = 0.22f;

// 地形。
constexpr float kMaxMoveStep = 0.35f;
constexpr float kDashBlockedDistance = 0.015f;

// 被弾の見た目。
constexpr float kDamageFeedbackSeconds = 0.10f;
constexpr float kHitScale = 0.07f;
constexpr float kHitWhite = 0.95f;

/// @brief 当たる相手。通常敵本体は、敵対する設定のときだけ加える。
uint32_t CollisionMask(bool expEnemyHostile)
{
    const uint32_t mask = kCollisionAttributePlayer | kCollisionAttributePlayerBullet | kCollisionAttributeHostileExpEnemyBullet;
    return expEnemyHostile ? mask | kCollisionAttributeExpEnemy : mask;
}
} // namespace

void Enemy::Initialize(myEngine::Object3d* object, const myEngine::Vector3& position, Stage* stage)
{
    ++encounterGeneration_;
    shotsFired_ = 0;
    runEncounterEnabled_ = true;
    baseDamage_.reset();

    object_ = object;
    worldTransform_ = myEngine::InitWorldTransform();
    worldTransform_.translate = position;
    baseScale_ = worldTransform_.scale;
    object_->SetColor(kBodyColor);

    SetCollisionAttribute(kCollisionAttributeEnemy);
    SetCollisionMask(CollisionMask(false));
    SetDamage(kContactDamage);

    stage_ = stage;
    navigator_.SetStage(stage);
}

void Enemy::SetWorldPosition(const myEngine::Vector3& pos)
{
    worldTransform_.translate = pos;
    object_->SetTransform(worldTransform_);
    object_->Update();
}

myEngine::AABB Enemy::GetAABB() const
{
    return myEngine::MakeAABB(GetWorldPosition(), kBodySize, kBodySize);
}

void Enemy::SetEnemyProgressConfig(const EnemyProgressConfig& config)
{
    growth_.SetConfig(config);
    if (!growth_.GetConfig().CanHunt()) {
        roamer_.StopHunting();
    }
    SetCollisionMask(CollisionMask(config.expEnemyHostile));
}

void Enemy::RegisterExpEnemyKill(uint32_t expValue)
{
    if (!IsFighting() || !growth_.RegisterKill(expValue, hp_, maxHp_)) {
        return;
    }
    const uint32_t gain = growth_.GetConfig().damageGainPerLevel;
    SetDamage(GetDamage() + gain);
    gun_.SetDamage(gun_.GetConfig().damage + gain);
}

void Enemy::SetRunEncounterEnabled(bool enabled)
{
    runEncounterEnabled_ = enabled;
    if (!enabled) {
        velocity_ = {};
        impactVelocity_ = {};
        roamer_.StopHunting();
    }
}

void Enemy::ResetRunEncounter(const myEngine::Vector3& position, int hp)
{
    if (!object_) {
        return;
    }
    ++encounterGeneration_;
    shotsFired_ = 0;
    // 初回の遭遇戦で基準ダメージを保存し、次の部屋で捕食による上昇を持ち越さない。
    if (!baseDamage_) {
        baseDamage_ = BaseDamage{GetDamage(), gun_.GetConfig().damage};
    }
    SetDamage(baseDamage_->contact);
    gun_.SetDamage(baseDamage_->bullet);
    // 借用先・射撃調整値を保ったまま、死亡・成長・行動の状態を新しい遭遇戦へ戻す。
    runEncounterEnabled_ = true;
    rivalEnabled_ = false;
    isDead_ = false;
    defeatEffect_.Stop();
    damageFeedbackTimer_ = 0.0f;
    radius_ = kBodyRadius;
    maxHp_ = hp_ = (std::clamp)(hp, 1, kMaxEncounterHp);
    growth_.Reset(maxHp_);
    roamer_ = {};
    gun_.Reset();
    velocity_ = {};
    impactVelocity_ = {};
    worldTransform_.rotate = {};
    worldTransform_.scale = baseScale_;
    object_->SetColor(kBodyColor);
    SetWorldPosition(position);
}

void Enemy::EnableRival(bool enabled)
{
    rivalEnabled_ = enabled;
    rival_.Reset();
    velocity_ = {};
    impactVelocity_ = {};
    if (enabled) {
        // 宿敵は自機を狙い続けるため、通常敵への敵対と獲物さがしを止める。
        EnemyProgressConfig progress = growth_.GetConfig();
        progress.expEnemyHostile = progress.levelingModeEnabled = false;
        SetEnemyProgressConfig(progress);
    }
}

Enemy::RivalCombatStatus Enemy::GetRivalCombatStatus() const
{
    RivalCombatStatus status = rival_.GetStatus();
    status.enabled = rivalEnabled_ && IsFighting();
    return status;
}

void Enemy::Update(float deltaTime)
{
    if (!runEncounterEnabled_) {
        return;
    }
    // ゲームプレイ上の死亡は即座に起こる。その後に進むのは残している演出だけ。
    if (hp_ <= 0) {
        Die();
    }
    if (isDead_) {
        UpdateDefeatPresentation(deltaTime);
        return;
    }
    UpdateDamageFeedback(deltaTime);
    if (rivalEnabled_) {
        UpdateRival(deltaTime);
    } else {
        UpdateRoaming(deltaTime);
    }
    MoveInTerrain(deltaTime);
    object_->SetTransform(worldTransform_);
    object_->Update();
    defeatEffect_.Update(deltaTime);
}

void Enemy::UpdateRival(float deltaTime)
{
    if (!player_ || !bulletManager_ || !stage_ || !std::isfinite(deltaTime) || deltaTime <= 0.0f) {
        velocity_ = {};
        return;
    }
    const float hpRatio = static_cast<float>(hp_) / static_cast<float>((std::max)(1, maxHp_));
    const boss::RivalPilot::Context context{navigator_,         *player_, *bulletManager_, attackController_,
                                            GetWorldPosition(), radius_,  hpRatio,         gun_.GetConfig().bulletHp};
    if (rival_.Update(context, velocity_, worldTransform_.rotate.z, deltaTime)) {
        ++shotsFired_;
    }
}

void Enemy::UpdateRoaming(float deltaTime)
{
    assert(player_ && bulletManager_);
    const boss::Roamer::Context context{navigator_, *player_, *bulletManager_, enemyManager_, growth_.GetConfig(), GetWorldPosition()};
    roamer_.Update(context, velocity_, worldTransform_.rotate.z, deltaTime);
    if (gun_.Advance(navigator_.CanSee(GetWorldPosition(), roamer_.GetTarget()), deltaTime)) {
        FireGun();
    }
}

void Enemy::FireGun()
{
    const myEngine::Vector3 toTarget = roamer_.GetTarget() - GetWorldPosition();
    ++shotsFired_;
    gun_.Fire(attackController_, GetWorldPosition(), myEngine::Normalize(toTarget));
}

void Enemy::MoveInTerrain(float deltaTime)
{
    // 速度は60FPS基準。秒数を基準フレーム数へ換算して移動量を求める。
    const myEngine::Vector3 move = (velocity_ + impactVelocity_) * (deltaTime * myEngine::kFixedStepsPerSecond);
    impactVelocity_ = impactVelocity_ * std::exp(-kKnockbackDamping * deltaTime);
    const int stepCount = (std::max)(1, static_cast<int>((std::max)(std::abs(move.x), std::abs(move.y)) / kMaxMoveStep) + 1);
    const myEngine::Vector3 step = move / static_cast<float>(stepCount);
    // 各小刻み移動でXの補正後にYを進める。地形側は位置を補正し、速度停止はここで判断する。
    for (int i = 0; i < stepCount; ++i) {
        const myEngine::Vector3 intended = GetWorldPosition() + step;
        SetWorldPosition(GetWorldPosition() + myEngine::Vector3{step.x, 0.0f, 0.0f});
        stage_->ResolveEnemyCollision(*this, myEngine::kX);
        SetWorldPosition(GetWorldPosition() + myEngine::Vector3{0.0f, step.y, 0.0f});
        stage_->ResolveEnemyCollision(*this, myEngine::kY);
        // 意図した位置と地形補正後の位置が離れたら突進を終了する。
        if (rivalEnabled_ && rival_.IsDashing() && myEngine::Length(GetWorldPosition() - intended) > kDashBlockedDistance) {
            rival_.FinishDash();
            velocity_ = {};
            break;
        }
    }
}

void Enemy::DrawBodyOnly()
{
    if (!runEncounterEnabled_) {
        return;
    }
    if (isDead_) {
        defeatEffect_.Draw(*object_, worldTransform_);
        return;
    }
    object_->Draw();
}

void Enemy::OnCollision(Collider* other)
{
    if (!IsFighting() || !other) {
        return;
    }
    switch (other->GetCollisionAttribute()) {
    case kCollisionAttributeExpEnemy:
        TouchExpEnemy(*other);
        break;
    case kCollisionAttributePlayer:
        BounceFromPlayer(*other);
        break;
    case kCollisionAttributePlayerBullet:
    case kCollisionAttributeHostileExpEnemyBullet:
        TakeDamage(other->GetDamage());
        break;
    default:
        break;
    }
}

void Enemy::TouchExpEnemy(Collider& other)
{
    ExpEnemy* expEnemy = ColliderCast<ExpEnemy>(&other);
    if (!growth_.GetConfig().expEnemyHostile || !expEnemy || expEnemy->IsDead() || expEnemy->IsRunResource()) {
        return;
    }
    velocity_ += myEngine::NormalizeOr(GetWorldPosition() - other.GetWorldPosition(), {}, 0.001f) * kExpEnemyPushSpeed;
    if (expEnemy->TakeDamageFromEnemy(growth_.GetConfig().expEnemyContactDamage)) {
        RegisterExpEnemyKill(expEnemy->GetExpValue());
    }
}

void Enemy::BounceFromPlayer(const Collider& player)
{
    // 離れる方向の速度を加える。位置は次のUpdateで進める。
    const myEngine::Vector3 away = GetWorldPosition() - player.GetWorldPosition();
    if (myEngine::Length(away) < 0.001f) {
        return;
    }
    velocity_ += myEngine::Normalize(away) * kPlayerPushSpeed;
    if (myEngine::Length(velocity_) > kMaxPlayerPushSpeed) {
        velocity_ = myEngine::Normalize(velocity_) * kMaxPlayerPushSpeed;
    }
}

void Enemy::TakeDamage(uint32_t amount)
{
    if (!IsFighting() || amount == 0) {
        return;
    }
    // INT_MAXを超える量も含め、縮小変換の前に符号なしのままダメージを比較する。
    hp_ = amount >= static_cast<uint32_t>(hp_) ? 0 : hp_ - static_cast<int>(amount);
    damageFeedbackTimer_ = kDamageFeedbackSeconds;
    if (damageCallback_) {
        damageCallback_(GetWorldPosition(), amount);
    }
    if (hp_ == 0) {
        Die();
    }
}

void Enemy::ApplyKnockback(const myEngine::Vector3& direction, float power)
{
    if (!runEncounterEnabled_ || isDead_ || !std::isfinite(power) || power <= 0.0f || myEngine::Length(direction) < 0.001f) {
        return;
    }
    // 自分で動く速度とは別の押し返し速度を加える。行動時計や固定済みの攻撃は中断しない。
    impactVelocity_ += myEngine::Normalize(direction) * ((std::min)(kMaxKnockbackPower, power) * kKnockbackScale);
    if (myEngine::Length(impactVelocity_) > kMaxKnockbackSpeed) {
        impactVelocity_ = myEngine::Normalize(impactVelocity_) * kMaxKnockbackSpeed;
    }
}

float Enemy::GetDamageFeedbackRatio() const
{
    return (std::clamp)(damageFeedbackTimer_ / kDamageFeedbackSeconds, 0.0f, 1.0f);
}

void Enemy::UpdateDamageFeedback(float deltaTime)
{
    damageFeedbackTimer_ = (std::max)(0.0f, damageFeedbackTimer_ - deltaTime);
    const float ratio = damageFeedbackTimer_ / kDamageFeedbackSeconds;
    const float impact = ratio * ratio;
    worldTransform_.scale = baseScale_ * (1.0f + impact * kHitScale);
    object_->SetColor(myEngine::LerpColor(kBodyColor, {1.0f, 1.0f, 1.0f, kBodyColor.w}, (std::min)(1.0f, impact * kHitWhite)));
}

void Enemy::Die()
{
    if (!runEncounterEnabled_ || isDead_) {
        return;
    }
    isDead_ = true;
    hp_ = 0;
    velocity_ = impactVelocity_ = {};
    rival_.ClearDashDistance();
    roamer_.StopHunting();
    defeatEffect_.Start(GetWorldPosition());
    radius_ = 0.0f;
}

void Enemy::UpdateDefeatPresentation(float deltaTime)
{
    if (runEncounterEnabled_) {
        defeatEffect_.Update((std::max)(0.0f, deltaTime));
    }
}
