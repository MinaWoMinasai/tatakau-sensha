#include "game/player/combat/PlayerWeapons.h"
#include "Audio.h"
#include "BulletManager.h"
#include "Calculation.h"
#include "FixedTimestep.h"
#include "ParticleManager.h"
#include "game/weapon/CombatTypes.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace {
constexpr float kMuzzleFlashSeconds = 0.06f;
constexpr float kShotVolume = 0.6f;
// 自機の弾の数の上限。削除待ちの弾も含めて数える（Add の上限とは別に見る）。
constexpr size_t kMaxPlayerBullets = 240;

// 撃ち続けると速くなる装填機。最大になるまで・戻るまでの秒と、最大のときに増える連射の割合。
constexpr float kLoaderRampSeconds = 3.0f;
constexpr float kLoaderCoolSeconds = 0.5f;
constexpr float kLoaderMaxBonus = 0.35f;

// 撃ったときの押し返しと、砲身の引っこみ。
constexpr float kRecoilPower = 0.01f;
constexpr float kBarrelKick = 0.22f;
constexpr float kMinShotSpeedScale = 0.05f;

// ため撃ち。溜め具合（0〜1）で、弾の半径と反動が増える。
constexpr float kRailRadius = 0.35f;
constexpr float kRailRadiusPerCharge = 0.30f;
constexpr float kRailLifetime = 1.6f;
constexpr float kRailRecoil = 0.04f;
constexpr float kRailRecoilPerCharge = 0.035f;
constexpr float kRailBarrelKick = 0.32f;
constexpr size_t kMaxSpecialEvents = 32;

// 弾の誘導。
constexpr size_t kMaxSteeredBullets = 240;
constexpr float kJammedTurnScale = 0.55f;
constexpr float kHomingRange = 14.0f;
constexpr float kHomingMinDistance = 0.2f;
constexpr float kHomingMinForward = 0.35f; // 進む向きとの内積。これより横や後ろの相手は追わない
} // namespace

void PlayerWeapons::SetBulletManager(BulletManager* bullets)
{
    attackController_.SetBulletManager(bullets);
    bullets_ = bullets;
}

myEngine::Vector3 PlayerWeapons::Update(const Carrier& carrier, const Trigger& trigger, float deltaTime)
{
    myEngine::Vector3 push{};
    // 発射間隔は秒で管理する。
    coolTime_ = (std::max)(0.0f, coolTime_ - deltaTime);
    heat_.Update(deltaTime);
    if (partEffects_.loaderRamp) {
        // 3秒撃ち続けると最大。撃つのをやめると0.5秒で戻る。
        const bool firing = trigger.fire && heat_.CanFire();
        loaderRamp_ = (std::clamp)(loaderRamp_ + (firing ? deltaTime / kLoaderRampSeconds : -deltaTime / kLoaderCoolSeconds), 0.0f, 1.0f);
    }
    if (!bullets_) {
        return push;
    }

    // ため撃ちの主砲：右クリックを押している間ためて、離すと貫通する弾を撃つ。熱を使い、ためている間は主砲を撃たない。
    if (mainGun_.railCharge) {
        const float charge = railCharge_.Step(trigger.special, deltaTime, heat_.CanFire() && HasAmmo(railCost_));
        if (charge >= 0.0f) {
            FireRailShot(carrier, charge, formTuning_.railPower, push);
            if (rounds_ >= 0) {
                rounds_ -= railCost_;
            }
            heat_.AddHeat(formTuning_.railHeatBase +
                          formTuning_.railHeatPerCharge * (std::min)(charge, tankspecial::kRailMaxChargeSeconds));
            return push;
        }
        if (railCharge_.held) {
            return push;
        }
    }
    // オーバーヒートの間（熱が無効なら常に撃てる）と、弾が無いときは撃てない。
    if (!trigger.fire || !heat_.CanFire() || !HasAmmo(1)) {
        return push;
    }
    if (FireMainGun(carrier, push)) {
        if (rounds_ > 0) {
            --rounds_;
        }
        heat_.AddShot(formTuning_.heatScale);
        ++primaryAttackCount_;
        myEngine::Audio::GetInstance()->PlayAudioSE(L"bulletShoot", kShotVolume);
    }
    return push;
}

void PlayerWeapons::Equip(const MainGunConfig& gun, const SurvivorFormTuning& tuning)
{
    mainGun_ = gun;
    formTuning_ = tuning;
    coolTime_ = 0.0f;
    nextBarrel_ = 0;
    railCharge_.Reset();
    barrelKicks_.assign(mainGun_.barrels.size(), BarrelKick{});
}

void PlayerWeapons::ResetForRoom()
{
    railCharge_.Reset();
    pendingSpecialEvents_.clear();
    coolTime_ = 0.0f;
    nextBarrel_ = 0;
    homingTargets_.clear();
    barrelKicks_.assign(barrelKicks_.size(), BarrelKick{});
}

void PlayerWeapons::KickBarrel(size_t barrel, float recoil)
{
    if (barrel < barrelKicks_.size()) {
        barrelKicks_[barrel] = {recoil, kMuzzleFlashSeconds};
    }
}

void PlayerWeapons::UpdateBarrelKicks(float deltaTime)
{
    constexpr float kRecoilReturn = 0.055f;
    for (BarrelKick& kick : barrelKicks_) {
        kick.recoil = (std::max)(0.0f, kick.recoil - kRecoilReturn * deltaTime * myEngine::kFixedStepsPerSecond);
        kick.flashSeconds = (std::max)(0.0f, kick.flashSeconds - deltaTime);
    }
}

float PlayerWeapons::GetBarrelRecoil(size_t barrel) const
{
    return barrel < barrelKicks_.size() ? barrelKicks_[barrel].recoil : 0.0f;
}

float PlayerWeapons::GetMuzzleFlashRatio(size_t barrel) const
{
    return barrel < barrelKicks_.size() ? (std::clamp)(barrelKicks_[barrel].flashSeconds / kMuzzleFlashSeconds, 0.0f, 1.0f) : 0.0f;
}

float PlayerWeapons::RollCrit()
{
    if (perkEffects_.critChance <= 0.0f || myEngine::Rand(0.0f, 1.0f) >= perkEffects_.critChance) {
        return 1.0f;
    }
    ++crits_;
    return perkEffects_.critScale;
}

void PlayerWeapons::SetHomingTargets(const std::vector<myEngine::Vector3>& targets)
{
    const size_t count = (std::min)(targets.size(), size_t{48});
    homingTargets_.assign(targets.begin(), targets.begin() + count);
}

std::vector<PlayerWeapons::SpecialCombatEvent> PlayerWeapons::ConsumeSpecialCombatEvents()
{
    auto events = std::move(pendingSpecialEvents_);
    pendingSpecialEvents_.clear();
    return events;
}

void PlayerWeapons::ApplyProjectileRules(const TankRunModifiers& modifiers, AttackParam& param) const
{
    // ランが無効でも、発射数と衝突時の分裂数はここで初期化する。
    param.bulletCount = 1;
    param.impactSplitCount = 0;
    // ランの自機の弾は、敵弾と打ち消し合う（耐久1・打ち消す力1）。
    param.bulletHp = modifiers.enabled ? 1.0f : 0.0f;
    param.bulletPenetration = param.bulletHp;
    if (modifiers.enabled) {
        param.shooterMark = modifiers.markDetonation;
        param.shooterMarkPower = 1.0f;
        param.actorPierceCount = 0;
        // 反射砲：壁で跳ね返る弾にする（跳ね返りには反射の印も要る）。
        if (modifiers.survivorWallBounces > 0) {
            param.maxWallBounces = modifiers.survivorWallBounces;
            param.reflect = true;
        }
        // 形態ごとの弾の色。
        const auto& color = formTuning_.bulletColor;
        param.bulletColor[0] = color.x;
        param.bulletColor[1] = color.y;
        param.bulletColor[2] = color.z;
        param.bulletColor[3] = color.w;
    }
}

float PlayerWeapons::GetFireIntervalScale() const
{
    // 発射頻度の増加を間隔の逆数へ変換する。1未満の値ほど次の射撃までの待ち時間が短い。
    float scale = 1.0f;
    // 試作の装填機の3段：撃ち続けるほど、連射が最大で +35% まで速くなる。
    if (partEffects_.loaderRamp) {
        scale /= 1.0f + kLoaderMaxBonus * loaderRamp_;
    }
    return scale;
}

myEngine::Vector3 PlayerWeapons::GetRailChargeMuzzle(const myEngine::Vector3& position, const myEngine::Vector3& direction) const
{
    const myEngine::Vector3 aim = myEngine::NormalizeOr(direction, myEngine::Vector3{1, 0, 0}, .001f);
    const GunBarrelConfig& barrel = mainGun_.barrels.front();
    const myEngine::Vector3 side{-aim.y, aim.x, 0};
    return position + aim * barrel.offset.x + side * barrel.offset.y + myEngine::RotateXY(aim, barrel.angleDeg) * barrel.muzzleForward;
}

bool PlayerWeapons::FireShot(const Carrier& carrier, const SurvivorShot& shot)
{
    if (!bullets_) {
        return false;
    }
    // 砲身の数によらず、車体の中心から1発だけ撃つ。威力と弾速は今の主砲を基準にする。
    const MainGunConfig& gun = mainGun_;
    const myEngine::Vector3 aim = myEngine::NormalizeOr(shot.direction, myEngine::Vector3{1, 0, 0}, .001f);
    AttackParam param{};
    param.damage = static_cast<uint32_t>(
        (std::max)(1.0f, std::round(carrier.stats.bulletDamage * gun.bulletDamageScale * (std::max)(0.0f, shot.damageScale))));
    param.bulletSpeed = carrier.stats.bulletSpeed * (std::max)(kMinShotSpeedScale, shot.speedScale);
    ApplyProjectileRules(carrier.modifiers, param);
    param.actorPierceCount = (std::max)(shot.pierce, param.actorPierceCount);
    if (shot.bulletHp > 0.0f) {
        param.bulletHp = (std::max)(param.bulletHp, shot.bulletHp);
    }
    // 共通パーク：会心で威力2倍、大きな弾頭で弾と当たった所の爆発が大きくなる。
    // 会心の弾の見た目は変えない。会心は当たったときの数字で見せる。
    const auto& perks = perkEffects_;
    const float crit = RollCrit();
    if (crit > 1.0f) {
        param.damage = static_cast<uint32_t>(std::round(static_cast<float>(param.damage) * crit));
    }
    const float size = (std::min)(2.4f, shot.size * perks.areaScale);
    const myEngine::Vector4 color = shot.color;
    const myEngine::Vector3 muzzle = shot.useOrigin ? shot.origin + aim * 0.4f : carrier.position + aim * 1.2f;
    auto bullet = std::make_unique<Bullet>();
    bullet->Initialize(muzzle, aim * param.bulletSpeed, param.damage, kPlayer, false, param.bulletHp, param.bulletPenetration);
    bullet->ConfigureGrowth(0, param.actorPierceCount, 0);
    bullet->ConfigureShooterAbilities(param.shooterChain, param.shooterMark, param.shooterBoomerang, param.shooterKillBurst,
                                      param.shooterChainPower, param.shooterMarkPower, param.shooterBoomerangPower, param.shooterKillBurstPower);
    bullet->ConfigureVisualScale(size, size);
    bullet->ConfigureBlast(shot.blastRadius * perks.areaScale, shot.blastCenter, shot.blastSplash);
    if (shot.burnScale > 0.0f) {
        bullet->ConfigureBurn(carrier.stats.bulletDamage * gun.bulletDamageScale * shot.burnScale, shot.burnSeconds);
    }
    bullet->SetColorOverride(color);
    bullet->SetCritical(crit > 1.0f);
    bullets_->Add(std::move(bullet));
    return true;
}

void PlayerWeapons::FireRailShot(const Carrier& carrier, float charge, float power, myEngine::Vector3& push)
{
    const MainGunConfig& gun = mainGun_;
    const myEngine::Vector3 aim = myEngine::NormalizeOr(carrier.direction, myEngine::Vector3{1, 0, 0}, .001f);
    const myEngine::Vector3 side{-aim.y, aim.x, 0};
    AttackParam param{};
    param.damage = static_cast<uint32_t>(
        (std::max)(1.0f, std::round(carrier.stats.bulletDamage * gun.bulletDamageScale * tankspecial::RailDamageScale(charge, power))));
    param.bulletSpeed = carrier.stats.bulletSpeed * gun.bulletSpeedScale * tankspecial::RailSpeedScale(charge);
    param.penetrate = true;
    ApplyProjectileRules(carrier.modifiers, param);
    // 試作の光線砲は、ため撃ちが太く、多くの敵を貫く（既定は倍率1・足す数0で変わらない）。
    param.actorPierceCount = (std::max)(3, param.actorPierceCount) + formTuning_.railExtraPierce;
    param.bulletHp = (std::max)(2.0f + charge * 3.0f, param.bulletHp);
    const size_t barrelCount = (std::min)(gun.barrels.size(), size_t{8});
    const bool alternate = gun.alternateBarrels && barrelCount > 1;
    const size_t count = alternate ? 1 : barrelCount;
    for (size_t shot = 0; shot < count; ++shot) {
        const size_t index = alternate ? static_cast<size_t>(nextBarrel_) % barrelCount : shot;
        const GunBarrelConfig& barrel = gun.barrels[index];
        const myEngine::Vector3 fire = myEngine::RotateXY(aim, barrel.angleDeg);
        const myEngine::Vector3 muzzle = carrier.position + aim * barrel.offset.x + side * barrel.offset.y + fire * barrel.muzzleForward;
        // 交互射撃では1本の威力に砲身の数を掛ける。入力を離すたび、次の砲身へ進める。
        const float damageScale = alternate ? static_cast<float>(barrelCount) : 1.0f;
        auto bullet = std::make_unique<Bullet>();
        bullet->Initialize(muzzle, fire * param.bulletSpeed,
                           static_cast<uint32_t>((std::max)(1.0f, std::round(static_cast<float>(param.damage) * damageScale))), kPlayer,
                           param.reflect, param.bulletHp, param.bulletPenetration);
        bullet->ConfigureGrowth(param.maxWallBounces, param.actorPierceCount, 0);
        bullet->ConfigureSpecial(Bullet::SpecialKind::Rail, (kRailRadius + kRailRadiusPerCharge * charge) * formTuning_.railWidthScale,
                                 kRailLifetime);
        bullet->SetColorOverride(formTuning_.bulletColor);
        bullet->ConfigureShooterAbilities(param.shooterChain, param.shooterMark, param.shooterBoomerang, param.shooterKillBurst,
                                          param.shooterChainPower, param.shooterMarkPower, param.shooterBoomerangPower,
                                          param.shooterKillBurstPower);
        bullets_->Add(std::move(bullet));
        KickBarrel(index, kRailBarrelKick);
        if (pendingSpecialEvents_.size() < kMaxSpecialEvents) {
            pendingSpecialEvents_.push_back({SpecialEventKind::RailShot, muzzle, fire, charge});
        }
    }
    if (alternate) {
        nextBarrel_ = static_cast<int>((static_cast<size_t>(nextBarrel_) + 1) % barrelCount);
    }
    coolTime_ =
        tankspecial::RailRecovery(carrier.stats.reloadSpeed / myEngine::kFixedStepsPerSecond * gun.reloadScale * GetFireIntervalScale());
    push += aim * (-kRailRecoil - kRailRecoilPerCharge * charge);
    ++primaryAttackCount_;
    ++specialStats_.railShots;
}

bool PlayerWeapons::FireMainGun(const Carrier& carrier, myEngine::Vector3& push)
{
    if (coolTime_ > 0.0f || bullets_->GetBulletCounts().player >= kMaxPlayerBullets) {
        return false;
    }

    const MainGunConfig& gun = mainGun_;
    AttackParam param{};
    param.bulletSpeed = carrier.stats.bulletSpeed * gun.bulletSpeedScale;
    param.spreadAngleDeg = gun.spreadAngleDeg;
    param.randomSpread = gun.randomSpread;
    param.damage = static_cast<uint32_t>((std::max)(1.0f, std::round(carrier.stats.bulletDamage * gun.bulletDamageScale)));
    ApplyProjectileRules(carrier.modifiers, param);

    // 交互に撃つなら次の1本、そうでなければ全部の砲身から撃つ。
    size_t first = 0;
    size_t count = gun.barrels.size();
    if (gun.alternateBarrels) {
        first = static_cast<size_t>(nextBarrel_) % count;
        nextBarrel_ = static_cast<int>((first + 1) % count);
        count = 1;
    }

    const myEngine::Vector3 forward = myEngine::NormalizeOr(carrier.direction, myEngine::Vector3{1.0f, 0.0f, 0.0f});
    const myEngine::Vector3 right = {-forward.y, forward.x, 0.0f};
    myEngine::Vector3 recoil{};
    for (size_t index = first; index < first + count; ++index) {
        const GunBarrelConfig& barrel = gun.barrels[index];
        const myEngine::Vector3 fireDir = myEngine::RotateXY(forward, barrel.angleDeg);
        recoil = recoil - fireDir;
        if (bullets_->GetBulletCounts().player >= kMaxPlayerBullets) {
            break;
        }
        // 砲身の前後・横方向のオフセットを自機のXY軸へ変換し、Zオフセットはそのまま加える。
        const myEngine::Vector3 muzzle = carrier.position + forward * barrel.offset.x + right * barrel.offset.y +
                                         myEngine::Vector3{0.0f, 0.0f, barrel.offset.z} + fireDir * barrel.muzzleForward;
        attackController_.FireFromMuzzle(muzzle, fireDir, param, BulletOwner::kPlayer);
        // 薬莢の火花を、照準の向きへ出す。
        myEngine::ParticleManager::GetInstance()->Emit("CasingSpark", carrier.position + carrier.direction * 1.0f, 2);
        KickBarrel(index, kBarrelKick);
    }

    coolTime_ = carrier.stats.reloadSpeed / myEngine::kFixedStepsPerSecond * GetFireIntervalScale() * gun.reloadScale;
    // 撃った向きと逆に押される。砲身の数だけ強くなり、左右に開いた分は打ち消し合う。
    push += recoil * kRecoilPower;
    return true;
}

void PlayerWeapons::SteerBullets(const TankRunModifiers& modifiers, bool jammed, float deltaTime)
{
    if (!bullets_ || !modifiers.homing || deltaTime <= 0.0f || homingTargets_.empty()) {
        return;
    }
    const float homingTurnRate = TankHomingTurnRate(modifiers) * (jammed ? kJammedTurnScale : 1.0f);
    // 帰還中を除く自機弾を、上限の数まで調べる。静止弾もこの調査枠には含める。
    size_t steered = 0;
    for (Bullet* bullet : bullets_->GetBulletPtrs()) {
        if (!bullet || bullet->IsDead() || bullet->GetOwner() != BulletOwner::kPlayer) {
            continue;
        }
        if (bullet->GetIsReturning()) {
            continue;
        }
        if (++steered > kMaxSteeredBullets) {
            break;
        }
        myEngine::Vector3 direction = bullet->GetMove();
        const float speed = myEngine::Length(direction);
        if (speed < 0.001f) {
            continue;
        }
        direction = direction / speed;
        float nearestSquared = kHomingRange * kHomingRange;
        myEngine::Vector3 targetDirection{};
        bool found = false;
        // XY平面で決めた距離の間にあり、かつ前方の対象から最も近いものを選ぶ。壁の遮蔽は調べない。
        for (const myEngine::Vector3& target : homingTargets_) {
            myEngine::Vector3 offset = target - bullet->GetWorldPosition();
            offset.z = 0.0f;
            const float distanceSquared = offset.x * offset.x + offset.y * offset.y;
            if (distanceSquared < kHomingMinDistance * kHomingMinDistance || distanceSquared >= nearestSquared) {
                continue;
            }
            const myEngine::Vector3 candidate = offset / std::sqrt(distanceSquared);
            if (direction.x * candidate.x + direction.y * candidate.y < kHomingMinForward) {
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
        const float signedDegrees = turn * (cross < 0.0f ? -1.0f : 1.0f) * (180.0f / myEngine::kPi);
        bullet->SetVelocity(myEngine::RotateXY(direction, signedDegrees) * speed);
    }
}
