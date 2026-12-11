#include "game/weapon/CombatTypes.h"
#include "FixedTimestep.h"
#include "Enemy.h"
#include "Calculation.h"
#include "EnemyManager.h"
#include "ExpEnemy.h"
#include "Player.h"
#include <array>
#include "Easing.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include "ParticleManager.h"
#include "Stage.h"

namespace {
// 宿敵の移動。速さは60FPS基準の1フレームあたり、距離はワールド単位。
constexpr float kRivalFightDistance = 18.0f;
constexpr float kRivalReloadDistance = 23.0f;
constexpr float kRivalDistanceRange = 9.0f; // 好みの距離からこれだけ離れると、まっすぐ寄る／下がる
constexpr float kRivalSpeed = 0.15f;
constexpr float kRivalPhaseTwoSpeed = 0.18f;
constexpr float kRivalReloadSpeed = 0.035f;
constexpr float kRivalStrafe = 0.90f;
constexpr float kRivalReloadStrafe = 0.20f;
constexpr float kRivalMoveResponse = 2.5f;
constexpr float kRivalStopResponse = 3.5f;

// 宿敵の弾。
constexpr float kRivalBulletSpeed = 0.32f;
constexpr float kRivalFanSpeedScale = 0.90f;
constexpr uint32_t kRivalBulletDamage = 9;
constexpr float kRivalBulletPenetration = 3.0f;
constexpr float kRivalMuzzleDistance = 1.9f;
constexpr float kHomingSpacingDeg = 40.0f;
constexpr int kMaxHomingCount = 6;

// 体当たり・押し返し・地形。
constexpr uint32_t kContactDamage = 35;
constexpr float kKnockbackScale = 0.35f;
constexpr float kMaxKnockbackPower = 0.95f;
constexpr float kMaxKnockbackSpeed = 0.34f;
constexpr float kKnockbackDamping = 5.0f;
constexpr float kExpEnemyPushSpeed = 0.05f;
constexpr float kDashBlockedDistance = 0.015f;

// 撃ち方ごとの上書き。
constexpr int kRingMinBullets = 8;
constexpr float kFullCircleDeg = 360.0f;
constexpr float kSniperSpeedScale = 1.7f;
constexpr float kAlternatingSpreadScale = 0.35f;
constexpr float kAlternatingMinSpreadDeg = 8.0f;
constexpr float kAlternatingTurnDeg = 18.0f;
constexpr float kMinCooldown = 0.05f;
constexpr float kMinAimTurnSeconds = 0.05f;

// ふつうの移動（迷い・よけ・壁）。
constexpr float kWanderScale = 0.25f;
constexpr float kWanderSeconds = 3.0f;
constexpr float kEvadeScale = 0.35f;
constexpr float kEvadePower = 0.2f;
constexpr float kMoveBlend = 0.22f;
constexpr float kPathSpeed = 0.10f;
constexpr float kPathNoise = 0.22f;
constexpr float kFreeNoise = 0.12f;
constexpr float kHesitationChance = 0.18f;
constexpr float kHesitationSpeedScale = 0.35f;
constexpr float kBulletDangerDistance = 8.0f;
constexpr float kWanderDistance = 25.0f;
constexpr float kEvadeDistance = 10.0f;
constexpr float kWallFollowSeconds = 1.2f;
constexpr float kWallBrake = 1.5f;

// 見た目。
constexpr float kHpBarHeightScale = 1.2f;
constexpr float kHitScale = 0.07f;
constexpr float kHitWhite = 0.95f;
constexpr float kDefeatChargeScale = 0.18f;

/// @brief ラジアン角を-π～πの範囲へ折り返す。両端はそのまま含む。
float NormalizeAngleRad(float angle)
{
    while (angle > myEngine::kPi) {
        angle -= myEngine::kTwoPi;
    }
    while (angle < -myEngine::kPi) {
        angle += myEngine::kTwoPi;
    }
    return angle;
}
} // namespace

Enemy::~Enemy() {}

void Enemy::Fire()
{
    if (!runEncounterEnabled_ || isDead_ || hp_ <= 0) {
        return;
    }

    assert(player_);

    // 速度は60FPS基準の1フレーム当たり。方向の長さではなくAttackParamの弾速を発射制御が使う。
    const float kBulletSpeed = 0.35f;

    // 現在のPlayer位置へ向ける。位置の更新や照準予測はここでは行わない。
    myEngine::Vector3 playerPos = player_->GetWorldPosition();
    myEngine::Vector3 enemyPos = GetWorldPosition();
    myEngine::Vector3 direction = playerPos - enemyPos;
    direction = myEngine::Normalize(direction);
    // ベクトルの長さを速さに合わせる
    direction = kBulletSpeed * direction;

    // 自機と同じ位置なら発射しない
    if (direction.x == 0.0f && direction.y == 0.0f && direction.z == 0.0f) {
        return;
    }

    AttackParam attackParam;
    attackParam.bulletSpeed = kBulletSpeed;
    attackParam.bulletCount = 1;
    attackParam.spreadAngleDeg = 0.0f;

    ++shotsFired_;
    attackController_.Fire(worldTransform_.translate, direction, attackParam, BulletOwner::kEnemy);
}

void Enemy::ShotgunFire()
{
    if (!runEncounterEnabled_ || isDead_ || hp_ <= 0) {
        return;
    }
    assert(player_);

    // 発射位置
    myEngine::Vector3 origin = GetWorldPosition();

    // 基準方向
    myEngine::Vector3 baseDir;
    myEngine::Vector3 aimTarget = currentMoveTargetPosition_;
    if (myEngine::Length(aimTarget - origin) < 0.001f) {
        aimTarget = player_->GetWorldPosition();
    }
    if (myEngine::Length(aimTarget - origin) < 0.001f) {
        return;
    }
    baseDir = myEngine::Normalize(aimTarget - origin);

    // 攻撃パラメータを設定
    AttackParam param{};
    param.bulletSpeed = bossAttackConfig_.bulletSpeed;
    param.bulletCount = bossAttackConfig_.bulletCount;
    param.spreadAngleDeg = bossAttackConfig_.spreadAngleDeg;
    param.randomSpread = bossAttackConfig_.randomSpread;

    param.reflect = false;
    param.penetrate = false;
    param.cooldown = bossAttackConfig_.cooldown;
    param.damage = bossAttackConfig_.damage;
    param.bulletHp = bossAttackConfig_.bulletHp;
    param.bulletPenetration = bossAttackConfig_.bulletPenetration;

    switch (bossAttackConfig_.pattern) {
    case BossAttackConfig::Pattern::Ring:
        param.bulletCount = (std::max)(kRingMinBullets, bossAttackConfig_.bulletCount);
        param.spreadAngleDeg = kFullCircleDeg;
        param.randomSpread = false;
        break;
    case BossAttackConfig::Pattern::Sniper:
        param.bulletCount = 1;
        param.bulletSpeed = bossAttackConfig_.bulletSpeed * kSniperSpeedScale;
        param.spreadAngleDeg = 0.0f;
        param.randomSpread = false;
        break;
    case BossAttackConfig::Pattern::Alternating:
        param.bulletCount = (std::max)(1, bossAttackConfig_.bulletCount);
        param.spreadAngleDeg = (std::max)(kAlternatingMinSpreadDeg, bossAttackConfig_.spreadAngleDeg * kAlternatingSpreadScale);
        param.randomSpread = false;
        baseDir = myEngine::RotateXY(baseDir, (alternatingShotIndex_ % 2 == 0) ? -kAlternatingTurnDeg : kAlternatingTurnDeg);
        alternatingShotIndex_++;
        break;
    case BossAttackConfig::Pattern::Spread:
    default:
        break;
    }

    // 発射
    ++shotsFired_;
    attackController_.Fire(origin, baseDir, param, BulletOwner::kEnemy);
}

void Enemy::Initialize(myEngine::Object3d* object, const myEngine::Vector3& position, Stage* stage)
{
    ++encounterGeneration_;
    shotsFired_ = 0;
    runEncounterEnabled_ = true;
    runEncounterBaselineCaptured_ = false;

    hpBarFill_ = std::make_unique<myEngine::Object3d>();
    hpBarFill_->Initialize();
    myEngine::Vector3 hpBarFillScale = hpBarFill_->GetTransform().scale;
    hpBarFillScale.y = kHpBarHeightScale;
    hpBarFill_->SetScale(hpBarFillScale);
    hpBarFill_->SetModel("playerHPBarGreenLong.obj");

    hpBarFillTransform_ = myEngine::InitWorldTransform();
    hpBarFillTransform_.translate = position;
    hpBarFill_->SetTransform(worldTransform_);
    hpBarFill_->Update();

    hpBarBG_ = std::make_unique<myEngine::Object3d>();
    hpBarBG_->Initialize();
    myEngine::Vector3 hpBarBackgroundScale = hpBarBG_->GetTransform().scale;
    hpBarBackgroundScale.y = kHpBarHeightScale;
    hpBarBG_->SetScale(hpBarBackgroundScale);

    hpBarBG_->SetModel("playerHPBarLong.obj");

    hpBarBGTransform_ = myEngine::InitWorldTransform();
    hpBarBGTransform_.translate = position;
    hpBarBG_->SetTransform(worldTransform_);
    hpBarBG_->Update();

    object_ = object;
    worldTransform_ = myEngine::InitWorldTransform();
    worldTransform_.translate = position;
    baseScale_ = worldTransform_.scale;
    baseColor_ = myEngine::Vector4(0.0f, 0.0f, 0.0f, 1.0f);
    object_->SetColor(baseColor_);

    // 衝突属性を設定
    SetCollisionAttribute(kCollisionAttributeEnemy);
    // 自機・自機弾・ボスに敵対する通常敵の弾を対象にする。通常敵本体は設定側で追加する。
    SetCollisionMask(kCollisionAttributePlayer | kCollisionAttributePlayerBullet | kCollisionAttributeHostileExpEnemyBullet);
    SetDamage(kContactDamage);

    stage_ = stage;
}

void Enemy::SetBossAttackConfig(const BossAttackConfig& config)
{
    bossAttackConfig_ = config;
    bossAttackConfig_.bulletSpeed = (std::max)(0.01f, bossAttackConfig_.bulletSpeed);
    bossAttackConfig_.bulletCount = (std::max)(1, bossAttackConfig_.bulletCount);
    bossAttackConfig_.spreadAngleDeg = (std::clamp)(bossAttackConfig_.spreadAngleDeg, 0.0f, 180.0f);
    if (bossAttackConfig_.pattern == BossAttackConfig::Pattern::Ring) {
        bossAttackConfig_.spreadAngleDeg = kFullCircleDeg;
    }
    bossAttackConfig_.cooldown = (std::max)(kMinCooldown, bossAttackConfig_.cooldown);
    bossAttackConfig_.bulletHp = (std::max)(0.0f, bossAttackConfig_.bulletHp);
    bossAttackConfig_.bulletPenetration = (std::max)(0.0f, bossAttackConfig_.bulletPenetration);
    fireInterval_ = bossAttackConfig_.cooldown;
}

void Enemy::SetEnemyProgressConfig(const EnemyProgressConfig& config)
{
    enemyProgressConfig_ = config;
    enemyProgressConfig_.expEnemyContactDamage = (std::max)(1u, enemyProgressConfig_.expEnemyContactDamage);
    enemyProgressConfig_.healOnExpEnemyKill = (std::max)(0, enemyProgressConfig_.healOnExpEnemyKill);
    enemyProgressConfig_.killsPerLevel = (std::max)(1, enemyProgressConfig_.killsPerLevel);
    enemyProgressConfig_.maxHpGainPerLevel = (std::max)(0, enemyProgressConfig_.maxHpGainPerLevel);
    enemyProgressConfig_.levelingEnterPlayerDistance = (std::max)(1.0f, enemyProgressConfig_.levelingEnterPlayerDistance);
    enemyProgressConfig_.levelingExitPlayerDistance =
        (std::clamp)(enemyProgressConfig_.levelingExitPlayerDistance, 0.5f, enemyProgressConfig_.levelingEnterPlayerDistance);
    enemyProgressConfig_.levelingSearchRadius = (std::max)(1.0f, enemyProgressConfig_.levelingSearchRadius);
    enemyProgressConfig_.aimTurnHalfSeconds = (std::max)(kMinAimTurnSeconds, enemyProgressConfig_.aimTurnHalfSeconds);
    if (!enemyProgressConfig_.expEnemyHostile || !enemyProgressConfig_.levelingModeEnabled) {
        levelingModeActive_ = false;
    }
    uint32_t mask = kCollisionAttributePlayer | kCollisionAttributePlayerBullet | kCollisionAttributeHostileExpEnemyBullet;
    if (enemyProgressConfig_.expEnemyHostile) {
        mask |= kCollisionAttributeExpEnemy;
    }
    SetCollisionMask(mask);
}

void Enemy::RegisterExpEnemyKill(uint32_t expValue)
{
    if (!runEncounterEnabled_ || isDead_ || hp_ <= 0) {
        return;
    }
    expEnemyKillCount_++;
    enemyExp_ += expValue;
    HealFromFeeding(enemyProgressConfig_.healOnExpEnemyKill);
    if (expEnemyKillCount_ % enemyProgressConfig_.killsPerLevel == 0) {
        AdvanceFeedingLevel();
    }
}

void Enemy::HealFromFeeding(int amount)
{
    amount = (std::max)(0, (std::min)(amount, maxHP_ - hp_));
    amount = (std::min)(amount, feedingHealBudget_);
    feedingHealBudget_ -= amount;
    hp_ += amount;
}

void Enemy::AdvanceFeedingLevel()
{
    if (enemyLevel_ >= 6) {
        return;
    }
    enemyLevel_++;
    const int hpLimit = encounterBaseMaxHp_ + encounterBaseMaxHp_ / 2;
    const int hpGain = (std::max)(0, (std::min)(enemyProgressConfig_.maxHpGainPerLevel, hpLimit - maxHP_));
    maxHP_ += hpGain;
    HealFromFeeding(hpGain);
    SetDamage(GetDamage() + enemyProgressConfig_.damageGainPerLevel);
    bossAttackConfig_.damage += enemyProgressConfig_.damageGainPerLevel;
}

void Enemy::SetRunEncounterEnabled(bool enabled)
{
    runEncounterEnabled_ = enabled;
    if (!enabled) {
        velocity_ = {};
        impactVelocity_ = {};
        levelingModeActive_ = false;
    }
}

void Enemy::ResetRunEncounter(const myEngine::Vector3& position, int hp)
{
    if (!object_) {
        return;
    }
    ++encounterGeneration_;
    shotsFired_ = 0;
    rivalEnabled_ = false;
    // 初回の遭遇戦で基準ダメージを保存し、次の部屋で捕食による上昇を持ち越さない。
    if (!runEncounterBaselineCaptured_) {
        runEncounterBaseContactDamage_ = GetDamage();
        runEncounterBaseBulletDamage_ = bossAttackConfig_.damage;
        runEncounterBaselineCaptured_ = true;
    }
    // 借用先・射撃調整値を保ったまま、死亡・成長・行動の状態を新しい遭遇戦へ戻す。
    runEncounterEnabled_ = true;
    isDead_ = false;
    isExploding_ = false;
    radius_ = 2.0f;
    deathChargeTimer_ = deathEffectTimer_ = damageFeedbackTimer_ = 0.0f;
    enemyLevel_ = 1;
    expEnemyKillCount_ = 0;
    enemyExp_ = 0;
    SetDamage(runEncounterBaseContactDamage_);
    bossAttackConfig_.damage = runEncounterBaseBulletDamage_;
    encounterBaseMaxHp_ = (std::clamp)(hp, 1, 1000000);
    maxHP_ = hp_ = encounterBaseMaxHp_;
    feedingHealBudget_ = encounterBaseMaxHp_ / 2;
    levelingModeActive_ = false;
    currentMoveTargetPosition_ = position;
    velocity_ = dir_ = evadeVec_ = wanderVec_ = wallFollowDir_ = {};
    impactVelocity_ = {};
    steeringDir_ = {1.0f, 0.0f, 0.0f};
    steeringNoise_ = {};
    aiState_ = AIState::Wander;
    attackPower_ = evadePower_ = wanderPower_ = 0.0f;
    isWallFollowing_ = false;
    wallFollowTimer_ = steeringNoiseTimer_ = hesitationTimer_ = 0.0f;
    hesitationCooldown_ = wanderChangeTimer_ = 1.0f;
    fireIntervalTimer_ = 0;
    time_ = 60;
    bulletCooldown_ = 0.5f;
    fireTimer_ = fireInterval_;
    alternatingShotIndex_ = 0;
    worldTransform_.translate = position;
    worldTransform_.rotate = {};
    worldTransform_.scale = baseScale_;
    object_->SetColor(baseColor_);
    object_->SetTransform(worldTransform_);
    object_->Update();
    UpdateHPBar();
}

void Enemy::EnableRival(bool enabled)
{
    rivalEnabled_ = enabled;
    rivalCombat_.Reset();
    rivalDashDirection_ = {0.0f, 1.0f, 0.0f};
    rivalPathDirection_ = {};
    rivalPathTimer_ = rivalDashDistance_ = 0.0f;
    rivalStrafeSign_ = 1.0f;
    velocity_ = {};
    impactVelocity_ = {};
    if (enabled) {
        // ライバル戦ではPlayerを狙い続けるため、通常敵への敵対と捕食対象の探索を止める。
        levelingModeActive_ = false;
        EnemyProgressConfig progress = enemyProgressConfig_;
        progress.expEnemyHostile = progress.levelingModeEnabled = false;
        SetEnemyProgressConfig(progress);
    }
}

Enemy::RivalCombatStatus Enemy::GetRivalCombatStatus() const
{
    RivalCombatStatus status{};
    status.enabled = rivalEnabled_ && runEncounterEnabled_ && !isDead_ && hp_ > 0;
    status.phase2 = rivalCombat_.IsPhaseTwo();
    status.phase = rivalCombat_.GetPhase();
    status.pattern = rivalCombat_.GetPattern();
    status.progress = rivalCombat_.GetProgress();
    status.ammo = rivalCombat_.GetAmmo();
    status.capacity = rivalCombat_.GetCapacity();
    status.shotsFired = rivalCombat_.GetShotsFired();
    status.dashCount = rivalCombat_.GetDashCount();
    status.reloadCount = rivalCombat_.GetReloadCount();
    const float angle = rivalCombat_.GetAimAngle();
    status.direction = {std::cos(angle), std::sin(angle), 0.0f};
    status.dashDirection = rivalDashDirection_;
    status.dashDistance = rivalDashDistance_;
    return status;
}

void Enemy::SelectRivalDashDirection(const myEngine::Vector3& towardPlayer)
{
    const myEngine::Vector3 side{-towardPlayer.y * rivalStrafeSign_, towardPlayer.x * rivalStrafeSign_, 0.0f};
    const bool close = myEngine::Length(player_->GetWorldPosition() - GetWorldPosition()) < 14.0f;
    const myEngine::Vector3 radial = towardPlayer * (close ? -0.55f : 0.35f);
    const std::array<myEngine::Vector3, 6> candidates{
        myEngine::Normalize(side + radial), myEngine::Normalize(-side + radial), side, -side, -towardPlayer, towardPlayer};
    rivalDashDirection_ = candidates.front();
    rivalDashDistance_ = 0.0f;
    // 中央と機体幅の左右の線分で通行を確認し、距離を縮めながら突進先を探す。
    // 通る候補がなければ距離0のままとし、UpdateRivalCombatで突進を終了する。
    for (float scale : {1.0f, 0.70f, 0.40f}) {
        for (const auto& candidate : candidates) {
            const float distance = rivalCombat_.GetDashDistance() * scale;
            if (HasClearMoveRouteToTarget(GetWorldPosition() + candidate * distance)) {
                rivalDashDirection_ = candidate;
                rivalDashDistance_ = distance;
                return;
            }
        }
    }
}

myEngine::Vector3 Enemy::ResolveRivalMove(const myEngine::Vector3& desired, const myEngine::Vector3& towardPlayer, float deltaTime)
{
    rivalPathTimer_ -= deltaTime;
    const myEngine::Vector3 position = GetWorldPosition();
    if (!HasClearMoveRouteToTarget(player_->GetWorldPosition())) {
        if (rivalPathTimer_ <= 0.0f) {
            const auto path = FindPathDirectionToPlayer();
            rivalPathDirection_ = path.value_or(myEngine::Vector3{});
            rivalPathTimer_ = 0.25f;
        }
        if (myEngine::Length(rivalPathDirection_) > 0.001f) {
            return rivalPathDirection_;
        }
    }
    if (HasClearMoveRouteToTarget(position + desired * 3.0f)) {
        return desired;
    }
    const myEngine::Vector3 mirrored =
        towardPlayer * myEngine::Dot(desired, towardPlayer) - (desired - towardPlayer * myEngine::Dot(desired, towardPlayer));
    if (HasClearMoveRouteToTarget(position + mirrored * 3.0f)) {
        rivalStrafeSign_ *= -1.0f;
        return mirrored;
    }
    if (HasClearMoveRouteToTarget(position - towardPlayer * 3.0f)) {
        return -towardPlayer;
    }
    if (HasClearMoveRouteToTarget(position + towardPlayer * 3.0f)) {
        return towardPlayer;
    }
    return {};
}

void Enemy::UpdateRivalCombat(float deltaTime)
{
    if (!player_ || !bulletManager_ || !stage_ || isDead_ || hp_ <= 0 || !std::isfinite(deltaTime) || deltaTime <= 0.0f) {
        velocity_ = {};
        return;
    }
    using Phase = RivalBossCombat::Phase;
    currentMoveTargetPosition_ = player_->GetWorldPosition();
    myEngine::Vector3 toward = currentMoveTargetPosition_ - GetWorldPosition();
    toward.z = 0.0f;
    const float distance = myEngine::Length(toward);
    toward = distance > 0.001f ? toward / distance : myEngine::Vector3{1.0f, 0.0f, 0.0f};
    // Player速度は60FPS基準なので12フレーム先を照準目標にする。
    // 追尾中は照準を更新し、固定後の角度はRivalBossCombatが保持する。
    const myEngine::Vector3 aimTarget = currentMoveTargetPosition_ + player_->GetMove() * 12.0f;
    const myEngine::Vector3 aim = aimTarget - GetWorldPosition();
    bool threat = false;
    if (rivalCombat_.GetPhase() == Phase::Reposition) {
        for (Bullet* bullet : bulletManager_->GetBulletPtrs()) {
            if (!bullet || bullet->IsDead() || bullet->GetCollisionAttribute() != kCollisionAttributePlayerBullet) {
                continue;
            }
            const myEngine::Vector3 relative = bullet->GetWorldPosition() - GetWorldPosition();
            const myEngine::Vector3 speed = bullet->GetMove();
            if (RivalBossCombat::IsIncomingThreat(relative.x, relative.y, speed.x, speed.y, radius_ + bullet->GetRadius() + 0.5f)) {
                threat = true;
                break;
            }
        }
    }
    const Phase previousPhase = rivalCombat_.GetPhase();
    const auto shot = rivalCombat_.Step(deltaTime, HasLineOfSightToPlayer(), std::atan2(aim.y, aim.x),
                                        static_cast<float>(hp_) / static_cast<float>((std::max)(1, maxHP_)), threat);
    const Phase phase = rivalCombat_.GetPhase();
    if (phase == Phase::DashWarning && previousPhase != phase) {
        SelectRivalDashDirection(toward);
    }
    if (phase == Phase::Reposition && previousPhase == Phase::Reload) {
        rivalStrafeSign_ = rivalCombat_.GetStrafeSign();
    }
    if (phase == Phase::Dash) {
        if (rivalDashDistance_ <= 0.05f) {
            rivalCombat_.FinishDash();
            velocity_ = {};
        } else {
            const float frames = (std::max)(0.001f, deltaTime * myEngine::kFixedStepsPerSecond);
            const float speed = (std::min)(rivalCombat_.GetDashSpeed(), rivalDashDistance_ / frames);
            velocity_ = rivalDashDirection_ * speed;
            rivalDashDistance_ = (std::max)(0.0f, rivalDashDistance_ - speed * frames);
        }
    } else if (phase == Phase::Reposition || phase == Phase::Tracking || phase == Phase::Reload) {
        const myEngine::Vector3 side{-toward.y * rivalStrafeSign_, toward.x * rivalStrafeSign_, 0.0f};
        const float desiredDistance = phase == Phase::Reload ? kRivalReloadDistance : kRivalFightDistance;
        const float radial = (std::clamp)((distance - desiredDistance) / kRivalDistanceRange, -kRivalStrafe, 1.0f);
        myEngine::Vector3 desired =
            myEngine::Normalize(side * (phase == Phase::Reload ? kRivalReloadStrafe : kRivalStrafe) + toward * radial);
        desired = ResolveRivalMove(desired, toward, deltaTime);
        const float speed = phase == Phase::Reload ? kRivalReloadSpeed : (rivalCombat_.IsPhaseTwo() ? kRivalPhaseTwoSpeed : kRivalSpeed);
        velocity_ += (desired * speed - velocity_) * (1.0f - std::exp(-kRivalMoveResponse * deltaTime));
    } else {
        // 照準固定・連射・突進予告中は速度を減衰させる。
        // 予告の起点は現在位置を使う一方、固定済みの照準角は行動状態が保持する。
        velocity_ = velocity_ * std::exp(-kRivalStopResponse * deltaTime);
    }
    dir_ = myEngine::NormalizeOr(velocity_, myEngine::Vector3{}, 0.001f);
    worldTransform_.rotate.z = (phase == Phase::Locked || phase == Phase::Volley || phase == Phase::Tracking)
                                   ? rivalCombat_.GetAimAngle()
                                   : std::atan2(toward.y, toward.x);
    if (!shot.fire) {
        return;
    }
    ++shotsFired_;
    AttackParam param{};
    param.bulletCount = 1;
    param.randomSpread = false;
    param.bulletSpeed = kRivalBulletSpeed;
    if (shot.pattern == RivalBossCombat::Pattern::FanBurst) {
        param.bulletSpeed *= kRivalFanSpeedScale;
    }
    param.damage = kRivalBulletDamage;
    // 見た目と速さだけを変える（計画書 p12 の E1。無限の場では遅くして見やすくする）。
    param.bulletSpeed *= rivalBulletSpeedScale_;
    param.bossBullet = true;
    param.bulletRadius = rivalBulletRadius_;
    // ライバルの弾には専用の最低耐久度を適用する。通常AIの弾設定とは別経路。
    param.bulletHp = (std::max)(tankspecial::kBossEnemyBulletHp, bossAttackConfig_.bulletHp);
    param.bulletPenetration = kRivalBulletPenetration;
    param.reflect = param.penetrate = param.canClaimRunResource = false;
    const myEngine::Vector3 base{std::cos(shot.angle), std::sin(shot.angle), 0.0f};
    // 誘導弾（計画書 p12 の E3）：遅く、ゆっくり曲がって自機を追い、決めた秒で消える。扇に広げて撃つ。
    if (shot.pattern == RivalBossCombat::Pattern::Homing) {
        const auto& tuning = rivalCombat_.GetTuning();
        param.bulletSpeed *= tuning.homingSpeed;
        param.homingTarget = player_;
        param.homingTurnDeg = tuning.homingTurn;
        param.bulletLifetime = tuning.homingSeconds;
        const int count = (std::clamp)(tuning.homingCount, 1, kMaxHomingCount);
        for (int i = 0; i < count; ++i) {
            const float offset = (static_cast<float>(i) - static_cast<float>(count - 1) * 0.5f) * kHomingSpacingDeg;
            const myEngine::Vector3 direction = myEngine::RotateXY(base, offset);
            attackController_.FireFromMuzzle(GetWorldPosition() + direction * kRivalMuzzleDistance, direction, param, BulletOwner::kEnemy);
        }
        return;
    }
    for (int i = 0; i < RivalBossCombat::ProjectileCount(shot.pattern); ++i) {
        const myEngine::Vector3 direction =
            myEngine::RotateXY(base, RivalBossCombat::ProjectileOffset(shot.pattern, i, shot.round, rivalCombat_.GetCapacity()));
        attackController_.FireFromMuzzle(GetWorldPosition() + direction * kRivalMuzzleDistance, direction, param, BulletOwner::kEnemy);
    }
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

    UpdateHPBar();
    ApplyDamageFeedback(deltaTime);

    if (rivalEnabled_) {
        // ライバルは移動も発射もUpdateRivalCombatで行う（発射は残弾を消費する）。通常AIの射撃は重ねない。
        UpdateRivalCombat(deltaTime);
    } else {
        Move(deltaTime);
        if (HasLineOfSightToTarget(currentMoveTargetPosition_)) {
            fireTimer_ -= deltaTime;
            if (fireTimer_ <= 0.0f) {
                ShotgunFire();
                fireTimer_ = fireInterval_;
            }
        } else if (fireTimer_ < fireInterval_) {
            // 遮蔽中は発射せず、減っていた待ち時間を最大値へ向けて戻す。
            fireTimer_ += deltaTime;
        }
    }

    // AI速度と追加ノックバックは60FPS基準。秒数を基準フレーム数へ換算して移動量を求める。
    myEngine::Vector3 move = (GetMove() + impactVelocity_) * (deltaTime * myEngine::kFixedStepsPerSecond);
    impactVelocity_ = impactVelocity_ * std::exp(-kKnockbackDamping * deltaTime);
    const float maxStep = 0.35f;
    const int subStepCount = (std::max)(1, static_cast<int>((std::max)(std::abs(move.x), std::abs(move.y)) / maxStep) + 1);
    myEngine::Vector3 stepMove = move / static_cast<float>(subStepCount);
    // 各小刻み移動でXの補正後にYを進める。地形側は位置を補正し、速度停止はここで判断する。
    for (int i = 0; i < subStepCount; ++i) {
        const myEngine::Vector3 before = GetWorldPosition();
        myEngine::Vector3 pos = GetWorldPosition();
        pos.x += stepMove.x;
        SetWorldPosition(pos);
        stage_->ResolveEnemyCollision(*this, myEngine::kX);

        pos = GetWorldPosition();
        pos.y += stepMove.y;
        SetWorldPosition(pos);
        stage_->ResolveEnemyCollision(*this, myEngine::kY);
        if (rivalEnabled_ && rivalCombat_.GetPhase() == RivalBossCombat::Phase::Dash &&
            myEngine::Length(GetWorldPosition() - (before + stepMove)) > kDashBlockedDistance) {
            // 意図した位置と地形補正後の位置が離れたら突進を終了する。
            // 通常突進は再装填、弾への反応による回避突進は位置取りへ戻る。
            rivalCombat_.FinishDash();
            velocity_ = {};
            rivalDashDistance_ = 0.0f;
            break;
        }
    }

    object_->SetTransform(worldTransform_);
    object_->Update();

    if (isExploding_) {
        UpdateParticles(deltaTime);
    }
}

void Enemy::Draw(bool drawBody)
{
    if (drawBody) {
        DrawBodyOnly();
    }
}

void Enemy::DrawBodyOnly()
{
    if (!runEncounterEnabled_) {
        return;
    }
    if (isDead_) {
        if (!isExploding_) {
            return;
        }

        const float progress =
            deathChargeDuration_ > 0.0f ? (std::clamp)(1.0f - deathChargeTimer_ / deathChargeDuration_, 0.0f, 1.0f) : 1.0f;
        const float charge = deathChargeTimer_ > 0.0f ? std::sin(progress * myEngine::kPi) : 0.0f;
        myEngine::Transform chargeTransform = worldTransform_;
        chargeTransform.scale = worldTransform_.scale * (1.0f + charge * kDefeatChargeScale);
        const myEngine::Vector4 savedColor = object_->GetColor();
        const bool savedLighting = object_->IsLightingEnabled();
        object_->SetTransform(chargeTransform);
        object_->SetLighting(false);
        const myEngine::Vector4 dissolveBodyColor{0.72f, 0.08f, 0.035f, savedColor.w};
        object_->SetColor({dissolveBodyColor.x + (1.6f - dissolveBodyColor.x) * charge,
                           dissolveBodyColor.y + (1.6f - dissolveBodyColor.y) * charge,
                           dissolveBodyColor.z + (1.6f - dissolveBodyColor.z) * charge, savedColor.w});
        object_->Update();
        object_->Draw();
        object_->SetTransform(worldTransform_);
        object_->SetColor(savedColor);
        object_->SetLighting(savedLighting);
        object_->Update();
        return;
    }

    if (!isDead_) {
        object_->Draw();
    }
}

void Enemy::ApproachToPlayer(myEngine::Vector3& startPos, myEngine::Vector3& targetPos)
{
    // 自キャラの位置を取得
    myEngine::Vector3 playerPos = player_->GetWorldPosition();
    // 敵キャラのワールド座標を取得
    myEngine::Vector3 enemyPos = GetWorldPosition();

    startPos = enemyPos;
    targetPos = playerPos;
}

myEngine::Vector3 Enemy::GetWorldPosition() const
{
    // ワールド座標を入れる
    myEngine::Vector3 worldPos;
    // ワールド行列の平行移動成分を取得(ワールド座標)
    worldPos.x = worldTransform_.translate.x;
    worldPos.y = worldTransform_.translate.y;
    worldPos.z = worldTransform_.translate.z;

    return worldPos;
}

void Enemy::OnCollision(Collider* other)
{
    if (!runEncounterEnabled_ || isDead_ || hp_ <= 0 || !other) {
        return;
    }

    if (other->GetCollisionAttribute() == kCollisionAttributeExpEnemy) {
        if (!enemyProgressConfig_.expEnemyHostile) {
            return;
        }
        ExpEnemy* expEnemy = ColliderCast<ExpEnemy>(other);
        if (!expEnemy || expEnemy->IsDead() || expEnemy->IsRunResource()) {
            return;
        }
        myEngine::Vector3 dir = worldTransform_.translate - other->GetWorldPosition();
        if (myEngine::Length(dir) > 0.001f) {
            velocity_ += myEngine::Normalize(dir) * kExpEnemyPushSpeed;
        }
        const bool killed = expEnemy->TakeDamageFromEnemy(enemyProgressConfig_.expEnemyContactDamage);
        if (killed) {
            RegisterExpEnemyKill(expEnemy->GetExpValue());
        }
        return;
    }

    // 自機との接触は離れる方向の速度を加える。位置は次のUpdateで進める。
    if (other->GetCollisionAttribute() == kCollisionAttributePlayer) {
        myEngine::Vector3 dir = worldTransform_.translate - other->GetWorldPosition();

        if (myEngine::Length(dir) < 0.001f) {
            return;
        }

        dir = myEngine::Normalize(dir);

        const float knockPower = 0.18f;

        velocity_ += dir * knockPower;
        const float maxKnockSpeed = 0.22f;
        if (myEngine::Length(velocity_) > maxKnockSpeed) {
            velocity_ = myEngine::Normalize(velocity_) * maxKnockSpeed;
        }
    }
    // 全てのダメージ経路で、致死通知中にGameplayを停止する。
    if (other->GetCollisionAttribute() == kCollisionAttributePlayerBullet ||
        other->GetCollisionAttribute() == kCollisionAttributeHostileExpEnemyBullet) {
        TakeDamage(other->GetDamage());
    }
}

void Enemy::TakeDamage(uint32_t amount)
{
    if (!runEncounterEnabled_ || isDead_ || hp_ <= 0 || amount == 0) {
        return;
    }
    // INT_MAXを超える量も含め、縮小変換の前に符号なしのままダメージを比較する。
    hp_ = amount >= static_cast<uint32_t>(hp_) ? 0 : hp_ - static_cast<int>(amount);
    TriggerDamageFeedback();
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
    // AI速度とは別の押し返し速度を加える。行動時計や固定済みの攻撃は中断しない。
    impactVelocity_ += myEngine::Normalize(direction) * ((std::min)(kMaxKnockbackPower, power) * kKnockbackScale);
    if (myEngine::Length(impactVelocity_) > kMaxKnockbackSpeed) {
        impactVelocity_ = myEngine::Normalize(impactVelocity_) * kMaxKnockbackSpeed;
    }
}

void Enemy::TriggerDamageFeedback()
{
    damageFeedbackTimer_ = damageFeedbackDuration_;
}

void Enemy::ApplyDamageFeedback(float deltaTime)
{
    if (damageFeedbackTimer_ > 0.0f) {
        damageFeedbackTimer_ = (std::max)(0.0f, damageFeedbackTimer_ - deltaTime);
    }

    const float t = damageFeedbackDuration_ > 0.0f ? damageFeedbackTimer_ / damageFeedbackDuration_ : 0.0f;

    const float impact = t * t;

    worldTransform_.scale = baseScale_ * (1.0f + impact * kHitScale);

    object_->SetColor(myEngine::LerpColor(baseColor_, {1.0f, 1.0f, 1.0f, baseColor_.w}, (std::min)(1.0f, impact * kHitWhite)));
}

void Enemy::AIStateMovePower()
{
    switch (aiState_) {
    case AIState::Attack:
        attackPower_ = 1.0f;
        evadePower_ = 0.9f;
        wanderPower_ = 0.1f;
        break;

    case AIState::Wander:
        attackPower_ = 0.3f;
        evadePower_ = 1.2f;
        wanderPower_ = 0.5f;
        break;

    case AIState::Evade:
        attackPower_ = 0.1f;
        evadePower_ = 3.0f;
        wanderPower_ = 0.3f;
        break;
    }
}

void Enemy::Move(float deltaTime)
{
    if (!runEncounterEnabled_ || isDead_ || hp_ <= 0) {
        velocity_ = {};
        return;
    }

    UpdateAIState();

    AIStateMovePower();

    const myEngine::Vector3 moveTargetPos = ResolveMoveTargetPosition();
    currentMoveTargetPosition_ = moveTargetPos;
    myEngine::Vector3 toTarget = moveTargetPos - GetWorldPosition();
    toTarget.z = 0.0f;
    myEngine::Vector3 attackVec =
        myEngine::Length(toTarget) > 0.001f ? myEngine::Normalize(toTarget) * attackPower_ : myEngine::Vector3{0.0f, 0.0f, 0.0f};
    std::optional<myEngine::Vector3> pathDir = FindPathDirectionToTarget(moveTargetPos);

    if (pathDir) {
        attackVec = *pathDir * 1.7f;
        wanderVec_ = {0.0f, 0.0f, 0.0f};
    } else {
        wanderChangeTimer_ -= deltaTime;
        if (wanderChangeTimer_ <= 0.0f) {
            wanderVec_ = RandomDirection() * wanderPower_ * kWanderScale;
            wanderChangeTimer_ = kWanderSeconds;
        }
    }

    evadeVec_ = EvadeBullets() * evadePower_ * kEvadeScale;
    dir_ = attackVec + evadeVec_ + wanderVec_;

    if (myEngine::Length(dir_) > 0.0001f) {
        dir_ = myEngine::Normalize(dir_);
    } else {
        dir_ = {0, 0, 0};
    }

    dir_.z = 0.0f;
    dir_ = ApplyHumanLikeSteering(dir_, pathDir.has_value(), deltaTime);

    RotateTowardTarget(moveTargetPos, deltaTime);

    const float speed = pathDir ? kPathSpeed : maxSpeed_;
    myEngine::Vector3 targetVelocity = dir_ * speed;
    velocity_ += (targetVelocity - velocity_) * kMoveBlend * (deltaTime * myEngine::kFixedStepsPerSecond);
}

void Enemy::RotateTowardTarget(const myEngine::Vector3& targetPos, float deltaTime)
{
    myEngine::Vector3 toTarget = targetPos - GetWorldPosition();
    toTarget.z = 0.0f;
    if (myEngine::Length(toTarget) < 0.001f) {
        return;
    }

    // 短い側の角度差（ラジアン）を使い、180度の旋回に必要な秒数から1回の上限を求める。
    const float targetAngle = std::atan2(toTarget.y, toTarget.x);
    const float currentAngle = worldTransform_.rotate.z;
    const float angleDiff = NormalizeAngleRad(targetAngle - currentAngle);
    const float halfTurnSeconds = (std::max)(kMinAimTurnSeconds, enemyProgressConfig_.aimTurnHalfSeconds);
    const float maxStep = myEngine::kPi * (deltaTime / halfTurnSeconds);
    const float step = (std::clamp)(angleDiff, -maxStep, maxStep);
    worldTransform_.rotate.z = NormalizeAngleRad(currentAngle + step);
    object_->SetRotate(worldTransform_.rotate);
}

myEngine::Vector3 Enemy::ApplyHumanLikeSteering(const myEngine::Vector3& desiredDir, bool usingPath, float deltaTime)
{
    if (myEngine::Length(desiredDir) < 0.001f) {
        return desiredDir;
    }

    steeringNoiseTimer_ -= deltaTime;
    if (steeringNoiseTimer_ <= 0.0f) {
        myEngine::Vector3 side = {-desiredDir.y, desiredDir.x, 0.0f};
        float noisePower = usingPath ? myEngine::Rand(-kPathNoise, kPathNoise) : myEngine::Rand(-kFreeNoise, kFreeNoise);
        steeringNoise_ = side * noisePower;
        steeringNoiseTimer_ = myEngine::Rand(0.25f, 0.75f);
    }

    hesitationCooldown_ -= deltaTime;
    if (hesitationCooldown_ <= 0.0f && usingPath && myEngine::Rand(0.0f, 1.0f) < kHesitationChance) {
        hesitationTimer_ = myEngine::Rand(0.08f, 0.18f);
        hesitationCooldown_ = myEngine::Rand(1.2f, 2.6f);
    }

    float response = usingPath ? 0.10f : 0.16f;
    myEngine::Vector3 targetDir = desiredDir + steeringNoise_;
    if (myEngine::Length(targetDir) > 0.001f) {
        targetDir = myEngine::Normalize(targetDir);
    }

    steeringDir_ += (targetDir - steeringDir_) * response * (deltaTime * myEngine::kFixedStepsPerSecond);
    if (myEngine::Length(steeringDir_) > 0.001f) {
        steeringDir_ = myEngine::Normalize(steeringDir_);
    } else {
        steeringDir_ = targetDir;
    }

    if (hesitationTimer_ > 0.0f) {
        hesitationTimer_ -= deltaTime;
        return steeringDir_ * kHesitationSpeedScale;
    }

    return steeringDir_;
}

std::optional<myEngine::Vector3> Enemy::FindPathDirectionToPlayer()
{
    return FindPathDirectionToTarget(player_->GetWorldPosition());
}

myEngine::Vector3 Enemy::ResolveMoveTargetPosition()
{
    if (!player_) {
        levelingModeActive_ = false;
        return GetWorldPosition();
    }

    const myEngine::Vector3 playerPos = player_->GetWorldPosition();
    if (!enemyProgressConfig_.expEnemyHostile || !enemyProgressConfig_.levelingModeEnabled || !enemyManager_) {
        levelingModeActive_ = false;
        return playerPos;
    }

    const float playerDistance = myEngine::Length(playerPos - GetWorldPosition());
    if (levelingModeActive_) {
        if (playerDistance <= enemyProgressConfig_.levelingExitPlayerDistance) {
            levelingModeActive_ = false;
            return playerPos;
        }
    } else if (playerDistance >= enemyProgressConfig_.levelingEnterPlayerDistance) {
        levelingModeActive_ = true;
    }

    if (!levelingModeActive_) {
        return playerPos;
    }

    ExpEnemy* target = enemyManager_->FindNearestEnemy(GetWorldPosition(), enemyProgressConfig_.levelingSearchRadius);
    if (!target) {
        levelingModeActive_ = false;
        return playerPos;
    }

    return target->GetWorldPosition();
}

std::optional<myEngine::Vector3> Enemy::FindPathDirectionToTarget(const myEngine::Vector3& targetPos)
{
    if (!stage_ || HasClearMoveRouteToTarget(targetPos)) {
        return std::nullopt;
    }

    std::optional<MapIndex> startOpt = WorldToMapIndex(GetWorldPosition());
    std::optional<MapIndex> goalOpt = WorldToMapIndex(targetPos);
    if (!startOpt || !goalOpt) {
        return std::nullopt;
    }

    const MapIndex start = FindNearestPathPassableCell(*startOpt);
    const MapIndex goal = FindNearestPathPassableCell(*goalOpt);
    const int width = static_cast<int>(MapChip::kNumBlockHorizontal);
    const int height = static_cast<int>(MapChip::kNumBlockVirtical);
    const int nodeCount = width * height;
    auto toId = [width](const MapIndex& p) {
        return p.y * width + p.x;
    };
    auto heuristic = [](const MapIndex& a, const MapIndex& b) {
        return std::abs(a.x - b.x) + std::abs(a.y - b.y);
    };

    /// @brief 探索セルの一次元IDと、到達コストに推定残距離を足した優先度を保持する。
    struct QueueNode {
        int id = 0;
        int f = 0;

        /// @brief 探索優先度fを比較する。キューでは小さいfの候補を先に取り出す。
        bool operator>(const QueueNode& other) const
        {
            return f > other.f;
        }
    };

    std::vector<int> cameFrom(nodeCount, -1);
    std::vector<int> cost(nodeCount, std::numeric_limits<int>::max());
    std::priority_queue<QueueNode, std::vector<QueueNode>, std::greater<QueueNode>> open;

    const int startId = toId(start);
    const int goalId = toId(goal);
    cost[startId] = 0;
    open.push({startId, heuristic(start, goal)});

    // 8近傍を探索する。斜め移動は隣の縦横セルも通れる場合に限り、角をすり抜けない。
    const std::array<MapIndex, 8> dirs = {MapIndex{1, 0}, MapIndex{-1, 0}, MapIndex{0, 1},  MapIndex{0, -1},
                                          MapIndex{1, 1}, MapIndex{1, -1}, MapIndex{-1, 1}, MapIndex{-1, -1}};

    while (!open.empty()) {
        QueueNode current = open.top();
        open.pop();
        if (current.id == goalId) {
            break;
        }

        MapIndex currentPos{current.id % width, current.id / width};
        for (const MapIndex& d : dirs) {
            MapIndex next{currentPos.x + d.x, currentPos.y + d.y};
            if (next.x < 0 || next.y < 0 || next.x >= width || next.y >= height) {
                continue;
            }
            if (!IsPathPassableCell(next.x, next.y) && toId(next) != goalId) {
                continue;
            }
            if (d.x != 0 && d.y != 0 &&
                (!IsPathPassableCell(currentPos.x + d.x, currentPos.y) || !IsPathPassableCell(currentPos.x, currentPos.y + d.y))) {
                continue;
            }

            const int nextId = toId(next);
            const int moveCost = (d.x != 0 && d.y != 0) ? 14 : 10;
            const int newCost = cost[current.id] + moveCost;
            if (newCost >= cost[nextId]) {
                continue;
            }

            cost[nextId] = newCost;
            cameFrom[nextId] = current.id;
            open.push({nextId, newCost + heuristic(next, goal) * 10});
        }
    }

    if (cameFrom[goalId] < 0) {
        return std::nullopt;
    }

    int currentId = goalId;
    int previousId = goalId;
    while (cameFrom[currentId] >= 0 && cameFrom[currentId] != startId) {
        currentId = cameFrom[currentId];
        previousId = currentId;
    }

    if (cameFrom[currentId] == startId) {
        previousId = currentId;
    }

    MapIndex next{previousId % width, previousId / width};
    myEngine::Vector3 waypoint = MapIndexToWorld(next);
    myEngine::Vector3 toWaypoint = waypoint - GetWorldPosition();
    toWaypoint.z = 0.0f;
    if (myEngine::Length(toWaypoint) < 0.1f) {
        return std::nullopt;
    }
    return myEngine::Normalize(toWaypoint);
}

std::optional<Enemy::MapIndex> Enemy::WorldToMapIndex(const myEngine::Vector3& pos) const
{
    // blocks_[y][x]に対応させる。列は右向き、CSVの行は下向きなのでワールドYを反転する。
    const int x = static_cast<int>(std::round(pos.x / MapChip::kBlockWidth));
    const int y = static_cast<int>(MapChip::kNumBlockVirtical - 1 - std::round(pos.y / MapChip::kBlockHeight));
    if (x < 0 || y < 0 || x >= static_cast<int>(MapChip::kNumBlockHorizontal) || y >= static_cast<int>(MapChip::kNumBlockVirtical)) {
        return std::nullopt;
    }
    return MapIndex{x, y};
}

myEngine::Vector3 Enemy::MapIndexToWorld(const MapIndex& index) const
{
    return {MapChip::kBlockWidth * static_cast<float>(index.x),
            MapChip::kBlockHeight * static_cast<float>(MapChip::kNumBlockVirtical - 1 - index.y), 0.0f};
}

bool Enemy::IsPassableCell(int x, int y) const
{
    if (!stage_) {
        return true;
    }
    if (x <= 0 || y <= 0 || x >= static_cast<int>(MapChip::kNumBlockHorizontal) - 1 ||
        y >= static_cast<int>(MapChip::kNumBlockVirtical) - 1) {
        return false;
    }

    const auto& blocks = stage_->GetBlocks();
    if (y < 0 || y >= static_cast<int>(blocks.size()) || x < 0 || x >= static_cast<int>(blocks[y].size())) {
        return false;
    }

    return !blocks[y][x].isActive;
}

bool Enemy::IsPathPassableCell(int x, int y) const
{
    // 機体半幅を覆うセル数へ切り上げ、周辺の正方形領域も空いていることを求める。
    const int clearance = static_cast<int>(std::ceil((kWidth * 0.5f) / MapChip::kBlockWidth));
    for (int offsetY = -clearance; offsetY <= clearance; ++offsetY) {
        for (int offsetX = -clearance; offsetX <= clearance; ++offsetX) {
            if (!IsPassableCell(x + offsetX, y + offsetY)) {
                return false;
            }
        }
    }
    return true;
}

Enemy::MapIndex Enemy::FindNearestPathPassableCell(const MapIndex& base) const
{
    if (IsPathPassableCell(base.x, base.y)) {
        return base;
    }

    const int width = static_cast<int>(MapChip::kNumBlockHorizontal);
    const int height = static_cast<int>(MapChip::kNumBlockVirtical);
    for (int radius = 1; radius < 8; ++radius) {
        MapIndex best = base;
        float bestDistance = std::numeric_limits<float>::max();
        for (int y = base.y - radius; y <= base.y + radius; ++y) {
            for (int x = base.x - radius; x <= base.x + radius; ++x) {
                if (x < 0 || y < 0 || x >= width || y >= height || !IsPathPassableCell(x, y)) {
                    continue;
                }
                myEngine::Vector3 candidateWorld = MapIndexToWorld({x, y});
                float distance = myEngine::Length(candidateWorld - MapIndexToWorld(base));
                if (distance < bestDistance) {
                    bestDistance = distance;
                    best = {x, y};
                }
            }
        }
        if (bestDistance < std::numeric_limits<float>::max()) {
            return best;
        }
    }

    return base;
}

bool Enemy::HasClearMoveRouteToPlayer() const
{
    return HasClearMoveRouteToTarget(player_->GetWorldPosition());
}

bool Enemy::HasClearMoveRouteToTarget(const myEngine::Vector3& targetPos) const
{
    if (!stage_) {
        return false;
    }

    const myEngine::Vector3 enemyPos = GetWorldPosition();
    myEngine::Vector3 toTarget = targetPos - enemyPos;
    toTarget.z = 0.0f;
    const float distance = myEngine::Length(toTarget);
    if (distance < 0.001f) {
        return true;
    }

    myEngine::Vector3 normal = myEngine::Normalize(toTarget);
    myEngine::Vector3 side = {-normal.y, normal.x, 0.0f};
    const float halfWidth = kWidth * 0.5f + 0.25f;
    // 中央と左右の線分で機体幅の通行を近似する。線分AABB判定は端点の接触も含む。
    const std::array<myEngine::Vector3, 3> origins = {enemyPos, enemyPos + side * halfWidth, enemyPos - side * halfWidth};

    for (const myEngine::Vector3& origin : origins) {
        myEngine::Segment ray;
        ray.origin = origin;
        ray.diff = toTarget;

        for (const auto& row : stage_->GetBlocks()) {
            for (const Block& block : row) {
                if (!block.isActive) {
                    continue;
                }
                if (myEngine::IsCollision(block.aabb, ray)) {
                    return false;
                }
            }
        }
    }

    return true;
}

myEngine::Vector3 Enemy::RandomDirection()
{
    return myEngine::Rand(myEngine::Vector3(-0.2f, -0.2f, 0.0f), myEngine::Vector3(0.2f, 0.2f, 0.5f));
}

myEngine::Vector3 Enemy::EvadeBullets()
{
    myEngine::Vector3 evade(0, 0, 0);

    for (Bullet* bullet : bulletManager_->GetBulletPtrs()) {
        // 敵の弾は無視
        if (bullet->GetCollisionAttribute() == kCollisionAttributeEnemyBullet) {
            continue;
        }

        myEngine::Vector3 toBullet = bullet->GetWorldPosition() - GetWorldPosition();
        float dist = myEngine::Length(toBullet);

        const float kEvadeRadius = 10.0f;
        if (dist < kEvadeRadius) {
            toBullet *= -1.0f;
            myEngine::Vector3 dir = myEngine::Normalize(toBullet);
            float power = (kEvadeRadius - dist) / kEvadeRadius;

            evade += dir * power * kEvadePower;
        }
    }

    return evade;
}

void Enemy::UpdateAIState()
{
    myEngine::Vector3 toPlayer = player_->GetWorldPosition() - GetWorldPosition();
    float dist = myEngine::Length(toPlayer);

    // 敵弾属性だけを除き、決めた距離より近くの弾を回避のきっかけにする。接近速度や死亡は検査しない。
    bool bulletDanger = false;
    for (Bullet* bullet : bulletManager_->GetBulletPtrs()) {
        // 敵の弾は無視
        if (bullet->GetCollisionAttribute() == kCollisionAttributeEnemyBullet) {
            continue;
        }

        float distB = myEngine::Length(bullet->GetWorldPosition() - GetWorldPosition());
        if (distB < kBulletDangerDistance) {
            bulletDanger = true;
            break;
        }
    }

    // ① 弾が危険 → Evade 強制
    if (bulletDanger) {
        aiState_ = AIState::Evade;
        return;
    }

    // ② 距離による切り替え
    if (dist > kWanderDistance) {
        aiState_ = AIState::Wander; // 遠い → 探しながら徘徊
    } else if (dist > kEvadeDistance) {
        aiState_ = AIState::Attack; // 中距離 → 攻撃に近づく
    } else {
        aiState_ = AIState::Evade; // 近すぎる → 逃げる
    }
}

myEngine::AABB Enemy::GetAABB()
{
    return myEngine::MakeAABB(GetWorldPosition(), kWidth, kHeight);
}

myEngine::Segment Enemy::MakeForwardRay(float length) const
{
    myEngine::Segment seg;
    seg.origin = GetWorldPosition();

    myEngine::Vector3 forward = dir_;
    if (myEngine::Length(forward) < 0.001f) {
        forward = {1, 0, 0}; // 保険
    }

    forward = myEngine::Normalize(forward);

    seg.diff = forward * length; // 線分の差分

    return seg;
}

bool Enemy::IsBlockNearByRay()
{
    const float kRayLength = 3.0f;

    myEngine::Segment ray = MakeForwardRay(kRayLength);

    for (const auto& row : stage_->GetBlocks()) {
        for (const Block& block : row) {
            if (!block.isActive) {
                continue;
            }

            if (myEngine::IsCollision(block.aabb, ray)) {
                return true;
            }
        }
    }

    return false;
}

myEngine::Vector3 Enemy::WallAvoidByRay()
{
    myEngine::Vector3 avoid(0, 0, 0);

    if (myEngine::Length(dir_) < 0.001f) {
        return avoid;
    }

    myEngine::Vector3 forward = myEngine::Normalize(dir_);

    if (IsBlockNearByRay() && !isWallFollowing_) {
        myEngine::Vector3 left(-forward.y, forward.x, 0);
        myEngine::Vector3 right(forward.y, -forward.x, 0);

        float leftScore = ScoreDir(left);
        float rightScore = ScoreDir(right);

        isWallFollowing_ = true;
        wallFollowTimer_ = kWallFollowSeconds; // この時間は壁沿い優先
        wallFollowDir_ = (leftScore < rightScore) ? left : right;

        // 正面ブレーキ
        avoid += -forward * kWallBrake;

        // 横へ逃がす（壁沿い移動）
        myEngine::Vector3 side(-forward.y, forward.x, 0.0f);
        avoid += side * 1.0f;
    }

    return avoid;
}

float Enemy::ScoreDir(const myEngine::Vector3& dir)
{
    myEngine::Vector3 futurePos = GetWorldPosition() + dir * 3.0f;
    return myEngine::Length(player_->GetWorldPosition() - futurePos);
}

myEngine::Segment Enemy::MakeRayToPlayer() const
{
    myEngine::Segment seg;
    seg.origin = GetWorldPosition();

    myEngine::Vector3 toPlayer = player_->GetWorldPosition() - seg.origin;
    seg.diff = toPlayer; // プレイヤーまで

    return seg;
}

bool Enemy::HitPlayerByRay(const myEngine::Segment& ray)
{
    myEngine::Sphere playerSphere;
    playerSphere.center = player_->GetWorldPosition();
    playerSphere.radius = player_->GetRadius();

    return myEngine::IsCollision(ray, playerSphere);
}

bool Enemy::HasLineOfSightToPlayer() const
{
    return HasLineOfSightToTarget(player_->GetWorldPosition());
}

bool Enemy::HasLineOfSightToTarget(const myEngine::Vector3& targetPos) const
{
    if (!stage_) {
        return false;
    }

    myEngine::Segment ray;
    ray.origin = GetWorldPosition();
    ray.diff = targetPos - ray.origin;

    float targetDist = myEngine::Length(ray.diff);
    if (targetDist < 0.001f) {
        return false;
    }

    // 手前に壁がある？
    for (const auto& row : stage_->GetBlocks()) {
        for (const Block& block : row) {
            if (!block.isActive) {
                continue;
            }

            if (myEngine::IsCollision(block.aabb, ray)) {
                // 交点までの距離ではなくブロック中心を比べる近似。目標より中心が遠いブロックは遮蔽にしない。
                float blockDist = myEngine::Length((block.aabb.max + block.aabb.min) / 2.0f - ray.origin);

                if (blockDist < targetDist) {
                    return false; // 壁に遮られている
                }
            }
        }
    }

    return true; // 視線が通っている
}

void Enemy::Die()
{
    if (!runEncounterEnabled_ || isDead_) {
        return;
    }

    isDead_ = true;
    hp_ = 0;
    velocity_ = dir_ = impactVelocity_ = {};
    rivalDashDistance_ = 0.0f;
    levelingModeActive_ = false;
    isExploding_ = true;

    SpawnParticles();

    radius_ = 0.0f;
}

bool Enemy::IsFinished()
{
    if (isDead_ && !isExploding_) {
        return true;
    }
    return false;
}

void Enemy::UpdateDefeatPresentation(float deltaTime)
{
    if (!runEncounterEnabled_) {
        return;
    }
    if (isExploding_) {
        UpdateParticles((std::max)(0.0f, deltaTime));
    }
}

void Enemy::SpawnParticles()
{
    myEngine::Vector3 center = GetWorldPosition();
    myEngine::ParticleManager::GetInstance()->EmitNeonDeathEffect(center, {1.55f, 0.22f, 0.48f, 1.0f}, {1.30f, 0.92f, 0.18f, 0.0f}, 1.35f);
    deathChargeTimer_ = deathChargeDuration_;
    deathEffectTimer_ = 2.0f;
}

void Enemy::UpdateParticles(float deltaTime)
{
    deathChargeTimer_ = (std::max)(0.0f, deathChargeTimer_ - deltaTime);
    deathEffectTimer_ -= deltaTime;
    if (deathEffectTimer_ <= 0.0f) {
        isExploding_ = false;
    }
}

void Enemy::UpdateHPBar()
{
    myEngine::Vector3 enemyPos = GetWorldPosition();
    myEngine::Vector3 barOffset = {-2.0f, -2.5f, 0.0f}; // ボスの位置を基準に左下へ配置

    // 背景の更新
    hpBarBGTransform_.translate = enemyPos + barOffset;
    hpBarBG_->SetTransform(hpBarBGTransform_);
    hpBarBG_->Update();

    // ゲージ中身の更新
    float hpPercent = (float)hp_ / (float)maxHP_;
    hpBarFillTransform_.translate = enemyPos + barOffset;
    // XスケールだけHP割合にする
    hpBarFillTransform_.scale.x = 1.0f * hpPercent;

    // 位置は背景と同じ中心を保つ。左端を固定する位置補正は行わない。

    hpBarFill_->SetTransform(hpBarFillTransform_);
    hpBarFill_->Update();
}

void Enemy::HPBarDraw()
{
    if (runEncounterEnabled_ && !isDead_) {
        hpBarBG_->Draw();
        hpBarFill_->Draw();
    }
}
