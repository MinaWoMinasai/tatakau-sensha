#include "game/exp/role/ExpEnemyRole.h"
#include "Calculation.h"
#include "ExpEnemy.h"
#include "Player.h"
#include "Stage.h"
#include "game/exp/ExpEnemyTerrain.h"
#include "game/exp/role/BladeRole.h"
#include "game/exp/role/ChargerRole.h"
#include "game/exp/role/GunRole.h"
#include "game/exp/role/ShieldRole.h"
#include "game/exp/role/SupportRole.h"
#include <cmath>

namespace expenemy {
namespace {
constexpr float kStaggerMax = 0.85f;
constexpr float kPathClearance = 0.85f;
constexpr float kPathLookAhead = 1.7f;
constexpr float kRepathSeconds = 0.32f;
constexpr float kWaypointReached = 0.35f;
constexpr float kMoveResponse = 2.5f;
constexpr float kStopResponse = 3.5f;
constexpr float kBracedStopResponse = 12.0f;
constexpr float kDashStartSpeedScale = 0.20f;
constexpr float kBlockedSpeedScale = 0.35f;
} // namespace

Role::Role(ExpEnemyType type, const myEngine::Vector3& spawnPosition) : type_(type)
{
    // 出現位置から初回待ち時間を決め、同じ位置なら同じ攻撃開始のずれを使う。
    stagger_ = std::fmod(std::abs(spawnPosition.x * 0.173f + spawnPosition.y * 0.319f), kStaggerMax);
    orbitSign_ = static_cast<int>(std::abs(spawnPosition.x + spawnPosition.y)) % 4 < 2 ? -1.0f : 1.0f;
}

void Role::FindTarget(Context& context) const
{
    context.origin = context.body.GetWorldPosition();
    context.hasTarget = context.player && !context.player->IsDead();
    context.toTarget = context.hasTarget ? context.player->GetWorldPosition() - context.origin : myEngine::Vector3{};
    context.toTarget.z = 0;
    context.distance = myEngine::Length(context.toTarget);
    context.targetDirection = context.distance > 0.001f ? context.toTarget / context.distance : context.aimDirection;
    context.tangent = {-context.targetDirection.y * orbitSign_, context.targetDirection.x * orbitSign_, 0};
    context.visible =
        context.hasTarget && myEngine::Length(ClipRay(context.stage, context.origin, context.targetDirection, context.distance) -
                                              context.origin) >= context.distance - 0.05f;
}

void Role::Update(Context& context)
{
    repathTimer_ -= context.deltaTime;
    FindTarget(context);
    if (context.hasTarget && CanTurn()) {
        context.aimDirection = TurnTo(context.aimDirection, context.targetDirection, context.deltaTime);
    }
    desiredVelocity_ = {};
    movingToTarget_ = false;
    Act(context);
    Move(context);
}

void Role::Navigate(const Context& context, const myEngine::Vector3& direction, float speed, bool pathToTarget)
{
    if (myEngine::Length(direction) < 0.01f || !context.hasTarget) {
        return;
    }
    myEngine::Vector3 desired = myEngine::Normalize(direction);
    // 射線が通っていても機体幅では塞がる場合があるため、前方の重なりも調べる。
    // 追跡移動で塞がれた場合は経由点を使い、決まった時間の経過または到着時に経路を再検索する。
    if (pathToTarget &&
        (!context.visible || context.stage.IsCollisionWithAnyBlock(context.origin + desired * kPathLookAhead, kPathClearance))) {
        if (repathTimer_ <= 0 || myEngine::Length(waypoint_ - context.origin) < kWaypointReached) {
            waypoint_ = FindWaypoint(context.stage, context.body.GetWorldPosition(), context.player->GetWorldPosition(), kPathClearance);
            repathTimer_ = kRepathSeconds;
        }
        desired = myEngine::NormalizeOr(waypoint_ - context.origin, myEngine::Vector3{}, 0.08f);
    }
    desiredVelocity_ = desired * (speed * context.authored.moveSpeedScale);
    movingToTarget_ = pathToTarget;
}

void Role::Move(const Context& context)
{
    // 自律移動速度は秒当たりの距離。突進開始時は残存速度を弱め、目標速度へ徐々に近づける。
    const bool dashing = IsDashing();
    if (dashing && !wasDashing_) {
        moveVelocity_ = moveVelocity_ * kDashStartSpeedScale;
    }
    const float response = IsBraced() ? kBracedStopResponse : myEngine::Length(desiredVelocity_) > 0.01f ? kMoveResponse : kStopResponse;
    moveVelocity_ += (desiredVelocity_ - moveVelocity_) * (1.0f - std::exp(-response * context.deltaTime));
    if (context.body.MoveInTerrain(context.stage, moveVelocity_ * context.deltaTime)) {
        if (!movingToTarget_) {
            orbitSign_ = -orbitSign_;
        }
        repathTimer_ = 0;
        moveVelocity_ = moveVelocity_ * kBlockedSpeedScale;
    }
    wasDashing_ = dashing;
}

std::unique_ptr<Role> MakeRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition)
{
    switch (type) {
    case ExpEnemyType::Charger:
        return std::make_unique<ChargerRole>(type, spawnPosition);
    case ExpEnemyType::Sniper:
    case ExpEnemyType::Skirmisher:
    case ExpEnemyType::Flanker:
    case ExpEnemyType::Suppressor:
        return std::make_unique<GunRole>(type, spawnPosition);
    case ExpEnemyType::ShieldGuard:
        return std::make_unique<ShieldGuardRole>(type, spawnPosition);
    case ExpEnemyType::ReflectArmor:
        return std::make_unique<ReflectArmorRole>(type, spawnPosition);
    case ExpEnemyType::BladeGuard:
        return std::make_unique<BladeRole>(type, spawnPosition);
    case ExpEnemyType::SummonerCommander:
        return std::make_unique<SummonerRole>(type, spawnPosition);
    case ExpEnemyType::EMPJammer:
        return std::make_unique<JammerRole>(type, spawnPosition);
    default:
        return nullptr;
    }
}
} // namespace expenemy
