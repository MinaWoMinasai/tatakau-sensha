#include "game/player/combat/PlayerWeapons.h"
#include "FixedTimestep.h"
#include "game/player/combat/PlayerSystems.h"
#include "game/player/actor/Player.h"
#include "game/weapon/CombatTypes.h"
#include "Player.h"
#include "game/player/PlayerMovement.h"
#include "game/enemy/visual/NeonDepthPlacement.h"
#include "StartupTrace.h"
#include "Stage.h"
#include "game/exp/ExpEnemy.h"
#include "game/enemy/actor/Enemy.h"
#include "game/exp/EnemyManager.h"
#include "Audio.h"
#include "game/ui/NeonTextEffect.h"
#include "ObjectPostEffect.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

void PlayerWeapons::Attack(BulletManager* bulletManager, float deltaTime)
{
    // 部屋移動後の入力解除待ちでは、射撃だけでなく発射間隔の時計も進めない。
    if (player_.runRoomAwaitInputRelease_) {
        return;
    }

    // 発射間隔は秒で管理する。
    player_.bulletCoolTime = (std::max)(0.0f, player_.bulletCoolTime - deltaTime);
    player_.heat_.Update(deltaTime);
    if (player_.partEffects_.loaderRamp) {
        // 3秒撃ち続けると最大。撃つのをやめると0.5秒で戻る。
        const bool firing = (player_.demoInputEnabled_ ? player_.demoShoot_
                                                       : player_.IsAutoFiring() || player_.input_->IsPress(player_.input_->GetMouseState().rgbButtons[0])) &&
                            player_.heat_.CanFire();
        player_.loaderRamp_ = (std::clamp)(player_.loaderRamp_ + (firing ? deltaTime / 3.0f : -deltaTime * 2.0f), 0.0f, 1.0f);
    }

    // 自動で撃つ（ランの機体）ときは、押さなくても向いている方へずっと撃つ。
    bool wantsPrimaryAttack = player_.demoInputEnabled_
                                  ? player_.demoShoot_
                                  : player_.IsAutoFiring() || player_.input_->IsPress(player_.input_->GetMouseState().rgbButtons[0]);
#if defined(USE_IMGUI) && !defined(NDEBUG)
    wantsPrimaryAttack = wantsPrimaryAttack || player_.debugAutoFireEnabled_;
#endif
    // 試作の長砲身：右クリックを押している間ためて、離すと貫通する弾を撃つ。熱を使い、ためている間は主砲を撃たない。
    if (player_.HasRailChargeForm()) {
        const bool held = player_.demoInputEnabled_ ? player_.demoSpecialHold_
                                                    : player_.input_->IsPress(player_.input_->GetMouseState().rgbButtons[1]);
        const float charge = player_.railCharge_.Step(held, deltaTime,
                                                      player_.heat_.CanFire() && bulletManager != nullptr &&
                                                          player_.SurvivorAmmoReady(player_.survivorRailCost_));
        if (charge >= 0.0f) {
            const auto& tuning = player_.formTuning_;
            FireRailShot(bulletManager, charge, tuning.railPower);
            if (player_.survivorRounds_ >= 0) {
                player_.survivorRounds_ -= player_.survivorRailCost_;
            }
            player_.heat_.AddHeat(tuning.railHeatBase +
                                  tuning.railHeatPerCharge * (std::min)(charge, tankspecial::kRailMaxChargeSeconds));
            return;
        }
        if (player_.railCharge_.held) {
            return;
        }
    }
    // オーバーヒートの間は撃てない（熱が無効なモードでは常に撃てる）。
    if (!wantsPrimaryAttack || !player_.heat_.CanFire()) {
        return;
    }
    // 試作の武器：切り替え・リロードの間と、弾が無いときは撃てない。
    if (!player_.SurvivorAmmoReady(1)) {
        return;
    }
    if (FireMainGun(bulletManager)) {
        if (player_.survivorRounds_ > 0) {
            --player_.survivorRounds_;
        }
        player_.heat_.AddShot(player_.formTuning_.heatScale);
        ++player_.primaryAttackCount_;
        myEngine::Audio::GetInstance()->PlayAudioSE(L"bulletShoot", 0.6f);
    }
}

void PlayerWeapons::ApplyRunProjectileRules(AttackParam& param) const
{
    // ランが無効でも、発射数と衝突時の分裂数はここで初期化する。
    param.bulletCount = 1;
    param.impactSplitCount = 0;
    // ランの自機の弾は、敵弾と打ち消し合う（耐久1・打ち消す力1）。
    param.bulletHp = player_.runModifiers_.enabled ? 1.0f : 0.0f;
    param.bulletPenetration = param.bulletHp;
    if (player_.runModifiers_.enabled) {
        param.shooterMark = player_.runModifiers_.markDetonation;
        param.shooterMarkPower = 1.0f;
        param.actorPierceCount = 0;
        // 反射砲：壁で跳ね返る弾にする（跳ね返りには反射の印も要る）。
        if (player_.runModifiers_.survivorWallBounces > 0) {
            param.maxWallBounces = player_.runModifiers_.survivorWallBounces;
            param.reflect = true;
        }
        // 形態ごとの弾の色。
        const auto& color = player_.formTuning_.bulletColor;
        param.bulletColor[0] = color.x;
        param.bulletColor[1] = color.y;
        param.bulletColor[2] = color.z;
        param.bulletColor[3] = color.w;
    }
}

float PlayerWeapons::GetRunFireIntervalScale() const
{
    // 発射頻度の増加を間隔の逆数へ変換する。1未満の値ほど次の射撃までの待ち時間が短い。
    float scale = 1.0f;
    // 試作の装填機の3段：撃ち続けるほど、連射が最大で +35% まで速くなる。
    if (player_.partEffects_.loaderRamp) {
        scale /= 1.0f + 0.35f * player_.loaderRamp_;
    }
    return scale;
}

myEngine::Vector3 PlayerWeapons::GetRailChargeMuzzle() const
{
    const myEngine::Vector3 aim = myEngine::NormalizeOr(player_.dir_, myEngine::Vector3{1, 0, 0}, .001f);
    const GunBarrelConfig& barrel = player_.mainGun_.barrels.front();
    const myEngine::Vector3 side{-aim.y, aim.x, 0};
    return player_.GetWorldPosition() + aim * barrel.offset.x + side * barrel.offset.y +
           player_.RotateDirection(aim, barrel.angleDeg) * barrel.muzzleForward;
}

void PlayerWeapons::FireSurvivorShot(BulletManager* bullets, const Player::SurvivorShot& shot)
{
    // 砲身の数によらず、車体の中心から1発だけ撃つ。威力と弾速は今の主砲を基準にする。
    const MainGunConfig& gun = player_.mainGun_;
    const myEngine::Vector3 aim = myEngine::NormalizeOr(shot.direction, myEngine::Vector3{1, 0, 0}, .001f);
    AttackParam param{};
    param.damage = static_cast<uint32_t>(
        (std::max)(1.0f, std::round(player_.stats_.bulletDamage * gun.bulletDamageScale * (std::max)(0.0f, shot.damageScale))));
    param.bulletSpeed = player_.stats_.bulletSpeed * (std::max)(0.05f, shot.speedScale);
    ApplyRunProjectileRules(param);
    param.actorPierceCount = (std::max)(shot.pierce, param.actorPierceCount);
    if (shot.bulletHp > 0.0f) {
        param.bulletHp = (std::max)(param.bulletHp, shot.bulletHp);
    }
    // 共通パーク（計画書 p8 の F4）：会心で威力2倍、大きな弾頭で弾と当たった所の爆発が大きくなる。
    // 会心の弾の見た目は変えない（計画書 p9 の H2）。会心は当たったときの数字で見せる。
    const auto& perks = player_.survivorPerkEffects_;
    const float crit = player_.RollSurvivorCrit();
    if (crit > 1.0f) {
        param.damage = static_cast<uint32_t>(std::round(static_cast<float>(param.damage) * crit));
    }
    const float size = (std::min)(2.4f, shot.size * perks.areaScale);
    const myEngine::Vector4 color = shot.color;
    const myEngine::Vector3 muzzle = shot.useOrigin ? shot.origin + aim * 0.4f : player_.GetWorldPosition() + aim * 1.2f;
    auto bullet = std::make_unique<Bullet>();
    bullet->Initialize(muzzle, aim * param.bulletSpeed, param.damage, kPlayer, false, param.bulletHp, param.bulletPenetration);
    bullet->ConfigureGrowth(0, param.actorPierceCount, 0);
    bullet->ConfigureShooterAbilities(param.shooterChain, param.shooterMark, param.shooterBoomerang, param.shooterKillBurst,
                                      param.shooterChainPower, param.shooterMarkPower, param.shooterBoomerangPower, param.shooterKillBurstPower);
    bullet->ConfigureVisualScale(size, size);
    bullet->ConfigureBlast(shot.blastRadius * perks.areaScale, shot.blastCenter, shot.blastSplash);
    if (shot.burnScale > 0.0f) {
        bullet->ConfigureBurn(player_.stats_.bulletDamage * gun.bulletDamageScale * shot.burnScale, shot.burnSeconds);
    }
    bullet->SetColorOverride(color);
    bullet->SetCritical(crit > 1.0f);
    bullets->Add(std::move(bullet));
}

void PlayerWeapons::FireRailShot(BulletManager* bullets, float charge, float power)
{
    const MainGunConfig& gun = player_.mainGun_;
    const myEngine::Vector3 aim = myEngine::NormalizeOr(player_.dir_, myEngine::Vector3{1, 0, 0}, .001f);
    const myEngine::Vector3 side{-aim.y, aim.x, 0};
    AttackParam param{};
    param.damage = static_cast<uint32_t>(
        (std::max)(1.0f,
                   std::round(player_.stats_.bulletDamage * gun.bulletDamageScale *
                              tankspecial::RailDamageScale(charge, power))));
    param.bulletSpeed = player_.stats_.bulletSpeed * gun.bulletSpeedScale * tankspecial::RailSpeedScale(charge);
    param.penetrate = true;
    ApplyRunProjectileRules(param);
    // 試作の光線砲は、ため撃ちが太く、多くの敵を貫く（既定は倍率1・足す数0で変わらない）。
    param.actorPierceCount = (std::max)(3, param.actorPierceCount) + player_.formTuning_.railExtraPierce;
    param.bulletHp = (std::max)(2.0f + charge * 3.0f, param.bulletHp);
    const size_t barrelCount = (std::min)(gun.barrels.size(), size_t{8});
    const bool alternate = gun.alternateBarrels && barrelCount > 1;
    const size_t count = alternate ? 1 : barrelCount;
    for (size_t shot = 0; shot < count; ++shot) {
        const size_t index = alternate ? static_cast<size_t>(player_.shootBarrelIndex_) % barrelCount : shot;
        const GunBarrelConfig& barrel = gun.barrels[index];
        const myEngine::Vector3 fire = player_.RotateDirection(aim, barrel.angleDeg);
        const myEngine::Vector3 muzzle =
            player_.GetWorldPosition() + aim * barrel.offset.x + side * barrel.offset.y + fire * barrel.muzzleForward;
        // 交互射撃では1本の威力に砲身の数を掛ける。入力を離すたび、次の砲身へ進める。
        const float damageScale = alternate ? static_cast<float>(barrelCount) : 1.0f;
        auto bullet = std::make_unique<Bullet>();
        bullet->Initialize(muzzle, fire * param.bulletSpeed,
                           static_cast<uint32_t>((std::max)(1.0f, std::round(static_cast<float>(param.damage) * damageScale))), kPlayer,
                           param.reflect, param.bulletHp, param.bulletPenetration);
        bullet->ConfigureGrowth(param.maxWallBounces, param.actorPierceCount, 0);
        bullet->ConfigureSpecial(Bullet::SpecialKind::Rail, (.35f + .30f * charge) * player_.formTuning_.railWidthScale, 1.6f);
        bullet->SetColorOverride(player_.formTuning_.bulletColor);
        bullet->ConfigureShooterAbilities(param.shooterChain, param.shooterMark, param.shooterBoomerang, param.shooterKillBurst,
                                          param.shooterChainPower, param.shooterMarkPower, param.shooterBoomerangPower,
                                          param.shooterKillBurstPower);
        bullets->Add(std::move(bullet));
        if (index < player_.barrels_.size()) {
            player_.barrels_[index].muzzleFlashTimer = player_.kMuzzleFlashDuration;
            player_.barrels_[index].recoilOffset = .32f;
        }
        if (player_.pendingSpecialCombatEvents_.size() < 32) {
            player_.pendingSpecialCombatEvents_.push_back({SpecialEventKind::RailShot, muzzle, fire, charge});
        }
    }
    if (alternate) {
        player_.shootBarrelIndex_ = static_cast<int>((static_cast<size_t>(player_.shootBarrelIndex_) + 1) % barrelCount);
    }
    player_.bulletCoolTime = tankspecial::RailRecovery(player_.stats_.reloadSpeed / myEngine::kFixedStepsPerSecond *
                                                       gun.reloadScale * GetRunFireIntervalScale());
    player_.velocity_ += aim * (-.04f - .035f * charge);
    ++player_.primaryAttackCount_;
    ++player_.specialCombatStats_.railShots;
}

void PlayerWeapons::SetRunHomingTargets(const std::vector<myEngine::Vector3>& targets)
{
    const size_t count = (std::min)(targets.size(), size_t{48});
    player_.runHomingTargets_.assign(targets.begin(), targets.begin() + count);
}

void PlayerWeapons::UpdateRunProjectiles(BulletManager* bulletManager, float deltaTime)
{
    if (!player_.runModifiers_.homing || deltaTime <= 0.0f ||
        player_.runHomingTargets_.empty()) {
        return;
    }
    const float homingTurnRate = TankHomingTurnRate(player_.runModifiers_) *
                                 (player_.empJammerTimer_ > 0 ? .55f : 1.0f);
    // 帰還中を除く自機弾を最大240個まで調べる。静止弾もこの調査枠には含める。
    size_t steered = 0;
    for (Bullet* bullet : bulletManager->GetBulletPtrs()) {
        if (!bullet || bullet->IsDead() || bullet->GetOwner() != BulletOwner::kPlayer) {
            continue;
        }
        if (bullet->GetIsReturning()) {
            continue;
        }
        if (++steered > 240) {
            break;
        }
        myEngine::Vector3 direction = bullet->GetMove();
        const float speed = myEngine::Length(direction);
        if (speed < 0.001f) {
            continue;
        }
        direction = direction / speed;
        float nearestSquared = 14.0f * 14.0f;
        myEngine::Vector3 targetDirection{};
        bool found = false;
        // XY平面で距離0.2以上・14未満、かつ前方の対象から最も近いものを選ぶ。壁の遮蔽は調べない。
        for (const myEngine::Vector3& target : player_.runHomingTargets_) {
            myEngine::Vector3 offset = target - bullet->GetWorldPosition();
            offset.z = 0.0f;
            const float distanceSquared = offset.x * offset.x + offset.y * offset.y;
            if (distanceSquared < 0.04f || distanceSquared >= nearestSquared) {
                continue;
            }
            const myEngine::Vector3 candidate = offset / std::sqrt(distanceSquared);
            if (direction.x * candidate.x + direction.y * candidate.y < 0.35f) {
                continue;
            }
            nearestSquared = distanceSquared;
            targetDirection = candidate;
            found = true;
        }
        if (!found) {
            continue;
        }
        const float dot = (std::clamp)(direction.x * targetDirection.x + direction.y * targetDirection.y, -1.0f, 1.0f);
        const float targetTurn = homingTurnRate;
        // 回頭速度はラジアン/秒。目標を越えない角度に制限し、度へ直して元の速さを保った速度の向きを設定する。
        // ここでは位置を進めない。設定した速度による位置更新はBullet::Updateが行う。
        const float turn = (std::min)(std::acos(dot), targetTurn * deltaTime);
        const float cross = direction.x * targetDirection.y - direction.y * targetDirection.x;
        const float signedDegrees = turn * (cross < 0.0f ? -1.0f : 1.0f) * (180.0f / 3.1415926535f);
        bullet->SetVelocity(player_.RotateDirection(direction, signedDegrees) * speed);
    }
}

bool PlayerWeapons::TryStartDash()
{
    constexpr float kStaminaCost = 1.0f;
    if (player_.dashCooldown_ > 0.0f || player_.stats_.stamina < kStaminaCost) {
        return false;
    }

    myEngine::Vector3 dashDir = player_.inputDir_;
    if (myEngine::Length(dashDir) < 0.01f) {
        dashDir = player_.dir_;
    }
    if (myEngine::Length(dashDir) < 0.01f) {
        return false;
    }

    const myEngine::Vector3 direction = myEngine::Normalize(dashDir);
    // ランではダッシュを速くする。
    const float speed = player_.kDashSpeed * (player_.runModifiers_.enabled ? 1.85f : 1.0f);
    player_.velocity_ = {TankDashMomentum(player_.velocity_.x, direction.x, speed),
                         TankDashMomentum(player_.velocity_.y, direction.y, speed), 0};
    // 新しいダッシュでだけ体当たり履歴を解除する。接触が続いても同じ対象へ繰り返し適用しない。
    player_.dashImpactTargets_.clear();
    ++player_.dashStartedCount_;
    player_.isDashing_ = true;
    player_.dashTimer_ = player_.kDashDuration;
    player_.dashCooldown_ = player_.kDashCooldown;
    player_.stats_.stamina = (std::max)(0.0f, player_.stats_.stamina - kStaminaCost);
    return true;
}

bool PlayerWeapons::FireMainGun(BulletManager* bulletManager)
{
    // 自機の弾の数の上限。削除待ちの弾も含めて数える（Add の上限とは別に見る）。
    constexpr size_t kMaxPlayerBullets = 240;
    if (player_.bulletCoolTime > 0.0f || bulletManager->GetBulletCounts().player >= kMaxPlayerBullets) {
        return false;
    }

    const MainGunConfig& gun = player_.mainGun_;
    AttackParam param{};
    param.bulletSpeed = player_.stats_.bulletSpeed * gun.bulletSpeedScale;
    param.spreadAngleDeg = gun.spreadAngleDeg;
    param.randomSpread = gun.randomSpread;
    param.damage = static_cast<uint32_t>((std::max)(1.0f, std::round(player_.stats_.bulletDamage * gun.bulletDamageScale)));
    ApplyRunProjectileRules(param);

    // 交互に撃つなら次の1本、そうでなければ全部の砲身から撃つ。
    size_t first = 0;
    size_t count = gun.barrels.size();
    if (gun.alternateBarrels) {
        first = static_cast<size_t>(player_.shootBarrelIndex_) % count;
        player_.shootBarrelIndex_ = static_cast<int>((first + 1) % count);
        count = 1;
    }

    const myEngine::Vector3 forward = myEngine::NormalizeOr(player_.dir_, myEngine::Vector3{1.0f, 0.0f, 0.0f});
    const myEngine::Vector3 right = {-forward.y, forward.x, 0.0f};
    myEngine::Vector3 recoil{};
    for (size_t index = first; index < first + count; ++index) {
        const GunBarrelConfig& barrel = gun.barrels[index];
        const myEngine::Vector3 fireDir = player_.RotateDirection(forward, barrel.angleDeg);
        recoil = recoil - fireDir;
        if (bulletManager->GetBulletCounts().player >= kMaxPlayerBullets) {
            break;
        }
        // 砲身の前後・横方向のオフセットを自機のXY軸へ変換し、Zオフセットはそのまま加える。
        const myEngine::Vector3 muzzle = player_.worldTransform_.translate + forward * barrel.offset.x + right * barrel.offset.y +
                                         myEngine::Vector3{0.0f, 0.0f, barrel.offset.z} + fireDir * barrel.muzzleForward;
        player_.attackController_.FireFromMuzzle(muzzle, fireDir, param, BulletOwner::kPlayer);
        player_.SpawnCasing();
        player_.barrels_[index].muzzleFlashTimer = player_.kMuzzleFlashDuration;
        player_.barrels_[index].recoilOffset = 0.22f;
    }

    player_.bulletCoolTime = player_.stats_.reloadSpeed / myEngine::kFixedStepsPerSecond * GetRunFireIntervalScale() * gun.reloadScale;
    // 撃った向きと逆に押される。砲身の数だけ強くなり、左右に開いた分は打ち消し合う。
    constexpr float kRecoilPower = 0.01f;
    player_.velocity_ += recoil * kRecoilPower;
    return true;
}

void PlayerWeapons::ResetAdditionalAbilities()
{
    player_.empJammerTimer_ = 0;
}
