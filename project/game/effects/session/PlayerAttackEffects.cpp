#include "game/effects/session/PlayerAttackEffects.h"
#include "game/render/session/TubeEffects.h"
#include "game/session/GameplaySystems.h"
#include "game/weapon/CombatTypes.h"
#include "RuntimeProfiler.h"
#include "StartupTrace.h"
#include "GameStartMode.h"
#include "game/ui/TankCombatNeonGeometry.h"
#include "game/effects/TankSpecialNeonGeometry.h"
#include "CollisionConfig.h"
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

#include "game/session/GameplayHelpers.h"

namespace gameplay {

using namespace detail;

void PlayerAttackEffects::UpdatePlayerNeonAfterimages(float deltaTime)
{
    for (PlayerNeonAfterimage& afterimage : world_.presentation.playerNeonAfterimages_) {
        afterimage.life -= deltaTime;
    }
    world_.presentation.playerNeonAfterimages_.erase(std::remove_if(world_.presentation.playerNeonAfterimages_.begin(),
                                                                    world_.presentation.playerNeonAfterimages_.end(),
                                                                    [](const PlayerNeonAfterimage& afterimage) {
                                                                        return afterimage.life <= 0.0f;
                                                                    }),
                                                     world_.presentation.playerNeonAfterimages_.end());

    if (!world_.resources.player_ || world_.resources.player_->IsDead() || !world_.resources.player_->IsDashing()) {
        world_.presentation.playerAfterimageSpawnTimer_ = 0.0f;
        return;
    }

    world_.presentation.playerAfterimageSpawnTimer_ -= deltaTime;
    if (world_.presentation.playerAfterimageSpawnTimer_ <= 0.0f) {
        myEngine::Vector3 direction = world_.resources.player_->GetDirection();
        if (myEngine::Length(direction) < 0.001f) {
            direction = {0.0f, -1.0f, 0.0f};
        }
        world_.presentation.playerNeonAfterimages_.push_back(
            {world_.resources.player_->GetWorldPosition(), myEngine::Normalize(direction), world_.presentation.playerAfterimageLifetime_});
        world_.presentation.playerAfterimageSpawnTimer_ = world_.presentation.playerAfterimageInterval_;
    }
}

void PlayerAttackEffects::SpawnPlayerMine(const Player::MineDropEvent& event)
{
    PlayerMine mine{};
    mine.position = event.position;
    mine.radius = (std::max)(0.2f, event.radius);
    mine.fuse = (std::max)(0.0f, event.fuseTime);
    mine.life = (std::max)(0.1f, event.lifeTime);
    mine.maxLife = mine.life;
    mine.damage = event.damage;
    mine.rotation = myEngine::Rand(0.0f, 6.28318530718f);
    mine.color = event.color;
    world_.presentation.playerMines_.push_back(mine);
    myEngine::ParticleManager::GetInstance()->EmitNeonImpactEffect(mine.position, {0.0f, 1.0f, 0.0f}, mine.color, 5);
}

void PlayerAttackEffects::UpdatePlayerMines(float deltaTime)
{
    for (PlayerMineExplosion& explosion : world_.presentation.playerMineExplosions_) {
        explosion.life -= deltaTime;
    }
    world_.presentation.playerMineExplosions_.erase(std::remove_if(world_.presentation.playerMineExplosions_.begin(),
                                                                   world_.presentation.playerMineExplosions_.end(),
                                                                   [](const PlayerMineExplosion& explosion) {
                                                                       return explosion.life <= 0.0f;
                                                                   }),
                                                    world_.presentation.playerMineExplosions_.end());

    for (size_t i = 0; i < world_.presentation.playerMines_.size();) {
        PlayerMine& mine = world_.presentation.playerMines_[i];
        mine.fuse -= deltaTime;
        mine.life -= deltaTime;
        mine.rotation += deltaTime * 2.4f;

        // 寿命切れは待機時間に関係なく起爆する。待機時間を過ぎた地雷は対象との距離でも起爆する。
        bool shouldDetonate = mine.life <= 0.0f;
        if (!shouldDetonate && mine.fuse <= 0.0f) {
            if (world_.resources.enemy_ && (world_.gameplayQueries->IsRunRivalActive() && !world_.resources.enemy_->IsDead()) &&
                myEngine::Length(world_.resources.enemy_->GetWorldPosition() - mine.position) <=
                    mine.radius + world_.resources.enemy_->GetRadius()) {
                shouldDetonate = true;
            }
            if (!shouldDetonate && world_.resources.enemyManager_) {
                for (ExpEnemy* expEnemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
                    if (expEnemy && !expEnemy->IsDead() &&
                        myEngine::Length(expEnemy->GetWorldPosition() - mine.position) <= mine.radius + expEnemy->GetRadius()) {
                        shouldDetonate = true;
                        break;
                    }
                }
            }
        }

        if (shouldDetonate) {
            // 起爆で要素が消えるため、詰められた次の地雷を同じ添字で調べる。
            DetonatePlayerMine(i);
            continue;
        }
        ++i;
    }
}

void PlayerAttackEffects::DetonatePlayerMine(size_t index)
{
    if (index >= world_.presentation.playerMines_.size()) {
        return;
    }

    // 元の地雷を写してから範囲ダメージを適用し、最後にその要素を削除する。
    // 距離はZを含み、地形による遮蔽は調べない。正面装甲などの適用条件は対象の関数へ任せる。
    const PlayerMine mine = world_.presentation.playerMines_[index];
    if (world_.resources.enemy_ && (world_.gameplayQueries->IsRunRivalActive() && !world_.resources.enemy_->IsDead()) &&
        myEngine::Length(world_.resources.enemy_->GetWorldPosition() - mine.position) <=
            mine.radius + world_.resources.enemy_->GetRadius()) {
        world_.resources.enemy_->TakeDamage(mine.damage);
    }
    if (world_.resources.enemyManager_) {
        for (ExpEnemy* expEnemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (expEnemy && !expEnemy->IsDead() &&
                myEngine::Length(expEnemy->GetWorldPosition() - mine.position) <= mine.radius + expEnemy->GetRadius()) {
                expEnemy->TakeDirectionalDamage(mine.damage, mine.position);
            }
        }
    }

    myEngine::ParticleManager::GetInstance()->EmitNeonImpactEffect(mine.position, {0.0f, 1.0f, 0.0f}, mine.color, 18);
    world_.presentation.playerMineExplosions_.push_back({mine.position, mine.radius, 0.30f, 0.30f, mine.color});
    world_.presentation.playerMines_.erase(world_.presentation.playerMines_.begin() + static_cast<std::ptrdiff_t>(index));
}

void PlayerAttackEffects::QueuePlayerMines(const myEngine::Vector3& cameraRight, const myEngine::Vector3& cameraUp,
                                           const myEngine::Vector3& cameraForward)
{
    if (!world_.resources.neonGridRenderer_) {
        return;
    }

    auto queueCircle = [&](const myEngine::Vector3& center, float radius, float lineWidth, const myEngine::Vector4& color) {
        const int segments = 36;
        myEngine::Vector3 previous = center + cameraRight * radius;
        for (int i = 1; i <= segments; ++i) {
            const float angle = 6.28318530718f * static_cast<float>(i) / static_cast<float>(segments);
            const myEngine::Vector3 current = center + (cameraRight * std::cos(angle) + cameraUp * std::sin(angle)) * radius;
            world_.resources.neonGridRenderer_->QueueLine(previous, current, lineWidth, color);
            previous = current;
        }
    };

    for (const PlayerMineExplosion& explosion : world_.presentation.playerMineExplosions_) {
        const float t = explosion.maxLife > 0.0f ? (std::clamp)(explosion.life / explosion.maxLife, 0.0f, 1.0f) : 0.0f;
        myEngine::Vector4 color = explosion.color;
        color.w *= t;
        // 管の線で描くとき（計画書 p10 の16章の M3）：広がる1本の輪だけにする。
        if (world_.presentation.runNeonLook_.tubeEffects) {
            tubefx::Circle(*world_.resources.neonGridRenderer_, world_.presentation.runNeonLook_, explosion.position,
                           explosion.radius * (1.05f - t * 0.35f), 0.04f + 0.04f * t, color, 0.0f, 36, cameraForward);
            continue;
        }
        queueCircle(explosion.position, explosion.radius * (1.05f - t * 0.35f), 0.10f * (0.6f + t), color);
        myEngine::Vector4 coreColor = {1.0f, 1.0f, 1.0f, color.w * 0.8f};
        queueCircle(explosion.position, explosion.radius * (0.55f + (1.0f - t) * 0.25f), 0.045f, coreColor);
    }

    for (const PlayerMine& mine : world_.presentation.playerMines_) {
        const float lifeRatio = mine.maxLife > 0.0f ? (std::clamp)(mine.life / mine.maxLife, 0.0f, 1.0f) : 0.0f;
        const float armed = mine.fuse <= 0.0f ? 1.0f : 0.45f;
        myEngine::Vector4 color = mine.color;
        const float warningPulse = 0.5f + 0.5f * std::sin(mine.rotation * (mine.fuse <= 0.0f ? 8.0f : 3.0f));
        color.w *= (0.45f + 0.55f * armed) * (0.45f + 0.55f * lifeRatio) * (0.72f + warningPulse * 0.28f);
        const float markerRadius = 0.42f + warningPulse * 0.12f;
        world_.resources.neonGridRenderer_->QueueBillboardTriangle(mine.position, markerRadius, mine.rotation, 0.055f, color, cameraRight,
                                                                   cameraUp, cameraForward);
        world_.resources.neonGridRenderer_->QueueBillboardTriangle(mine.position, markerRadius * 0.72f, -mine.rotation * 1.35f, 0.04f,
                                                                   color, cameraRight, cameraUp, cameraForward);

        myEngine::Vector4 rangeColor = color;
        rangeColor.w *= mine.fuse <= 0.0f ? 0.28f : 0.14f;
        queueCircle(mine.position, mine.radius * (0.96f + warningPulse * 0.04f), 0.035f + warningPulse * 0.02f, rangeColor);
    }
}

void PlayerAttackEffects::UpdateSpecialCombatPresentation(float dt)
{
    // ageは基準時間で進む経過秒。既存フラッシュの期限切れ分を消去してから、このフレームのイベントを追加する。
    for (auto& flash : world_.run.buildCombatFlashes_) {
        flash.age += dt;
    }
    std::erase_if(world_.run.buildCombatFlashes_, [](const auto& flash) {
        return flash.age > .30f;
    });
    for (auto& flash : world_.run.specialCombatFlashes_) {
        flash.age += dt;
    }
    std::erase_if(world_.run.specialCombatFlashes_, [](const auto& flash) {
        return flash.age > .24f;
    });
    world_.run.specialProjectileVisuals_.clear();
    if (!world_.resources.player_ || !world_.resources.bulletManager_) {
        return;
    }
    // 3つのConsumeは各待ち行列を取り出して空にする。表示枠が64件に達してもイベントは消費する。
    // 攻撃結果は適用済みで、ここではHPへ再適用しない。
    for (const auto& event : world_.resources.bulletManager_->ConsumeBuildEvents()) {
        if (world_.run.buildCombatFlashes_.size() < 64) {
            world_.run.buildCombatFlashes_.push_back({event, 0});
        }
    }
    for (const auto& event : world_.resources.player_->ConsumeSpecialCombatEvents()) {
        myEngine::Vector3 end = event.origin;
        if (event.kind == Player::SpecialEventKind::RailShot) {
            // レールの見た目の終点を0.4単位の壁サンプルで求める。命中・威力の計算とは別。
            for (float distance = .4f; distance < 22; distance += .4f) {
                const auto next = event.origin + event.direction * distance;
                if (world_.resources.stage_->IsCollisionWithAnyBlock(next, .12f)) {
                    break;
                }
                end = next;
            }
            world_.presentation.cameraShakeDuration_ = .10f;
            world_.presentation.cameraShakeTimer_ = .10f;
            world_.presentation.cameraShakePower_ = (std::max)(world_.presentation.cameraShakePower_, .09f);
        }
        if (world_.run.specialCombatFlashes_.size() < 64) {
            world_.run.specialCombatFlashes_.push_back({event, 0, end});
        }
    }
    for (const auto& hit : world_.resources.bulletManager_->ConsumeSpecialImpacts()) {
        Player::SpecialCombatEvent event{};
        event.kind = hit.bulletCut ? Player::SpecialEventKind::Parry : Player::SpecialEventKind::LinkHit;
        event.origin = hit.position;
        event.direction = hit.direction;
        if (world_.run.specialCombatFlashes_.size() < 64) {
            world_.run.specialCombatFlashes_.push_back({event, 0, hit.position});
        }
    }
    // 名前はRatioだが、取得値は蓄積秒。現在の最大1秒を前提に音の段階を判定する。
    const float charge = world_.resources.player_->GetRailChargeRatio();
    world_.run.railChargeAudioAge_ += dt;
    if (charge > 0 && world_.run.railChargeAudioAge_ > .30f && !world_.survivorRunController->IsPaused()) {
        world_.run.railChargeAudioAge_ = 0;
    }
    // 借用弾はこの走査で位置・方向・半径を値へ写す。後の描画へ弾ポインターを持ち越さない。
    if (world_.resources.bulletManager_->GetBulletCount() > 0) {
        for (const auto* bullet : world_.resources.bulletManager_->GetBulletPtrs()) {
            if (!bullet || bullet->IsDead() || bullet->GetSpecialKind() == Bullet::SpecialKind::None) {
                continue;
            }
            auto direction = bullet->GetMove();
            direction = myEngine::NormalizeOr(direction, myEngine::Vector3{1, 0, 0});
            world_.run.specialProjectileVisuals_.push_back(
                {bullet->GetWorldPosition(), direction, bullet->GetRadius(), bullet->GetSpecialKind()});
        }
    }
}

void PlayerAttackEffects::QueueSpecialCombatPresentation()
{
    if (!world_.resources.neonGridRenderer_ || !world_.resources.player_ || world_.survivorRunController->IsPaused()) {
        return;
    }
    tankspecialfx::Charge(*world_.resources.neonGridRenderer_, world_.resources.player_->GetRailChargeMuzzle(),
                          world_.resources.player_->GetRailChargeRatio(), world_.combat.playTime_);
    for (const auto& mark : world_.resources.bulletManager_->GetMarkVisuals()) {
        for (int i = 0; i < mark.stacks; ++i) {
            const float angle = world_.combat.playTime_ * 1.6f + static_cast<float>(i) * 1.5707963f;
            const auto p = mark.position + myEngine::Vector3{std::cos(angle) * 1.3f, std::sin(angle) * 1.3f, .04f};
            tankspecialfx::Ring(*world_.resources.neonGridRenderer_, p, .13f, .04f, {1.4f, .45f, .9f, .7f});
        }
    }
    if (world_.resources.player_->GetEmpRatio() > 0) {
        const auto center = world_.resources.player_->GetWorldPosition();
        for (int i = 0; i < 3; ++i) {
            const float a = world_.combat.playTime_ * 7 + i * 2.0944f;
            const myEngine::Vector3 d{std::cos(a), std::sin(a), 0};
            world_.resources.neonGridRenderer_->QueueLine(center + d * 1.6f, center + d * 1.85f, .035f, {.7f, .4f, 1.5f, .32f});
        }
    }
    for (const auto& visual : world_.run.specialProjectileVisuals_) {
        if (visual.kind == Bullet::SpecialKind::Rail) {
            world_.resources.neonGridRenderer_->QueueLine(visual.position - visual.direction * 3.5f, visual.position, .15f,
                                                          {.6f, 1.6f, 2.1f, .65f});
            world_.resources.neonGridRenderer_->QueueLine(visual.position - visual.direction * 1.2f, visual.position, .06f,
                                                          {1.8f, 2.0f, 2.2f, .9f});
        }
    }
    for (const auto& flash : world_.run.specialCombatFlashes_) {
        const auto& event = flash.event;
        if (event.kind == Player::SpecialEventKind::RailShot) {
            const float alpha = 1 - flash.age / .24f;
            world_.resources.neonGridRenderer_->QueueLine(event.origin, flash.end, .12f, {.3f, 1.1f, 1.8f, alpha * .26f});
            tankspecialfx::Ring(*world_.resources.neonGridRenderer_, event.origin, .25f + flash.age * 4, .09f,
                                {1.3f, 1.5f, 2.0f, alpha * .7f});
        } else {
            tankspecialfx::Contact(*world_.resources.neonGridRenderer_, event.origin, flash.age,
                                   event.kind == Player::SpecialEventKind::LinkHit ? .6f : 1.0f, false);
        }
    }
    for (const auto& flash : world_.run.buildCombatFlashes_) {
        const auto& e = flash.event;
        const float alpha = (1 - flash.age / .30f);
        if (e.kind == BulletManager::BuildEventKind::Chain) {
            const auto delta = e.end - e.start;
            const auto side =
                myEngine::Length(delta) > .001f ? myEngine::Normalize(myEngine::Vector3{-delta.y, delta.x, 0}) : myEngine::Vector3{0, 1, 0};
            auto previous = e.start;
            for (int i = 1; i <= 5; ++i) {
                const auto next = e.start + delta * (i / 5.0f) + side * (i == 5 ? 0 : (i % 2 ? .18f : -.18f));
                world_.resources.neonGridRenderer_->QueueLine(previous, next, .045f, {.45f, 1.5f, 1.9f, alpha * .75f});
                previous = next;
            }
        } else {
            const auto color = e.kind == BulletManager::BuildEventKind::Reflection ? myEngine::Vector4{1.5f, .25f, 1.2f, alpha * .7f}
                                                                                   : myEngine::Vector4{1.5f, .8f, .35f, alpha * .65f};
            tankspecialfx::Ring(*world_.resources.neonGridRenderer_, e.start, .3f + flash.age * e.strength * 5, .055f, color);
        }
    }
}

} // namespace gameplay
