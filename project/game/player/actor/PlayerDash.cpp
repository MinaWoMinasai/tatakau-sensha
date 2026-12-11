#include "game/player/actor/PlayerDash.h"
#include "Calculation.h"
#include "Enemy.h"
#include "ExpEnemy.h"
#include <algorithm>

namespace {
constexpr float kDashSeconds = 0.3f;
constexpr float kCooldownSeconds = 0.3f;
// 始めてからこの秒数の間だけ、触れた敵への体当たりになる。
constexpr float kImpactWindowSeconds = 0.2f;
constexpr float kImpactKnockback = 0.62f;
constexpr float kMinDirectionLength = 0.001f;
} // namespace

void PlayerDash::Update(float deltaTime)
{
    if (remaining_ > 0.0f) {
        remaining_ -= deltaTime;
        dashing_ = remaining_ > 0.0f;
    }
    if (cooldown_ > 0.0f) {
        cooldown_ -= deltaTime;
    }
}

void PlayerDash::Start()
{
    // 接触が続いても、同じダッシュでは同じ相手へ繰り返し当てない。
    hitTargets_.clear();
    dashing_ = true;
    remaining_ = kDashSeconds;
    cooldown_ = kCooldownSeconds;
}

void PlayerDash::Reset()
{
    *this = {};
}

PlayerDash::Impact PlayerDash::TryImpact(Collider* target, const myEngine::Vector3& position, const myEngine::Vector3& velocity,
                                         uint32_t damage)
{
    if (!target || !dashing_) {
        return Impact::None;
    }
    auto* regular = ColliderCast<ExpEnemy>(target);
    auto* boss = ColliderCast<Enemy>(target);
    const bool regularAlive = regular && !regular->IsDead() && !regular->IsRunResource();
    const bool bossAlive = boss && boss->IsRunEncounterEnabled() && !boss->IsDead();
    if (!regularAlive && !bossAlive) {
        return Impact::None;
    }
    const uint64_t id = target->GetCollisionId();
    if (std::find(hitTargets_.begin(), hitTargets_.end(), id) != hitTargets_.end()) {
        return Impact::AlreadyHit;
    }
    if (kDashSeconds - remaining_ > kImpactWindowSeconds) {
        return Impact::None;
    }
    hitTargets_.push_back(id);
    const myEngine::Vector3 forward = myEngine::NormalizeOr(velocity, {1.0f, 0.0f, 0.0f}, kMinDirectionLength);
    const myEngine::Vector3 direction = myEngine::NormalizeOr(target->GetWorldPosition() - position, forward, kMinDirectionLength);
    // 速度だけを与え、位置の更新と壁への補正は各敵の通常移動に任せる。
    if (regular) {
        regular->ApplyKnockback(direction, kImpactKnockback);
        regular->TakeDirectionalDamage(damage, position, true);
    } else {
        boss->ApplyKnockback(direction, kImpactKnockback);
        boss->TakeDamage(damage);
    }
    return Impact::Hit;
}
