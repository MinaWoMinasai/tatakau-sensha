#include "Player.h"
#include "Calculation.h"
#include "CollisionConfig.h"
#include "Stage.h"
#include "StartupTrace.h"
#include "game/enemy/actor/Enemy.h"
#include "game/exp/ExpEnemy.h"
#include "game/player/PlayerMovement.h"
#include <cmath>

namespace {
constexpr float kBodySize = 1.6f;
constexpr float kMinMoveInput = 0.05f;
constexpr float kMinDashInput = 0.01f;

// 移動（加速と、ブレーキ）。
constexpr float kAcceleration = 2.5f;
constexpr float kDeceleration = 3.5f;

// ダッシュ。体当たりの威力は「弾の威力 × 倍率 + 体の威力」。
constexpr float kDashStaminaCost = 1.0f;
constexpr float kRunDashSpeedScale = 1.85f;
constexpr float kDashImpactBulletScale = 2.5f;
constexpr float kDashImpactSlowdown = 0.72f;

// 触れたときの押し戻し。速さは60FPS基準の1フレームあたり。
constexpr float kKnockback = 0.15f;
constexpr float kMaxKnockbackSpeed = 0.20f;
constexpr float kMaxDashKnockbackSpeed = 0.32f;

// EMP妨害。
constexpr float kEmpJammerSeconds = 2.5f;
constexpr float kJammedStaminaScale = 0.6f;

// 起爆した次の更新で消えるよう、待ち時間に足す秒。
constexpr float kExplosionLinger = 0.02f;

/// @brief 死因に出す、経験値の敵の名前。
const char* NameOf(const ExpEnemy& enemy)
{
    switch (enemy.GetSurvivorRole()) {
    case ExpEnemy::SurvivorRole::Healer:
        return "回復する四角";
    case ExpEnemy::SurvivorRole::Warper:
        return "ワープする五角";
    case ExpEnemy::SurvivorRole::MineLayer:
        return "地雷をまく三角";
    case ExpEnemy::SurvivorRole::Mine:
        return "地雷";
    default:
        break;
    }
    switch (enemy.GetType()) {
    case ExpEnemyType::Triangle:
        return "三角";
    case ExpEnemyType::Square:
        return enemy.IsLarge() ? "重い四角" : "四角";
    case ExpEnemyType::Pentagon:
        return enemy.IsLarge() ? "大五角" : "五角";
    default:
        return "敵戦車";
    }
}

/// @brief 死因に出す、当たった相手の名前。
const char* NameOf(const Collider& other)
{
    if (other.GetCollisionAttribute() == kCollisionAttributeEnemyBullet) {
        return "敵の弾";
    }
    if (const auto* enemy = ColliderCast<const ExpEnemy>(&other)) {
        return NameOf(*enemy);
    }
    return ColliderCast<const Enemy>(&other) ? "ボス" : "敵";
}

bool IsHostile(const Collider& other)
{
    const uint32_t attribute = other.GetCollisionAttribute();
    return attribute == kCollisionAttributeEnemy || attribute == kCollisionAttributeExpEnemy || attribute == kCollisionAttributeEnemyBullet;
}
} // namespace

void Player::Initialize(myEngine::Object3d* body, const myEngine::Vector3& position)
{
    myEngine::StartupTrace::Scope scope("Player.Initialize");
    controls_.Initialize();
    worldTransform_ = myEngine::InitWorldTransform();
    look_.Initialize(body);
    look_.RebuildBarrels(weapons_.GetMainGun().barrels);
    SetWorldPosition(position);
    PlaceBarrels();

    SetCollisionAttribute(kCollisionAttributePlayer);
    SetCollisionMask(kCollisionAttributeEnemy | kCollisionAttributeExpEnemy | kCollisionAttributeEnemyBullet);
    SetDamage(static_cast<uint32_t>(stats_.bodyDamage));
}

void Player::Update(myEngine::Camera* camera, Stage& stage, float deltaTime)
{
    lastDeltaTime_ = deltaTime;
    controls_.UpdateRelease();
    empJammerTimer_ = (std::max)(0.0f, empJammerTimer_ - deltaTime);
    vitality_.Update(deltaTime);

    // ダッシュの前に現在の方向を読む。新たに押した移動キーで
    // 次のフレームではなく即座に加速の向きを変えるため。
    moveInput_ = controls_.ReadMove();
    UpdateAim(camera);
    UpdateDash(deltaTime);
    UpdateMovement(stage, deltaTime);

    look_.UpdateTrail(!isDead_ && !IsDashing() && HasMovementInput(), GetWorldPosition(), velocity_, deltaTime);
    look_.PlaceBody(worldTransform_);
    weapons_.UpdateBarrelKicks(deltaTime);
    PlaceBarrels();

    if (!isDead_) {
        UpdateWeapons(deltaTime);
        weapons_.SteerBullets(runModifiers_, empJammerTimer_ > 0.0f, deltaTime);
    }
    look_.UpdateDefeat(deltaTime);
}

void Player::UpdateAim(myEngine::Camera* camera)
{
    direction_ = controls_.ReadAim(camera, GetWorldPosition(), direction_, moveInput_);
    worldTransform_.rotate.z = std::atan2(direction_.y, direction_.x);
}

void Player::UpdateDash(float deltaTime)
{
    dash_.Update(deltaTime);
    if (controls_.ConsumeDash(weapons_.GetMainGun().railCharge) && dash_.CanStart() && stats_.stamina >= kDashStaminaCost) {
        const myEngine::Vector3 toward = myEngine::NormalizeOr(moveInput_, direction_, kMinDashInput);
        if (myEngine::Length(toward) >= kMinDashInput) {
            // ランではダッシュを速くする。
            const float speed = PlayerDash::kSpeed * (runModifiers_.enabled ? kRunDashSpeedScale : 1.0f);
            velocity_ = {TankDashMomentum(velocity_.x, toward.x, speed), TankDashMomentum(velocity_.y, toward.y, speed), 0.0f};
            dash_.Start();
            stats_.stamina -= kDashStaminaCost;
        }
    }
    if (!IsDashing()) {
        const float recovery = stats_.staminaRecovery * deltaTime * (empJammerTimer_ > 0.0f ? kJammedStaminaScale : 1.0f);
        stats_.stamina = (std::min)(stats_.maxStamina, stats_.stamina + recovery);
    }
}

void Player::UpdateMovement(Stage& stage, float deltaTime)
{
    PlayerMovementInput input{};
    input.direction = moveInput_;
    input.velocity = velocity_;
    input.moveSpeed = stats_.moveSpeed * moveScale_;
    input.acceleration = kAcceleration;
    input.deceleration = kDeceleration;
    input.deltaTime = deltaTime;
    input.runEnabled = runModifiers_.enabled;
    input.dashing = IsDashing();
    input.railHeld = weapons_.IsRailHeld();
    const PlayerMovementStep step = CalculatePlayerMovement(input);
    moveInput_ = step.direction;
    velocity_ = step.velocity;
    // 衝突解決の順番を保つ: 各サブステップでX、次にYを適用する。
    for (int i = 0; i < step.subStepCount; ++i) {
        SetWorldPosition(GetWorldPosition() + myEngine::Vector3{step.stepMove.x, 0.0f, 0.0f});
        stage.ResolvePlayerCollision(*this, myEngine::kX);
        SetWorldPosition(GetWorldPosition() + myEngine::Vector3{0.0f, step.stepMove.y, 0.0f});
        stage.ResolvePlayerCollision(*this, myEngine::kY);
    }
}

void Player::UpdateWeapons(float deltaTime)
{
    // 部屋移動後の入力解除待ちでは、射撃だけでなく発射間隔の時計も進めない。
    if (!controls_.IsWaitingForRelease()) {
        velocity_ += weapons_.Update(MakeCarrier(), controls_.ReadTrigger(), deltaTime);
    }
}

void Player::SetWorldPosition(const myEngine::Vector3& pos)
{
    worldTransform_.translate = pos;
    look_.PlaceBody(worldTransform_);
}

myEngine::AABB Player::GetAABB() const
{
    return myEngine::MakeAABB(GetWorldPosition(), kBodySize, kBodySize);
}

bool Player::HasMovementInput() const
{
    return myEngine::Length(moveInput_) > kMinMoveInput;
}

void Player::OnCollision(Collider* other)
{
    if (const auto* resource = ColliderCast<const ExpEnemy>(other); resource && resource->IsRunResource()) {
        return;
    }
    const bool bullet = other->GetCollisionAttribute() == kCollisionAttributeEnemyBullet;
    if (bullet && vitality_.IsInvincible() && !IsDashing()) {
        // 無敵中に敵の弾を受けてもノックバックしない
        return;
    }
    const myEngine::Vector3 away = GetWorldPosition() - other->GetWorldPosition();
    if (myEngine::Length(away) < 0.0001f) {
        // 押し戻す方向が定まらない場合は、後続の被ダメージ処理にも進まない。
        return;
    }
    // 被弾の決まりがあれば、敵に触れたときの押し戻しを設定で弱める（重なりは敵の側が離れて解く）。
    const PlayerVitality::DamageRules& rules = vitality_.GetDamageRules();
    const float scale = rules.enabled && !bullet ? rules.contactKnockback : 1.0f;
    velocity_ += myEngine::Normalize(away) * kKnockback * scale * (lastDeltaTime_ * myEngine::kFixedStepsPerSecond);
    const float maxSpeed = IsDashing() ? kMaxDashKnockbackSpeed : kMaxKnockbackSpeed;
    if (myEngine::Length(velocity_) > maxSpeed) {
        velocity_ = myEngine::Normalize(velocity_) * maxSpeed;
    }
    if (IsHostile(*other)) {
        TakeDamage({.amount = other->GetDamage(), .source = other->GetCollisionId(), .name = NameOf(*other)});
    }
}

bool Player::TryDashImpact(Collider* target)
{
    if (isDead_) {
        return false;
    }
    const float damage = std::round(stats_.bulletDamage * kDashImpactBulletScale + stats_.bodyDamage);
    const PlayerDash::Impact impact =
        dash_.TryImpact(target, GetWorldPosition(), velocity_, static_cast<uint32_t>((std::max)(1.0f, damage)));
    if (impact == PlayerDash::Impact::Hit) {
        velocity_ = velocity_ * kDashImpactSlowdown;
    }
    return impact != PlayerDash::Impact::None;
}

void Player::TakeDamage(const PlayerVitality::Hit& hit)
{
    if (isDead_) {
        return;
    }
    vitality_.TakeDamage(hit);
    if (vitality_.GetHp() <= 0) {
        Die();
    }
}

void Player::Die()
{
    // 生成済みの弾はここでは消去しない。弾の消去はBulletManager側で行う。
    isDead_ = true;
    look_.StartDefeat(GetWorldPosition());
}

float Player::GetEmpRatio() const
{
    return empJammerTimer_ / kEmpJammerSeconds;
}

void Player::ApplyEmpJammer()
{
    empJammerTimer_ = tankspecial::EmpDuration(empJammerTimer_, kEmpJammerSeconds);
}

void Player::ApplyBalanceConfig(const BalanceConfig& config)
{
    baseStats_.reloadSpeed = config.reloadSpeed;
    baseStats_.bulletDamage = config.bulletDamage;
    baseStats_.bulletSpeed = config.bulletSpeed;
    baseStats_.moveSpeed = config.moveSpeed;
    baseStats_.staminaRecovery = (std::max)(0.0f, config.staminaRecovery);
    baseStats_.maxStamina = config.maxStamina;
    baseStats_.bodyDamage = static_cast<float>((std::max)(1u, config.bodyDamage));
    minReloadSpeed_ = config.minReloadSpeed;
    RefreshStats();
    vitality_.SetBaseMaxHp(config.maxHp, config.healToFull);
}

void Player::SetRunModifiers(const TankRunModifiers& modifiers)
{
    if (!runModifiers_.enabled) {
        empJammerTimer_ = 0.0f;
    }
    runModifiers_ = modifiers;
    weapons_.CancelRailCharge();
    RefreshStats();
}

void Player::RefreshStats()
{
    const float previousStamina = stats_.stamina;
    stats_ = ClampPlayerStats(baseStats_, minReloadSpeed_);
    if (runModifiers_.enabled) {
        stats_.stamina = (std::min)(previousStamina, stats_.maxStamina);
    }
    SetDamage(static_cast<uint32_t>((std::max)(1.0f, stats_.bodyDamage)));
}

void Player::ResetRunRoomState(const myEngine::Vector3& position)
{
    if (isDead_) {
        return;
    }
    empJammerTimer_ = 0.0f;
    weapons_.ResetForRoom();
    vitality_.ResetForRoom();
    controls_.WaitForRelease();
    dash_.Reset();
    velocity_ = {};
    moveInput_ = {};
    pendingMineDrops_.clear();
    stats_.stamina = stats_.maxStamina;
    SetWorldPosition(position);
    PlaceBarrels();
}

void Player::EquipMainGun(const MainGunConfig& gun, const PlayerWeapons::SurvivorFormTuning& tuning)
{
    if (isDead_ || gun.barrels.empty()) {
        return;
    }
    weapons_.Equip(gun, tuning);
    look_.RebuildBarrels(gun.barrels);
    PlaceBarrels();
}

void Player::PlaceBarrels()
{
    look_.PlaceBarrels(worldTransform_, direction_, weapons_);
}

bool Player::FireSurvivorShot(const PlayerWeapons::SurvivorShot& shot)
{
    return !isDead_ && weapons_.FireShot(MakeCarrier(), shot);
}

void Player::TriggerBlastAt(const myEngine::Vector3& position, float radius, float damageScale, const myEngine::Vector4& color, float fuse)
{
    MineDropEvent explosion{};
    explosion.position = position;
    explosion.radius = radius;
    explosion.fuseTime = (std::max)(0.0f, fuse);
    explosion.lifeTime = explosion.fuseTime + kExplosionLinger;
    // 会心もここで引く。大きさは呼ぶ側で掛ける（迫撃砲の印と爆発を合わせるため）。
    explosion.damage = static_cast<uint32_t>((std::max)(1.0f, std::round(stats_.bulletDamage * damageScale * weapons_.RollCrit())));
    explosion.color = color;
    pendingMineDrops_.push_back(explosion);
}

void Player::UpdateDefeatPresentation(float deltaTime)
{
    look_.UpdateDefeat((std::max)(0.0f, deltaTime));
}

void Player::DrawBodyOnly()
{
    if (isDead_) {
        look_.DrawDefeat(worldTransform_);
        return;
    }
    look_.Draw(worldTransform_, vitality_.GetInvincibleSeconds(), vitality_.GetFeedbackRatio());
}

std::vector<Player::NeonBarrelLayout> Player::GetNeonBarrelLayouts() const
{
    const std::vector<GunBarrelConfig>& barrels = weapons_.GetMainGun().barrels;
    std::vector<NeonBarrelLayout> layouts;
    layouts.reserve(barrels.size());
    for (size_t i = 0; i < barrels.size(); ++i) {
        NeonBarrelLayout layout{};
        layout.offset = barrels[i].offset;
        layout.scale = barrels[i].scale;
        layout.angleRad = myEngine::ToRadians(barrels[i].angleDeg);
        layout.shape = barrels[i].shape;
        const PlayerWeapons::BarrelKickLook kick = weapons_.GetBarrelKick(i);
        layout.recoilOffset = kick.recoil;
        layout.muzzleFlashRatio = kick.muzzleFlash;
        layouts.push_back(layout);
    }
    return layouts;
}

Player::NeonBodyLayout Player::GetNeonBodyLayout() const
{
    NeonBodyLayout layout{};
    layout.shape = weapons_.GetMainGun().bodyShape;
    return layout;
}
