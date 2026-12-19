#include "game/weapon/CombatTypes.h"
#include "FixedTimestep.h"
#include "Bullet.h"
#include "ParticleManager.h"
#include <cmath>

namespace {
constexpr float kMinDurability = 0.1f;
constexpr float kMinRadius = 0.1f;
constexpr float kMaxRadius = 2.5f;
constexpr float kMinLifetime = 0.05f;
constexpr float kMaxHomingLifetime = 10.0f;
constexpr size_t kMaxPendingImpacts = 8;
constexpr int kMaxWallBounces = 32;
constexpr int kMaxActorPierces = 8;
constexpr int kMaxImpactSplits = 2;
// 弾どうしが当たったとき・相手に当たったときの火花の数。
constexpr uint32_t kBulletHitSparks = 7;
constexpr uint32_t kActorHitSparks = 11;
// 当たって割れる弾。角度はラジアン。
constexpr float kSplitAngle = 0.42f;
constexpr float kSplitSpeedScale = 0.9f;
constexpr float kSplitMinOutward = 0.1f;
constexpr float kSplitGap = 0.1f;
// レールの弾の軌跡。
constexpr float kRailTrailLifetime = 0.30f;
constexpr uint32_t kRailTrailPoints = 24;
constexpr float kRailTrailWidthScale = 0.85f;
// 設定が無いときの軌跡。
constexpr float kPlayerTrailHalfWidth = 0.26f;
constexpr float kEnemyTrailHalfWidth = 0.22f;
constexpr float kMinCurvePower = 0.05f;
constexpr float kMinTrailScale = 0.1f;
constexpr float kTrailDepthOffset = 0.015f;
} // namespace

void Bullet::Initialize(const myEngine::Vector3& position, const myEngine::Vector3& velocity, uint32_t damage, BulletOwner owner,
                        bool reflectable, float bulletHp, float bulletPenetration)
{
    // 再使用時に前の命中履歴・成長イベント・特殊能力・命中元を持ち越さないよう、戦闘状態を戻す。
    owner_ = owner;
    isDead_ = false;
    deathTimer_ = kLifeTime;
    usesRunProjectileRules_ = false;
    specialKind_ = SpecialKind::None;
    specialImpacts_.clear();
    previousPosition_ = position;
    remainingWallBounces_ = -1;
    remainingActorPierces_ = 0;
    impactSplitCount_ = 0;
    pendingImpactSplitCount_ = 0;
    hitActorIds_.clear();
    growthEvents_ = {};
    canClaimRunResource_ = true;
    shooter_ = {};
    returnFlight_ = {};
    returnTarget_ = position;
    armorReflected_ = burstChild_ = false;
    burstRepeats_ = 0;
    colorOverride_ = {0, 0, 0, 0};
    visualTrailScale_ = 1;
    visualAge_ = 0.0f;
    isReflectable_ = reflectable;
    durability_.hp = (std::max)(kMinDurability, bulletHp);
    durability_.penetration = (std::max)(kMinDurability, bulletPenetration);

    // 所有者に合わせて衝突属性・マスクを設定する。敵対する経験値敵の弾はボスを対象にする。
    // 弾は軌跡とネオンの描画で見せるので、3D モデル（Object3d）は持たない。生成のたびに GPU の資源を作らないため。
    if (owner_ == kPlayer) {
        SetCollisionAttribute(kCollisionAttributePlayerBullet);
        SetCollisionMask(kCollisionAttributeEnemy | kCollisionAttributeExpEnemy | kCollisionAttributeEnemyBullet);
    } else if (owner_ == kEnemy) {
        SetCollisionAttribute(kCollisionAttributeEnemyBullet);
        SetCollisionMask(kCollisionAttributePlayer | kCollisionAttributeExpEnemy | kCollisionAttributePlayerBullet);
    } else if (owner_ == kExpEnemyHostile) {
        SetCollisionAttribute(kCollisionAttributeHostileExpEnemyBullet);
        SetCollisionMask(kCollisionAttributeEnemy);
    }

    worldTransform_ = myEngine::InitWorldTransform();
    worldTransform_.translate = position;
    worldTransform_.scale = myEngine::Vector3(0.5f, 0.5f, 0.5f);
    velocity_ = velocity;
    if (myEngine::Length(velocity_) > 0.001f) {
        worldTransform_.rotate.z = std::atan2(velocity_.y, velocity_.x);
    }

    SetDamage(damage);
}

void Bullet::Update(float deltaTime)
{
    if (isDead_) {
        return;
    }
    visualAge_ += deltaTime;
    // 高速弾の接触判定と装甲反射の方向計算に使うため、今回の移動より先に前回位置を保存する。
    previousPosition_ = GetWorldPosition();
    if (shooter_.boomerang) {
        // 能力倍率は帰還開始までの時計へ渡す秒数を調整する。帰還中は保持する帰還先へ同じ速さで向ける。
        const float flightScale = (std::clamp)(.75f + .25f * shooter_.boomerangPower, .60f, 2.0f);
        if (returnFlight_.Step(deltaTime / flightScale)) {
            BeginReturn();
        }
        if (returnFlight_.returning) {
            const myEngine::Vector3 toOwner = returnTarget_ - GetWorldPosition();
            const float speed = myEngine::Length(velocity_);
            if (myEngine::Length(toOwner) < (std::max)(.9f, speed * deltaTime * myEngine::kFixedStepsPerSecond)) {
                Die();
                return;
            }
            velocity_ = myEngine::Normalize(toOwner) * speed;
        }
    }

    // 誘導弾：速さはそのまま、向きだけを相手の方へ、1秒に homingTurn_ までで曲げる（計画書 p12 の E3）。
    if (homingTarget_ && homingTurn_ > 0.0f) {
        const myEngine::Vector3 toTarget = homingTarget_->GetWorldPosition() - GetWorldPosition();
        const float speed = std::sqrt(velocity_.x * velocity_.x + velocity_.y * velocity_.y);
        if (speed > 0.0001f && toTarget.x * toTarget.x + toTarget.y * toTarget.y > 0.0001f) {
            const float current = std::atan2(velocity_.y, velocity_.x);
            const float difference = std::remainder(std::atan2(toTarget.y, toTarget.x) - current, myEngine::kTwoPi);
            const float limit = homingTurn_ * deltaTime;
            const float next = current + (std::clamp)(difference, -limit, limit);
            velocity_.x = std::cos(next) * speed;
            velocity_.y = std::sin(next) * speed;
        }
    }

    // velocity_は60FPS相当の基準1フレームの移動量。deltaTime秒を基準フレーム数へ換算する。
    worldTransform_.translate += velocity_ * (deltaTime * myEngine::kFixedStepsPerSecond);
    if (myEngine::Length(velocity_) > 0.001f) {
        worldTransform_.rotate.z = std::atan2(velocity_.y, velocity_.x);
    }

    // 寿命は秒で減らす。死亡状態にして軌跡を停止するが、管理配列からの削除は更新の走査後に行う。
    deathTimer_ -= deltaTime;
    if (deathTimer_ <= 0) {
        Die();
    }

    UpdateTrail(deltaTime);
}

void Bullet::Draw() {}

void Bullet::OnCollision(Collider* other)
{
    if (isDead_) {
        return;
    }
    Bullet* otherBullet = ColliderCast<Bullet>(other);
    if (otherBullet) {
        // CollisionManagerがペアの入口で生存を確認する。相手が先の通知で死亡しても、
        // こちらの耐久度へ相手の貫通力を適用するため、相手の死亡状態では打ち切らない。
        if (otherBullet->GetOwner() == owner_) {
            return;
        }
        myEngine::Vector3 impactNormal = velocity_ * -1.0f;
        myEngine::ParticleManager::GetInstance()->EmitNeonImpactEffect(GetWorldPosition(), impactNormal, GetBulletColor(),
                                                                       kBulletHitSparks);
        ApplyBulletDurabilityDamage(otherBullet->GetDurability().penetration);
        return;
    }

    // 同じアクターへの再通知を防ぐ。死亡後も予約・イベントは管理側が回収するので、先に記録しておく。
    if (!CanHitActor(other)) {
        return;
    }
    hitActorIds_.push_back(other->GetCollisionId());
    if (specialKind_ != SpecialKind::None && specialImpacts_.size() < kMaxPendingImpacts) {
        specialImpacts_.push_back({specialKind_, other->GetWorldPosition(), velocity_, false});
    }
    QueueImpactSplit(velocity_);
    myEngine::Vector3 impactNormal = velocity_ * -1.0f;
    myEngine::ParticleManager::GetInstance()->EmitNeonImpactEffect(GetWorldPosition(), impactNormal, GetBulletColor(), kActorHitSparks);
    if (shooter_.boomerang) {
        // 帰還弾は命中で消費せず、往路・帰路それぞれの履歴で1対象1回にする。帰還開始時に新規分裂を止める。
        ++growthEvents_.actorPierces;
    } else if (remainingActorPierces_ > 0) {
        --remainingActorPierces_;
        ++growthEvents_.actorPierces;
    } else {
        Die();
    }
}

void Bullet::ConfigureSpecial(SpecialKind kind, float radius, float lifetime)
{
    specialKind_ = kind;
    radius_ = (std::clamp)(radius, kMinRadius, kMaxRadius);
    deathTimer_ = (std::clamp)(lifetime, kMinLifetime, kLifeTime);
}

void Bullet::ConfigureHoming(const Collider* target, float turnDeg, float lifetime)
{
    homingTarget_ = target;
    homingTurn_ = (std::max)(0.0f, turnDeg) * myEngine::kDegToRad;
    if (lifetime > 0.0f) {
        deathTimer_ = (std::clamp)(lifetime, kMinLifetime, kMaxHomingLifetime);
    }
}

void Bullet::ConfigureShooterAbilities(bool chain, bool mark, bool boomerang, bool killBurst, float chainPower, float markPower,
                                       float boomerangPower, float burstPower)
{
    shooter_ = {chain, mark, boomerang, killBurst, chainPower, markPower, boomerangPower, burstPower};
    if (chain || mark || boomerang || killBurst) {
        usesRunProjectileRules_ = true;
    }
}

void Bullet::BeginReturn()
{
    // 帰路では往路の敵へもう一度命中できる。新規の分裂回数は0にするが、既存の保留予約は消去しない。
    returnFlight_.returning = true;
    hitActorIds_.clear();
    impactSplitCount_ = 0;
    if (specialImpacts_.size() < kMaxPendingImpacts) {
        specialImpacts_.push_back({specialKind_, GetWorldPosition(), velocity_, false});
    }
}

void Bullet::ConfigureGrowth(int maxWallBounces, int actorPierceCount, int impactSplitCount, float impactSplitDamageScale)
{
    // 壁反射の-1は回数無制限。回数・ダメージ倍率を補正し、ランの弾数上限を受けるかも更新する。
    remainingWallBounces_ = (std::clamp)(maxWallBounces, -1, kMaxWallBounces);
    remainingActorPierces_ = (std::clamp)(actorPierceCount, 0, kMaxActorPierces);
    impactSplitCount_ = (std::clamp)(impactSplitCount, 0, kMaxImpactSplits);
    impactSplitDamageScale_ = std::isfinite(impactSplitDamageScale) ? (std::clamp)(impactSplitDamageScale, 0.1f, 0.95f) : 0.55f;
    usesRunProjectileRules_ = maxWallBounces >= 0 || remainingActorPierces_ > 0 || impactSplitCount_ > 0;
}

bool Bullet::CanHitActor(const Collider* actor) const
{
    return actor && std::find(hitActorIds_.begin(), hitActorIds_.end(), actor->GetCollisionId()) == hitActorIds_.end();
}

void Bullet::QueueImpactSplit(const myEngine::Vector3& direction)
{
    // 元弾からの分裂は1回だけ予約する。通知中は生成せず、走査後に残り枠を渡して取り出す。
    if (impactSplitCount_ <= 0 || deathTimer_ <= 0.0f) {
        return;
    }
    const float speed = myEngine::Length(direction);
    if (!std::isfinite(speed) || speed <= 0.0001f) {
        return;
    }
    pendingImpactSplitCount_ = impactSplitCount_;
    impactSplitCount_ = 0;
    pendingImpactDirection_ = direction;
    pendingImpactPosition_ = GetWorldPosition();
    pendingImpactWallNormal_ = {};
}

void Bullet::OnWallImpact(const myEngine::Vector3& safePosition, const myEngine::Vector3& normal)
{
    if (isDead_) {
        return;
    }
    SetWorldPosition(safePosition);
    const float normalLength = myEngine::Length(normal);
    if (!std::isfinite(normalLength) || normalLength <= 0.0001f) {
        Die();
        return;
    }
    // 正規化できる法線から反射方向を計算する。壁から離す位置はStageが求めたsafePositionを使う。
    const myEngine::Vector3 unitNormal = normal / normalLength;
    const myEngine::Vector3 reflected = velocity_ - 2.0f * myEngine::Dot(velocity_, unitNormal) * unitNormal;
    if (!std::isfinite(myEngine::Length(reflected))) {
        Die();
        return;
    }
    const bool canReflect = isReflectable_ && remainingWallBounces_ != 0;
    if (canReflect && remainingWallBounces_ > 0) {
        --remainingWallBounces_;
    }
    if (canReflect && usesRunProjectileRules_) {
        ++growthEvents_.wallBounces;
    }
    // 親が反射できない場合も、分裂予約には壁から離れる反射方向と法線を渡す。
    const bool splitAtWall = impactSplitCount_ > 0;
    QueueImpactSplit(reflected);
    if (splitAtWall) {
        pendingImpactWallNormal_ = unitNormal;
    }
    if (canReflect) {
        SetVelocity(reflected);
    } else {
        if (shooter_.boomerang && !returnFlight_.returning) {
            BeginReturn();
        } else {
            Die();
        }
    }
}

void Bullet::AppendImpactChildren(std::vector<std::unique_ptr<Bullet>>& children, size_t availableSlots)
{
    const int count = (std::min)(pendingImpactSplitCount_, static_cast<int>((std::min)(availableSlots, size_t{2})));
    pendingImpactSplitCount_ = 0; // 枠不足でも予約を消費する。空きができるまで持ち越して再試行しない。
    if (count <= 0 || deathTimer_ <= 0.0f) {
        return;
    }
    const float speed = myEngine::Length(pendingImpactDirection_);
    if (!std::isfinite(speed) || speed <= 0.0001f) {
        return;
    }
    const myEngine::Vector3 base = pendingImpactDirection_ / speed;
    for (int index = 0; index < count; ++index) {
        // 分裂角はラジアン。1発なら中心、2発なら左右へ分ける。
        const float angle = count == 1 ? 0.0f : (index == 0 ? -kSplitAngle : kSplitAngle);
        const float cosine = std::cos(angle), sine = std::sin(angle);
        myEngine::Vector3 direction = {base.x * cosine - base.y * sine, base.x * sine + base.y * cosine, base.z};
        // 壁での分裂では、外向き成分が小さすぎる方向を補正し、壁へ戻る向きで生成しない。
        const float outward = myEngine::Dot(direction, pendingImpactWallNormal_);
        if (outward < kSplitMinOutward && myEngine::Length(pendingImpactWallNormal_) > 0.5f) {
            direction = myEngine::Normalize(direction + pendingImpactWallNormal_ * (kSplitMinOutward - outward));
        }
        auto child = std::make_unique<Bullet>();
        const uint32_t childDamage =
            static_cast<uint32_t>((std::max)(1.0, std::round(static_cast<double>(GetDamage()) * impactSplitDamageScale_)));
        child->Initialize(pendingImpactPosition_ + direction * (radius_ + kSplitGap), direction * (speed * kSplitSpeedScale), childDamage,
                          owner_, isReflectable_, durability_.hp, durability_.penetration);
        // 残り寿命・所有者・命中履歴・資源取得可否を引き継ぐ。子の分裂回数は0で、連鎖的な分裂を作らない。
        child->ConfigureGrowth(remainingWallBounces_, remainingActorPierces_, 0, impactSplitDamageScale_);
        child->usesRunProjectileRules_ = true;
        child->deathTimer_ = deathTimer_;
        child->canClaimRunResource_ = canClaimRunResource_;
        child->hitActorIds_ = hitActorIds_;
        child->armorReflected_ = armorReflected_;
        child->burstChild_ = true;
        children.push_back(std::move(child));
    }
}

void Bullet::ApplyBulletDurabilityDamage(float amount)
{
    if (isDead_) {
        return;
    }
    durability_.hp -= (std::max)(0.0f, amount);
    if (durability_.hp <= 0.0f) {
        Die();
    }
}

myEngine::Vector3 Bullet::GetWorldPosition() const
{
    myEngine::Vector3 worldPos;
    worldPos.x = worldTransform_.translate.x;
    worldPos.y = worldTransform_.translate.y;
    worldPos.z = worldTransform_.translate.z;

    return worldPos;
}

void Bullet::Die()
{
    isDead_ = true;
    ReleaseTrail();
}

void Bullet::ReleaseTrail()
{
    // 軌跡の実体はTrailManagerが所有する。非アクティブにして借用を解除し、その場では削除しない。
    if (trail_) {
        trail_->SetActive(false);
        trail_ = nullptr;
    }
}

void Bullet::AttachTrail(myEngine::TrailManager* trailManager, BulletTrailSettings* trailSettings)
{
    if (!trailManager || trail_) {
        return;
    }

    // 設定も軌跡も借用する。BulletManagerは弾の参照を外してから軌跡の実体を消去する。
    trailSettings_ = trailSettings;
    if (trailSettings_ && !trailSettings_->playerTrails && owner_ == kPlayer && specialKind_ == SpecialKind::None) {
        return;
    }
    trail_ = trailManager->CreateInstance();
    trail_->SetIsPermanent(false);
    trail_->SetActive(true);
    trail_->SetConfig(MakeTrailConfig());
}

myEngine::Vector4 Bullet::GetBulletColor() const
{
    // 特殊状態の色を優先し、該当しなければ所有者・反射可否と借用設定から選ぶ。
    if (armorReflected_) {
        return {1.5f, .18f, 1.0f, 1};
    }
    if (colorOverride_.w > 0.0f) {
        return colorOverride_;
    }
    if (shooter_.boomerang && returnFlight_.returning) {
        return {.55f, 1.6f, .85f, 1};
    }
    if (specialKind_ == SpecialKind::Rail) {
        return {.32f, 1.30f, 1.70f, 1};
    }
    if (trailSettings_) {
        if (owner_ == kPlayer && isReflectable_) {
            return trailSettings_->reflectableObjectColor;
        }
        if (owner_ == kPlayer) {
            return trailSettings_->playerObjectColor;
        }
        if (owner_ == kExpEnemyHostile) {
            return {1.0f, 0.16f, 0.08f, 1.0f};
        }
        return trailSettings_->enemyObjectColor;
    }
    if (owner_ == kPlayer) {
        if (isReflectable_) {
            return {1.0f, 1.0f, 0.22f, 1.0f};
        }
        return {1.0f, 0.55f, 0.20f, 1.0f};
    }
    if (owner_ == kExpEnemyHostile) {
        return {1.0f, 0.16f, 0.08f, 1.0f};
    }
    return {1.0f, 0.20f, 0.36f, 1.0f};
}

myEngine::TrailConfig Bullet::MakeTrailConfig() const
{
    myEngine::TrailConfig config{};
    const myEngine::Vector4 color = GetBulletColor();
    if (trailSettings_) {
        // 弾色から軌跡色を作る方式と、軌跡専用の色設定を使う方式を分ける。
        if (trailSettings_->useObjectColorForTrail) {
            config.startColor = {color.x * trailSettings_->trailHeadIntensity, color.y * trailSettings_->trailHeadIntensity,
                                 color.z * trailSettings_->trailHeadIntensity, trailSettings_->trailHeadAlpha};
            config.endColor = {color.x * trailSettings_->trailTailIntensity, color.y * trailSettings_->trailTailIntensity,
                               color.z * trailSettings_->trailTailIntensity, trailSettings_->trailTailAlpha};
        } else {
            config.startColor = trailSettings_->startColor;
            if (owner_ == kPlayer && isReflectable_) {
                config.endColor = trailSettings_->reflectableEndColor;
            } else if (owner_ == kPlayer) {
                config.endColor = trailSettings_->playerEndColor;
            } else {
                config.endColor = trailSettings_->enemyEndColor;
            }
        }
        config.interpolationSteps = static_cast<uint32_t>((std::max)(1, trailSettings_->interpolationSteps));
        config.maxPoints = static_cast<uint32_t>((std::max)(2, trailSettings_->maxPoints));
        config.lifetime = (std::max)(0.01f, trailSettings_->lifetime);
        config.startWidthScale = (std::max)(0.0f, trailSettings_->headWidthScale);
        config.endWidthScale = (std::max)(0.0f, trailSettings_->tailWidthScale);
        config.widthCurvePower = (std::max)(kMinCurvePower, trailSettings_->widthCurvePower);
        config.colorCurvePower = (std::max)(kMinCurvePower, trailSettings_->colorCurvePower);
        if (owner_ == kPlayer) {
            config.lifetime *= (std::clamp)(trailSettings_->playerTrailLifetimeScale, kMinTrailScale, 1.0f);
            config.startColor.w *= (std::clamp)(trailSettings_->playerTrailAlphaScale, kMinTrailScale, 1.0f);
            config.endColor.w *= (std::clamp)(trailSettings_->playerTrailAlphaScale, kMinTrailScale, 1.0f);
        }
    } else {
        config.startColor = {1.0f, 0.98f, 0.78f, 1.0f};
        config.endColor = {color.x, color.y, color.z, 0.0f};
        config.interpolationSteps = 5;
        config.maxPoints = 22;
        config.lifetime = 0.24f;
    }
    if (specialKind_ == SpecialKind::Rail) {
        config.lifetime = (std::max)(config.lifetime, kRailTrailLifetime);
        config.maxPoints = (std::max)(config.maxPoints, kRailTrailPoints);
    }
    return config;
}

void Bullet::UpdateTrail(float deltaTime)
{
    if (!trail_ || trail_->IsActive() == false) {
        return;
    }

    // XY平面の移動方向に直交する帯を作る。静止中は新しい点を加えない。
    myEngine::Vector3 dir = velocity_;
    dir.z = 0.0f;
    const float speed = myEngine::Length(dir);
    if (speed <= 0.001f) {
        return;
    }
    dir = dir / speed;

    myEngine::Vector3 side = {-dir.y, dir.x, 0.0f};
    float halfWidth = (owner_ == kPlayer) ? kPlayerTrailHalfWidth : kEnemyTrailHalfWidth;
    if (trailSettings_) {
        halfWidth = (owner_ == kPlayer) ? trailSettings_->playerHalfWidth : trailSettings_->enemyHalfWidth;
    }
    if (specialKind_ == SpecialKind::Rail) {
        halfWidth = (std::max)(halfWidth, radius_ * kRailTrailWidthScale);
    }
    halfWidth *= visualTrailScale_;
    const myEngine::Vector3 center = {worldTransform_.translate.x, worldTransform_.translate.y,
                                      worldTransform_.translate.z - kTrailDepthOffset};
    const myEngine::Vector3 tip = center + side * halfWidth;
    const myEngine::Vector3 base = center - side * halfWidth;
    trail_->Update(deltaTime, tip, base, MakeTrailConfig());
}
