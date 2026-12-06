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

    // 発射間隔は秒で管理する。砲身グループ別の待ち時間も同じ更新で進める。
    player_.bulletCoolTime = (std::max)(0.0f, player_.bulletCoolTime - deltaTime);
    for (float& cooldown : player_.weaponGroupCooldowns_) {
        cooldown = (std::max)(0.0f, cooldown - deltaTime);
    }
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
    if (wantsPrimaryAttack) {

        if (const PlayerClassConfig* config = player_.GetCurrentClassConfig()) {
            const float baseReload = (player_.isBuffActive_ ? (player_.stats_.reloadSpeed * 0.7f) / myEngine::kFixedStepsPerSecond
                                                            : player_.stats_.reloadSpeed / myEngine::kFixedStepsPerSecond) *
                                     GetRunFireIntervalScale();
            myEngine::Vector3 recoilDir = myEngine::Normalize(player_.dir_) * -1.0f;
            float recoilPower = 0.01f;
            // オーバーヒートの間は撃てない（熱が無効なモードでは常に撃てる）。
            if (!player_.heat_.CanFire()) {
                return;
            }
            // 試作の武器：切り替え・リロードの間と、弾が無いときは撃てない。
            if (!player_.SurvivorAmmoReady(1)) {
                return;
            }
            if (FireConfiguredClass(*config, bulletManager, baseReload, recoilDir, recoilPower)) {
                if (player_.survivorRounds_ > 0) {
                    --player_.survivorRounds_;
                }
                player_.heat_.AddShot(player_.formTuning_.heatScale);
                ++player_.primaryAttackCount_;
                player_.velocity_ += recoilDir * recoilPower;
                myEngine::Audio::GetInstance()->PlayAudioSE(L"bulletShoot", 0.6f);
            }
            return;
        }

        // 現在の機体設定がない場合だけ、旧機体ごとの互換射撃へ進む。
        if (player_.bulletCoolTime <= 0.0f) {
            // 発射位置
            myEngine::Vector3 origin = player_.GetWorldPosition();

            // 攻撃パラメータを設定
            AttackParam param{};
            param.bulletSpeed = player_.stats_.bulletSpeed;
            param.bulletCount = 1;
            param.spreadAngleDeg = 5.0f;
            param.randomSpread = false;

            param.reflect = false;
            param.penetrate = false;
            param.cooldown = 1.0f;
            param.damage = static_cast<uint32_t>(player_.stats_.bulletDamage);
            ApplyRunProjectileRules(param);
            bool firedByClass = false;

            myEngine::Vector3 recoilDir = myEngine::Normalize(player_.dir_) * -1.0f;
            float recoilPower = 0.01f; // 射撃方向と逆向きに加える速度の大きさ。

            // 個別にクールタイムを設定するために先に設定
            float baseReload = (player_.isBuffActive_ ? (player_.stats_.reloadSpeed * 0.7f) / myEngine::kFixedStepsPerSecond
                                                      : player_.stats_.reloadSpeed / myEngine::kFixedStepsPerSecond) *
                               GetRunFireIntervalScale();
            player_.bulletCoolTime = baseReload;

            switch (player_.currentClass_) {
            case ClassType::Basic:
                // 既存の単発攻撃
                param.spreadAngleDeg = 10.0f;
                param.randomSpread = true;
                player_.bulletCoolTime = baseReload;
                if (player_.isBuffActive_) {
                    param.reflect = true;
                    player_.bulletCoolTime = baseReload * 0.6f;
                    param.spreadAngleDeg = 20.0f;
                }
                player_.attackController_.Fire(origin, player_.dir_, param, BulletOwner::kPlayer);
                firedByClass = true;
                if (!player_.barrels_.empty()) {
                    player_.barrels_[0].recoilOffset = 0.22f;
                    player_.barrels_[0].muzzleFlashTimer = player_.kMuzzleFlashDuration;
                }

                player_.SpawnCasing();
                break;

            case ClassType::Twin: {
                param.spreadAngleDeg = 2.0f;
                param.randomSpread = true;
                float offsetValue = 0.6f;                                             // 砲身の横幅
                myEngine::Vector3 rightDir = {-player_.dir_.y, player_.dir_.x, 0.0f}; // dir_に垂直なベクトル（右方向）

                if (player_.shootBarrelIndex_ == 0) {
                    // 左から発射
                    player_.attackController_.Fire(origin - rightDir * offsetValue, player_.dir_, param, BulletOwner::kPlayer);
                    firedByClass = true;
                    if (!player_.barrels_.empty()) {
                        player_.barrels_[0].recoilOffset = 0.22f;
                        player_.barrels_[0].muzzleFlashTimer = player_.kMuzzleFlashDuration;
                    }
                    player_.shootBarrelIndex_ = 1; // 次は右
                } else {
                    // 右から発射
                    player_.attackController_.Fire(origin + rightDir * offsetValue, player_.dir_, param, BulletOwner::kPlayer);
                    firedByClass = true;
                    if (player_.barrels_.size() > 1) {
                        player_.barrels_[1].recoilOffset = 0.22f;
                        player_.barrels_[1].muzzleFlashTimer = player_.kMuzzleFlashDuration;
                    }
                    player_.shootBarrelIndex_ = 0; // 次は左
                }

                // 次の砲身を撃つまでの待ち時間を、基準発射間隔の1/2.5にする。
                player_.bulletCoolTime = baseReload / 2.5f;
            } break;

            case ClassType::MachineGun:
                // 角度をランダムにずらす
                param.spreadAngleDeg = 30.0f;
                param.randomSpread = true;
                player_.attackController_.Fire(origin, player_.dir_, param, BulletOwner::kPlayer);
                firedByClass = true;
                if (!player_.barrels_.empty()) {
                    player_.barrels_[0].muzzleFlashTimer = player_.kMuzzleFlashDuration;
                }
                // リロード補正0.6倍
                player_.bulletCoolTime = baseReload * 0.6f;
                break;

            case ClassType::Overseer:
                // 弾は撃たず、ドローン管理関数を呼ぶ
                DroneShoot(bulletManager);
                firedByClass = true;
                // 反動なし
                recoilPower = 0.0f;
                break;

            case ClassType::Smasher:

                break;
            case ClassType::Triple:
                param.bulletCount = 1;
                param.spreadAngleDeg = 45.0f; // 扇状に広がる
                break;

            case ClassType::Bounder:
                param.reflect = true; // 壁で反射する互換射撃。
                param.bulletCount = 1;
                break;

            case ClassType::Assassin:
                // 弾速を1.5倍にし、射撃時にステルスを解除する。
                param.bulletSpeed *= 1.5f;
                player_.isStealth_ = false; // 撃ったら解除
                player_.stealthTimer_ = 0.0f;
                break;

            case ClassType::Ninja:
                // Ninjaの互換射撃条件。1発と拡散角15度を設定する。
                param.bulletCount = 1;
                param.spreadAngleDeg = 15.0f;
                // この互換射撃ではステルスを解除しない。
                break;
            }

            if (!firedByClass && player_.currentClass_ != ClassType::Smasher) {
                player_.attackController_.Fire(origin, player_.dir_, param, BulletOwner::kPlayer);
                if (!player_.barrels_.empty()) {
                    player_.barrels_[0].muzzleFlashTimer = player_.kMuzzleFlashDuration;
                }
                player_.SpawnCasing();
            }

            if (firedByClass || player_.currentClass_ != ClassType::Smasher) {
                ++player_.primaryAttackCount_;
            }
            player_.velocity_ += recoilDir * recoilPower;
            myEngine::Audio::GetInstance()->PlayAudioSE(L"bulletShoot", 0.6f);
        }
    } else if (!wantsPrimaryAttack) {
    }
}

void PlayerWeapons::DroneShoot(BulletManager* bulletManager)
{
    // 旧ドローン生成の待ち時間は呼び出しごとに1を減らす。Attackの秒単位の更新とは異なる。
    player_.bulletCoolTime--;

    const PlayerClassConfig* config = player_.GetCurrentClassConfig();
    int droneLimit = (std::max)(0, config ? config->maxDrones : 7);
    droneLimit = (std::min)(droneLimit, 6);
    const size_t maxDrones = static_cast<size_t>(droneLimit);
    if (player_.drones_.size() >= maxDrones) {
        player_.bulletCoolTime = 0.0f;
        return;
    }

    if (player_.bulletCoolTime <= 0.0f) {
        // 生成したドローンへ渡す初期速度。
        const float kBulletSpeed = 0.2f;
        myEngine::Vector3 velocity = player_.dir_ * kBulletSpeed;

        auto drone = std::make_unique<PlayerDrone>();
        drone->Initialize(player_.dir_ * 0.3f + player_.worldTransform_.translate, velocity);
        drone->SetAttackControllerBulletManager(bulletManager);
        ConfigureRunDrone(*drone);
        player_.drones_.push_back(std::move(drone));

        player_.bulletCoolTime = 1.0f;
    }
}

void PlayerWeapons::Smash(float deltaTime)
{
    if (player_.isSmash_) {
        return;
    }

    // キーを離したら突撃する
    if (player_.input_->IsMomentRelease(player_.input_->GetMouseState().rgbButtons[0], player_.input_->GetPreMouseState().rgbButtons[0])) {
        player_.smashDir_ = player_.dir_;
        player_.isSmash_ = true;
        myEngine::Vector3 recoilDir = myEngine::Normalize(player_.smashDir_);
        float recoilPower =
            myEngine::EaseInQuad(player_.smashCharge_) / 2.0f; // 蓄積量から突進速度の大きさを求め、次の行で上限を0.7に制限する。
        recoilPower = std::min(recoilPower, 0.7f);
        player_.velocity_ = recoilDir * recoilPower;
        return;
    }

    if (player_.input_->IsPress(player_.input_->GetMouseState().rgbButtons[0])) {
        if (player_.isBuffActive_) {
            player_.smashCharge_ += deltaTime * 5.0f;
        } else {
            player_.smashCharge_ += deltaTime;
        }
        if (player_.smashCharge_ >= player_.maxCharge_) {
            player_.smashCharge_ = player_.maxCharge_;
        }
    }
}

void PlayerWeapons::ApplyRunProjectileRules(AttackParam& param, bool applyFan) const
{
    (void)applyFan; // 旧APIの呼び出し互換用。現在はこの引数による扇状の複数弾を生成しない。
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
    const auto* config = player_.GetCurrentClassConfig();
    if (config && !config->barrels.empty()) {
        const auto& mount = config->barrels.front();
        const myEngine::Vector3 side{-aim.y, aim.x, 0};
        return player_.GetWorldPosition() + aim * mount.offset.x + side * mount.offset.y +
               player_.RotateDirection(aim, mount.angleDeg) * mount.muzzleForward;
    }
    return player_.GetWorldPosition() + aim * 1.7f;
}

void PlayerWeapons::FireHeatVent(BulletManager* bullets, float heat, float damagePerHeat)
{
    // 砲身の数によらず、車体の正面から1発だけ撃つ。見た目はため撃ちの弾（Rail）を、熱の量で太くして使う。
    const auto* config = player_.GetCurrentClassConfig();
    const myEngine::Vector3 aim = myEngine::NormalizeOr(player_.dir_, myEngine::Vector3{1, 0, 0}, .001f);
    const float fullness = (std::clamp)(heat / 100.0f, 0.0f, 1.5f);
    AttackParam param{};
    param.damage = static_cast<uint32_t>((std::max)(
        1.0f, std::round(player_.stats_.bulletDamage * (config ? config->bulletDamageScale : 1.0f) * heat * (std::max)(0.0f, damagePerHeat))));
    param.bulletSpeed = player_.stats_.bulletSpeed * (config ? config->bulletSpeedScale : 1.0f) * 1.5f;
    param.penetrate = true;
    ApplyRunProjectileRules(param);
    param.actorPierceCount = (std::max)(6 + static_cast<int>(fullness * 10.0f), param.actorPierceCount);
    param.bulletHp = (std::max)(4.0f + fullness * 8.0f, param.bulletHp);
    const myEngine::Vector3 muzzle = player_.GetWorldPosition() + aim * 1.7f;
    auto bullet = std::make_unique<Bullet>();
    bullet->Initialize(muzzle, aim * param.bulletSpeed, param.damage, kPlayer, false, param.bulletHp, param.bulletPenetration);
    bullet->ConfigureGrowth(0, param.actorPierceCount, 0);
    bullet->ConfigureSpecial(Bullet::SpecialKind::Rail, .5f + .6f * (std::min)(fullness, 1.0f), 1.6f);
    bullet->ConfigureShooterAbilities(param.shooterChain, param.shooterMark, param.shooterBoomerang, param.shooterKillBurst,
                                      param.shooterChainPower, param.shooterMarkPower, param.shooterBoomerangPower, param.shooterKillBurstPower);
    bullets->Add(std::move(bullet));
    if (player_.pendingSpecialCombatEvents_.size() < 32) {
        player_.pendingSpecialCombatEvents_.push_back({SpecialEventKind::RailShot, muzzle, aim, (std::min)(fullness, 1.0f)});
    }
    player_.velocity_ += aim * (-.08f - .08f * (std::min)(fullness, 1.0f));
}

void PlayerWeapons::FireSurvivorShot(BulletManager* bullets, const Player::SurvivorShot& shot)
{
    // 砲身の数によらず、車体の中心から1発だけ撃つ。威力と弾速は今の主砲を基準にする。
    const auto* config = player_.GetCurrentClassConfig();
    const myEngine::Vector3 aim = myEngine::NormalizeOr(shot.direction, myEngine::Vector3{1, 0, 0}, .001f);
    AttackParam param{};
    param.damage = static_cast<uint32_t>(
        (std::max)(1.0f, std::round(player_.stats_.bulletDamage * (config ? config->bulletDamageScale : 1.0f) * (std::max)(0.0f, shot.damageScale))));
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
        bullet->ConfigureBurn(player_.stats_.bulletDamage * (config ? config->bulletDamageScale : 1.0f) * shot.burnScale, shot.burnSeconds);
    }
    bullet->SetColorOverride(color);
    bullet->SetCritical(crit > 1.0f);
    bullets->Add(std::move(bullet));
}

void PlayerWeapons::FireRailShot(BulletManager* bullets, float charge, float power)
{
    const auto* config = player_.GetCurrentClassConfig();
    const myEngine::Vector3 aim = myEngine::NormalizeOr(player_.dir_, myEngine::Vector3{1, 0, 0}, .001f);
    const myEngine::Vector3 side{-aim.y, aim.x, 0};
    AttackParam param{};
    param.damage = static_cast<uint32_t>(
        (std::max)(1.0f,
                   std::round(player_.stats_.bulletDamage * (config ? config->bulletDamageScale : 1.0f) *
                              tankspecial::RailDamageScale(charge, power))));
    param.bulletSpeed = player_.stats_.bulletSpeed * (config ? config->bulletSpeedScale : 1.0f) * tankspecial::RailSpeedScale(charge);
    param.reflect = config && config->reflect;
    param.penetrate = true;
    ApplyRunProjectileRules(param);
    // 試作の光線砲は、ため撃ちが太く、多くの敵を貫く（既定は倍率1・足す数0で変わらない）。
    param.actorPierceCount = (std::max)(3, param.actorPierceCount) + player_.formTuning_.railExtraPierce;
    param.bulletHp = (std::max)(2.0f + charge * 3.0f, param.bulletHp);
    const size_t barrelCount = config && !config->barrels.empty() ? (std::min)(config->barrels.size(), size_t{8}) : 1;
    const bool alternate = config && config->alternateBarrels && barrelCount > 1;
    const size_t count = alternate ? 1 : barrelCount;
    for (size_t shot = 0; shot < count; ++shot) {
        const size_t index = alternate ? static_cast<size_t>(player_.shootBarrelIndex_) % barrelCount : shot;
        myEngine::Vector3 fire = aim, muzzle = player_.GetWorldPosition() + aim * 1.7f;
        float damageScale = 1, speedScale = 1;
        if (config && !config->barrels.empty()) {
            const auto& mount = config->barrels[index];
            if (!mount.fires) {
                continue;
            }
            fire = player_.RotateDirection(aim, mount.angleDeg);
            muzzle = player_.GetWorldPosition() + aim * mount.offset.x + side * mount.offset.y + fire * mount.muzzleForward;
            damageScale = mount.damageScale;
            speedScale = mount.projectileSpeedScale;
        }
        // 交互射撃では1本の威力に装備砲身数を掛ける。入力を離すたび、次の砲身へ進める。
        if (alternate) {
            damageScale *= static_cast<float>(barrelCount);
        }
        auto bullet = std::make_unique<Bullet>();
        bullet->Initialize(muzzle, fire * param.bulletSpeed * speedScale,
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
                                                       (config ? config->reloadScale : 1.0f) * GetRunFireIntervalScale());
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

void PlayerWeapons::ConfigureRunDrone(PlayerDrone& drone) const
{
    const PlayerClassConfig* config = player_.GetCurrentClassConfig();
    const bool isSwarm = config && config->usesDrone;
    // ドローンの威力（主砲に対する倍率）と発射間隔（秒）。ドローンを使う機体は強め・速め。
    const float damageScale = isSwarm ? 0.6f : 0.35f;
    const float reloadSeconds = isSwarm ? 0.5f : 0.75f;
    AttackParam param{};
    param.bulletSpeed = player_.stats_.bulletSpeed * (config ? config->bulletSpeedScale : 1.0f);
    param.bulletCount = 1;
    param.spreadAngleDeg = isSwarm && player_.runEvolutionActive_ ? config->spreadAngleDeg : (isSwarm ? 10.0f : 6.0f);
    param.randomSpread = param.spreadAngleDeg > 0.0f;
    param.reflect = config && config->reflect;
    param.damage = static_cast<uint32_t>((
        std::max)(1.0f,
                  std::round(player_.stats_.bulletDamage * (config ? config->bulletDamageScale : 1.0f) * damageScale)));
    if (player_.isBuffActive_) {
        param.reflect = true;
    }
    ApplyRunProjectileRules(param);
    param.bulletHp = (std::max)(param.bulletHp, 1.0f);
    param.bulletPenetration = (std::max)(param.bulletPenetration, 1.0f);
    // 基準フレーム同士の比率を秒単位のドローン発射間隔へ掛ける。
    const float reloadRatio = player_.stats_.reloadSpeed / player_.GetRunBaseReloadFrames();
    const float interval = reloadSeconds * reloadRatio * (player_.isBuffActive_ ? 0.7f : 1.0f) *
                           GetRunFireIntervalScale() * (player_.empJammerTimer_ > 0 ? 1.5f : 1.0f);
    drone.ConfigureRunAttack(param, interval);
    drone.SetRunExactDamage(0.0f);
}

bool PlayerWeapons::TryActivateSpecialAction()
{
    const PlayerClassConfig* config = player_.GetCurrentClassConfig();
    if (!config || player_.dashCooldown_ > 0.0f) {
        return false;
    }
    return ActivatePerfectDodge(*config);
}

bool PlayerWeapons::ActivatePerfectDodge(const PlayerClassConfig& config)
{
    const float staminaCost = (std::max)(0.0f, config.specialActionStaminaCost);
    if (player_.stats_.stamina < staminaCost) {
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
    player_.dashCooldown_ = player_.kDashCooldown * (std::max)(0.05f, config.specialActionCooldownScale);
    player_.stats_.stamina = (std::max)(0.0f, player_.stats_.stamina - staminaCost);
    return true;
}

bool PlayerWeapons::ActivateSaberCounter(const PlayerClassConfig& config)
{
    const bool hasMeleeWeapon = std::any_of(config.barrels.begin(), config.barrels.end(), [](const WeaponMountConfig& mount) {
        return mount.fires && mount.weaponType == WeaponType::Melee;
    });
    const float staminaCost = (std::max)(0.0f, config.specialActionStaminaCost);
    if (!hasMeleeWeapon || player_.stats_.stamina < staminaCost) {
        return false;
    }

    player_.saberCounterTimer_ = (std::max)(0.01f, config.saberCounterWindow);
    player_.dashCooldown_ = 1.0f * (std::max)(0.05f, config.specialActionCooldownScale);
    player_.stats_.stamina = (std::max)(0.0f, player_.stats_.stamina - staminaCost);
    return true;
}

void PlayerWeapons::TriggerSaberCounter(const PlayerClassConfig& config)
{
    const auto mountIt = std::find_if(config.barrels.begin(), config.barrels.end(), [](const WeaponMountConfig& mount) {
        return mount.fires && mount.weaponType == WeaponType::Melee;
    });
    if (mountIt == config.barrels.end()) {
        return;
    }

    const WeaponMountConfig& mount = *mountIt;
    const myEngine::Vector3 forward = myEngine::NormalizeOr(player_.dir_, myEngine::Vector3{1.0f, 0.0f, 0.0f});
    const myEngine::Vector3 right = {-forward.y, forward.x, 0.0f};
    MeleeSlashEvent event{};
    event.origin = player_.worldTransform_.translate + forward * mount.offset.x + right * mount.offset.y +
                   myEngine::Vector3{0.0f, 0.0f, mount.offset.z};
    event.direction = player_.RotateDirection(forward, mount.angleDeg);
    event.range = mount.meleeRange * config.saberCounterRangeScale;
    event.arcDeg = (std::max)(180.0f, mount.meleeArcDeg);
    event.width = mount.meleeWidth * 1.35f;
    event.duration = (std::max)(0.08f, mount.meleeDuration * 0.85f);
    event.windupDuration = 0.0f;
    event.recoveryDuration = 0.22f;
    event.comboStep = 2;
    event.damage =
        static_cast<uint32_t>((std::max)(1.0f, player_.stats_.bulletDamage * mount.damageScale * config.saberCounterDamageScale));
    event.color = {0.65f, 1.45f, 1.25f, 1.0f};
    // 命中判定と描画はシーンへ渡す斬撃イベントに予約し、ここでは受付を閉じて無敵とスローを要求する。
    player_.pendingMeleeSlashes_.push_back(event);
    player_.saberCounterTimer_ = 0.0f;
    player_.invincibleTimer_ = 0.28f;
    player_.requestSlow_ = true;
}

bool PlayerWeapons::FireConfiguredClass(const PlayerClassConfig& config, BulletManager* bulletManager, float baseReload,
                                        myEngine::Vector3& recoilDir, float& recoilPower)
{
    // ドローン生成の成功判定は射撃処理の受付を表し、新しい弾が登録された保証ではない。
    if (config.usesDrone) {
        if (player_.bulletCoolTime > 0.0f) {
            return false;
        }
        DroneShoot(bulletManager);
        recoilPower = 0.0f;
        player_.bulletCoolTime = baseReload * config.reloadScale;
        return true;
    }
    // この内訳は削除待ちの死亡弾も含む。ランの受付上限は生存数によるAddの上限とは別に判定する。
    if (bulletManager->GetBulletCounts().player >= 240) {
        return false;
    }

    AttackParam param{};
    param.bulletSpeed = player_.stats_.bulletSpeed * config.bulletSpeedScale;
    param.bulletCount = 1;
    param.spreadAngleDeg = config.spreadAngleDeg;
    param.randomSpread = config.randomSpread;
    param.reflect = config.reflect;
    param.penetrate = config.penetrate;
    param.cooldown = 1.0f;
    const float shotDamage = player_.stats_.bulletDamage * config.bulletDamageScale;
    param.damage = static_cast<uint32_t>((std::max)(1.0f, std::round(shotDamage)));
    ApplyRunProjectileRules(param);

    if (player_.isBuffActive_) {
        param.reflect = true;
        param.spreadAngleDeg += 10.0f;
    }

    std::vector<size_t> fireIndices;
    for (size_t i = 0; i < config.barrels.size(); ++i) {
        if (config.barrels[i].fires &&
            (config.barrels[i].weaponType == WeaponType::Projectile || config.barrels[i].weaponType == WeaponType::Laser ||
             config.barrels[i].weaponType == WeaponType::Mine || config.barrels[i].weaponType == WeaponType::Melee)) {
            fireIndices.push_back(i);
        }
    }
    if (fireIndices.empty()) {
        return false;
    }

    // 発射可能な砲身だけを集め、交互射撃で複数グループがある場合はグループ別の待ち時間を使う。
    std::vector<int> fireGroups;
    for (size_t index : fireIndices) {
        const int group = (std::max)(0, config.barrels[index].fireGroup);
        if (std::find(fireGroups.begin(), fireGroups.end(), group) == fireGroups.end()) {
            fireGroups.push_back(group);
        }
    }
    std::sort(fireGroups.begin(), fireGroups.end());
    const bool usesGroupCooldowns = config.alternateBarrels && !config.fireAllBarrels && fireGroups.size() > 1;
    int selectedGroupSlot = -1;

    if (config.alternateBarrels && !config.fireAllBarrels) {
        if (usesGroupCooldowns) {
            if (player_.weaponGroupCooldowns_.size() != fireGroups.size()) {
                player_.weaponGroupCooldowns_.assign(fireGroups.size(), 0.0f);
                player_.shootGroupIndex_ = 0;
            }
            // 前回の次のグループから、待ち時間が終わったグループを探す。
            for (size_t attempt = 0; attempt < fireGroups.size(); ++attempt) {
                const size_t slot = (static_cast<size_t>(player_.shootGroupIndex_) + attempt) % fireGroups.size();
                if (player_.weaponGroupCooldowns_[slot] <= 0.0f) {
                    selectedGroupSlot = static_cast<int>(slot);
                    break;
                }
            }
            if (selectedGroupSlot < 0) {
                player_.bulletCoolTime = 0.0f;
                return false;
            }
            const int selectedGroup = fireGroups[static_cast<size_t>(selectedGroupSlot)];
            std::vector<size_t> groupIndices;
            for (size_t index : fireIndices) {
                if ((std::max)(0, config.barrels[index].fireGroup) == selectedGroup) {
                    groupIndices.push_back(index);
                }
            }
            fireIndices = groupIndices;
            player_.shootGroupIndex_ = (selectedGroupSlot + 1) % static_cast<int>(fireGroups.size());
        } else {
            if (player_.bulletCoolTime > 0.0f) {
                return false;
            }
            const size_t selectableCount = fireIndices.size();
            const size_t index = fireIndices[player_.shootBarrelIndex_ % selectableCount];
            fireIndices = {index};
            player_.shootBarrelIndex_ = static_cast<int>((player_.shootBarrelIndex_ + 1) % selectableCount);
        }
    } else if (player_.bulletCoolTime > 0.0f) {
        return false;
    }

    const myEngine::Vector3 forward = myEngine::NormalizeOr(player_.dir_, myEngine::Vector3{1.0f, 0.0f, 0.0f});
    const myEngine::Vector3 right = {-forward.y, forward.x, 0.0f};
    bool firesMelee = false;
    float meleeComboResetTime = 0.90f;
    for (size_t index : fireIndices) {
        if (index < config.barrels.size() && config.barrels[index].weaponType == WeaponType::Melee) {
            firesMelee = true;
            meleeComboResetTime = config.barrels[index].meleeComboResetTime;
            break;
        }
    }
    if (firesMelee && player_.meleeComboTimer_ <= 0.0f) {
        player_.meleeComboStep_ = 0;
    }
    // 今回選ばれた全ての近接砲身でコンボ段階を共有し、次回用の段階は一度だけ進める。
    const int meleeComboStepForShot = (std::clamp)(player_.meleeComboStep_, 0, 2);
    float meleeActionDuration = 0.0f;
    if (firesMelee) {
        player_.meleeComboStep_ = (meleeComboStepForShot + 1) % 3;
        player_.meleeComboTimer_ = (std::max)(0.05f, meleeComboResetTime);
    }

    myEngine::Vector3 combinedRecoil{};
    float firedReloadScale = 1.0f;
    for (size_t index : fireIndices) {
        const WeaponMountConfig& barrelConfig = config.barrels[index];
        const myEngine::Vector3 fireDir = player_.RotateDirection(forward, barrelConfig.angleDeg);
        combinedRecoil = combinedRecoil + fireDir * (-(std::max)(0.0f, barrelConfig.recoilScale));
        firedReloadScale = (std::max)(firedReloadScale, barrelConfig.reloadScale);
        // 砲身の前後・横方向のオフセットを自機のXY軸へ変換し、Zオフセットはそのまま加える。
        const myEngine::Vector3 mountBase = player_.worldTransform_.translate + forward * barrelConfig.offset.x +
                                            right * barrelConfig.offset.y + myEngine::Vector3{0.0f, 0.0f, barrelConfig.offset.z};
        const myEngine::Vector3 muzzle = mountBase + fireDir * barrelConfig.muzzleForward;
        AttackParam mountParam = param;
        mountParam.damage = static_cast<uint32_t>(
            (std::max)(1.0f, static_cast<float>(param.damage) * barrelConfig.damageScale));
        // レーザー・地雷・斬撃はシーン側の更新へ予約する。通常の弾はAttackControllerを通して追加する。
        if (barrelConfig.weaponType == WeaponType::Laser) {
            LaserShotEvent event{};
            event.origin = muzzle;
            event.direction = fireDir;
            event.range = barrelConfig.laserRange;
            event.width = barrelConfig.laserWidth;
            event.duration = barrelConfig.laserDuration;
            event.damageInterval = barrelConfig.laserDamageInterval;
            event.damage = mountParam.damage;
            event.color = barrelConfig.effectColor;
            player_.pendingLaserShots_.push_back(event);
        } else if (barrelConfig.weaponType == WeaponType::Mine) {
            MineDropEvent event{};
            event.position = muzzle;
            event.radius = barrelConfig.mineRadius;
            event.fuseTime = barrelConfig.mineFuseTime;
            event.lifeTime = barrelConfig.mineLifeTime;
            event.damage = mountParam.damage;
            event.color = barrelConfig.effectColor;
            player_.pendingMineDrops_.push_back(event);
        } else if (barrelConfig.weaponType == WeaponType::Melee) {
            const float meleeDamageScale = meleeComboStepForShot == 0   ? barrelConfig.meleeCombo1DamageScale
                                           : meleeComboStepForShot == 1 ? barrelConfig.meleeCombo2DamageScale
                                                                        : barrelConfig.meleeCombo3DamageScale;
            const float meleeRangeScale = meleeComboStepForShot == 0   ? barrelConfig.meleeCombo1RangeScale
                                          : meleeComboStepForShot == 1 ? barrelConfig.meleeCombo2RangeScale
                                                                       : barrelConfig.meleeCombo3RangeScale;
            const float meleeWindup = meleeComboStepForShot == 0   ? barrelConfig.meleeCombo1Windup
                                      : meleeComboStepForShot == 1 ? barrelConfig.meleeCombo2Windup
                                                                   : barrelConfig.meleeCombo3Windup;
            const float meleeRecovery = meleeComboStepForShot == 0   ? barrelConfig.meleeCombo1Recovery
                                        : meleeComboStepForShot == 1 ? barrelConfig.meleeCombo2Recovery
                                                                     : barrelConfig.meleeCombo3Recovery;
            MeleeSlashEvent event{};
            event.origin = mountBase;
            event.direction = fireDir;
            event.range = barrelConfig.meleeRange * meleeRangeScale;
            event.arcDeg = barrelConfig.meleeArcDeg;
            event.width = barrelConfig.meleeWidth;
            event.duration = barrelConfig.meleeDuration;
            event.windupDuration = meleeWindup;
            event.recoveryDuration = meleeRecovery;
            event.damage = static_cast<uint32_t>((std::max)(1.0f, static_cast<float>(mountParam.damage) * meleeDamageScale));
            event.color = barrelConfig.effectColor;
            event.comboStep = meleeComboStepForShot;
            player_.pendingMeleeSlashes_.push_back(event);
            meleeActionDuration = (std::max)(meleeActionDuration, meleeWindup + barrelConfig.meleeDuration + meleeRecovery);
        } else {
            const size_t active = bulletManager->GetBulletCounts().player;
            if (active >= 240) {
                break;
            }
            mountParam.bulletCount = (std::min)(mountParam.bulletCount, static_cast<int>(240 - active));
            mountParam.bulletSpeed *= barrelConfig.projectileSpeedScale;
            player_.attackController_.FireFromMuzzle(muzzle, fireDir, mountParam, BulletOwner::kPlayer);
            if (index < player_.barrels_.size()) {
                player_.barrels_[index].muzzleFlashTimer = player_.kMuzzleFlashDuration;
            }
            player_.SpawnCasing();
        }
        if (index < player_.barrels_.size()) {
            player_.barrels_[index].recoilOffset = 0.22f;
        }
    }

    // 発射間隔は秒。今回の斬撃が終わる時間も含め、選択したグループだけ、または全体の待ち時間を更新する。
    const float reloadTime = (std::max)(baseReload * config.reloadScale * firedReloadScale, meleeActionDuration);
    if (usesGroupCooldowns && selectedGroupSlot >= 0 && static_cast<size_t>(selectedGroupSlot) < player_.weaponGroupCooldowns_.size()) {
        player_.weaponGroupCooldowns_[static_cast<size_t>(selectedGroupSlot)] = reloadTime;
        player_.bulletCoolTime = 0.0f;
    } else {
        player_.bulletCoolTime = reloadTime;
    }
    const float combinedRecoilLength = myEngine::Length(combinedRecoil);
    if (combinedRecoilLength > 0.0001f) {
        recoilDir = combinedRecoil * (1.0f / combinedRecoilLength);
        recoilPower = config.recoilPower * combinedRecoilLength;
    } else {
        recoilDir = myEngine::Normalize(player_.dir_) * -1.0f;
        recoilPower = 0.0f;
    }
    return true;
}

void PlayerWeapons::ResetAdditionalAbilities()
{
    player_.empJammerTimer_ = 0;
}
