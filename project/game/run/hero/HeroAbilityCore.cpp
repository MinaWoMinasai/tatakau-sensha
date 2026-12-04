#include "game/run/hero/HeroAbilityCore.h"
#include "game/enemy/actor/Enemy.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/render/session/TubeEffects.h"
#include "game/session/GameWorld.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>
#include <string>

// 機体（ヒーロー）の技（計画書 p4 の K0〜K7、p5 の H1 で SurvivorRunHero.cpp から移した）：主武器と Q（必殺技）。
// 技は部品（survivor::AbilityKind）に数値を付けたもので、機体ごとの組み合わせは設定の heroes に書く。
// 右クリック・Shift・E の技と、吸収型・タンク型は計画書 p14 の C2 で消した（必要なら git の履歴から戻せる）。

namespace gameplay {

using survivor::AbilityKind;

void HeroAbilityCore::ResetHeroState()
{
    ultimateCharge_ = 0.0f;
    ultimatePulse_ = 0.0f;
    barrageTimer_ = 0.0f;
    shockAge_ = 10.0f;
    burstShotsLeft_ = 0;
    burstShotTimer_ = 0.0f;
    burstCooldown_ = 0.0f;
    skillHasLastPosition_ = false;
    steadyTimer_ = 0.0f;
    battleStacks_ = 0;
    battleTimer_ = 0.0f;
    orbitTick_ = 0.0f;
    turretTimer_ = 0.5f;
    mineTimer_ = 1.0f;
    mines_.clear();
    mortarTimer_ = 1.5f;
    mortarShells_.clear();
    dronesPlaced_ = false;
    droneTimer_ = 0.5f;
    flameTimer_ = 0.0f;
    flameWait_ = 0.5f;
    pulseTimer_ = 1.0f;
    // 反応装甲は、取ったらすぐに構える（構え直すまでの秒を先に満たしておく）。
    guardTimer_ = survivor::kGuardBaseCooldown;
    guardSeen_ = heroWorld_.resources.player_->GetSurvivorGuardBlocks();
    guardFlash_ = 0.0f;
    reviveGranted_ = false;
    heroWorld_.resources.player_->SetSurvivorGuardReady(false);
    heroWorld_.resources.player_->SetSurvivorRevives(0, 0.5f);
    heroWorld_.resources.player_->SetSurvivorMoveScale(HeroBaseMoveScale());
}

bool HeroAbilityCore::UseUltimate()
{
    const survivor::AbilityDefinition& ability = Ultimate();
    if (ability.kind == AbilityKind::None || ultimateCharge_ < Hero().ultimateCharge) {
        return false;
    }
    switch (ability.kind) {
    case AbilityKind::Barrage:
        barrageTimer_ = ability.duration;
        barrageShotTimer_ = 0.0f;
        break;
    default:
        return false;
    }
    ultimateCharge_ = 0.0f;
    ++ultimateUses_;
    return true;
}

void HeroAbilityCore::UpdateHeroAbilities(float dt)
{
    // パーク「軽い足回り」：いつも少し速い。
    float moveScale = 1.0f;
    if (HasPerk(survivor::PerkId::Speed)) {
        moveScale *= 1.0f + PerkValue(survivor::PerkId::Speed);
    }
    heroWorld_.resources.player_->SetSurvivorMoveScale(moveScale * HeroBaseMoveScale());
    if (Ultimate().kind == AbilityKind::Barrage) {
        UpdateBarrage(dt, Ultimate());
    }
    if (Hero().primaryAbility.kind == AbilityKind::BurstGun) {
        UpdateBurstGun(dt, Hero().primaryAbility);
    }
    shockAge_ += dt;
    UpdateHeroPerks(dt);
    UpdateSubWeapons(dt);
    // 押している間の入力は、次に UpdateHeroInput が見るまで離したことにする（持ち物の画面を開いている間など）。
    primaryHeld_ = false;
    if (ultimateCharge_ >= Hero().ultimateCharge) {
        ultimatePulse_ += dt;
    }
    auto& presentation = heroWorld_.presentation;
    presentation.heroUltimateRatio_ = (std::clamp)(ultimateCharge_ / Hero().ultimateCharge, 0.0f, 1.0f);
    presentation.heroUltimateGlow_ = 0.75f + 0.25f * std::sin(ultimatePulse_ * 8.0f);
}

void HeroAbilityCore::AddUltimateCharge(float amount)
{
    // アルティメットの間は溜めない（使っている間に次が溜まらないように）。
    if (!HeroActive() || amount <= 0.0f || UltimateActive()) {
        return;
    }
    const float full = Hero().ultimateCharge;
    const bool wasFull = ultimateCharge_ >= full;
    // パーク「見せ場の予感」：溜まり方が増える。
    if (HasPerk(survivor::PerkId::UltCharge)) {
        amount *= 1.0f + PerkValue(survivor::PerkId::UltCharge);
    }
    ultimateCharge_ = (std::min)(full, ultimateCharge_ + amount);
    if (!wasFull && ultimateCharge_ >= full) {
        ++ultimateFills_;
        ultimatePulse_ = 0.0f;
        if (ultimateFullAt_ < 0.0f) {
            ultimateFullAt_ = HeroClock();
        }
    }
}

void HeroAbilityCore::UpdateBarrage(float dt, const survivor::AbilityDefinition& ability)
{
    if (barrageTimer_ <= 0.0f) {
        return;
    }
    barrageTimer_ = (std::max)(0.0f, barrageTimer_ - dt);
    barrageSeconds_ += dt;
    barrageShotTimer_ -= dt;
    auto& player = *heroWorld_.resources.player_;
    const myEngine::Vector3 origin = player.GetWorldPosition();
    const float interval = 1.0f / (std::max)(1.0f, ability.rate);
    while (barrageShotTimer_ <= 0.0f) {
        barrageShotTimer_ += interval;
        // 狙う範囲の中の近い敵を8体まで集め、順に狙う（同じ敵ばかりに撃たない）。ボスがいれば候補に入れる。
        std::array<std::pair<float, myEngine::Vector3>, 9> targets{};
        size_t count = 0;
        for (const ExpEnemy* enemy : heroWorld_.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead()) {
                continue;
            }
            const myEngine::Vector3 position = enemy->GetWorldPosition();
            const float distance = myEngine::Length(myEngine::Vector3{position.x - origin.x, position.y - origin.y, 0.0f});
            if (distance > ability.radius) {
                continue;
            }
            if (count < 8) {
                targets[count++] = {distance, position};
            } else {
                auto farthest = std::max_element(targets.begin(), targets.begin() + 8, [](const auto& a, const auto& b) {
                    return a.first < b.first;
                });
                if (distance < farthest->first) {
                    *farthest = {distance, position};
                }
            }
        }
        if (HeroBossTargetActive()) {
            const myEngine::Vector3 position = heroWorld_.resources.enemy_->GetWorldPosition();
            const float distance = myEngine::Length(myEngine::Vector3{position.x - origin.x, position.y - origin.y, 0.0f});
            if (distance <= ability.radius) {
                targets[count++] = {distance, position};
            }
        }
        if (count == 0) {
            continue;
        }
        std::sort(targets.begin(), targets.begin() + count, [](const auto& a, const auto& b) {
            return a.first < b.first;
        });
        const myEngine::Vector3 target = targets[barrageTarget_++ % count].second;
        Player::SurvivorShot shot;
        shot.direction = myEngine::Vector3{target.x - origin.x, target.y - origin.y, 0.0f};
        shot.damageScale = ability.power * HeroPowerScale();
        shot.speedScale = 1.8f;
        shot.size = 0.8f;
        shot.color = {2.2f, 1.7f, 0.35f, 1.0f};
        // 強化の3段目：弾幕の弾が2体を貫く。
        shot.pierce = UpgradeTier(survivor::kUltimateTarget) >= 3 ? 2 : 0;
        if (player.FireSurvivorShot(shot)) {
            ++barrageShots_;
        }
    }
}

void HeroAbilityCore::QueueHeroVisuals(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraForward) const
{
    if (!HeroActive()) {
        return;
    }
    const auto& tube = heroWorld_.presentation.runNeonLook_;
    auto circle = [&](const myEngine::Vector3& center, float radius, float width, const myEngine::Vector4& color, float phase) {
        constexpr int kSides = 40;
        // 管の線で描くとき（計画書 p10 の16章の M3）：太さをそろえた1本の輪にする。
        if (tube.tubeEffects) {
            tubefx::Circle(renderer, tube, center, radius, 0.05f + width * 0.1f, tubefx::Steady(color), phase, kSides, cameraForward, 0.6f);
            return;
        }
        for (int n = 0; n < kSides; ++n) {
            const float a = phase + 6.2831853f * static_cast<float>(n) / kSides,
                        b = phase + 6.2831853f * static_cast<float>(n + 1) / kSides;
            renderer.QueueLine(center + myEngine::Vector3{std::cos(a) * radius, std::sin(a) * radius, -0.3f},
                               center + myEngine::Vector3{std::cos(b) * radius, std::sin(b) * radius, -0.3f}, width, color);
        }
    };
    // 弾幕：自機のまわりの金色の輪。残りの時間の分だけの弧にし、真上を始まりに、減るほど先の端から欠けていく（いつ終わるか分かるように。計画書 p12 の U2）。
    const myEngine::Vector3 self = heroWorld_.resources.player_->GetWorldPosition();
    if (const survivor::AbilityDefinition& barrage = Ultimate(); barrage.kind == AbilityKind::Barrage && barrageTimer_ > 0.0f) {
        const myEngine::Vector4 gold{2.2f, 1.7f, 0.35f, 0.9f};
        const float left = (std::clamp)(barrageTimer_ / (std::max)(0.001f, barrage.duration), 0.0f, 1.0f);
        // 空いた所は薄い輪で残す（全体の長さが分かるように）。
        circle(self, 2.6f, 0.1f, {gold.x, gold.y, gold.z, 0.18f}, 0.0f);
        constexpr int kSides = 48;
        const int lit = static_cast<int>(std::ceil(static_cast<float>(kSides) * left));
        const float top = 1.5707964f;
        for (int n = 0; n < lit; ++n) {
            // 真上から、残りの分だけ短い線を並べる。
            const float a = top + 6.2831853f * static_cast<float>(n) / kSides;
            const float b = top + 6.2831853f * (std::min)(static_cast<float>(n + 1), static_cast<float>(kSides) * left) / kSides;
            const myEngine::Vector3 from = self + myEngine::Vector3{std::cos(a) * 2.6f, std::sin(a) * 2.6f, -0.3f};
            const myEngine::Vector3 to = self + myEngine::Vector3{std::cos(b) * 2.6f, std::sin(b) * 2.6f, -0.3f};
            if (tube.tubeEffects) {
                renderer.QueueContourLine(from, to, (0.05f + 0.016f) * tube.effectLine, tubefx::Color(tube, tubefx::Steady(gold), 0.6f),
                                          cameraForward, tubefx::Style(tube));
            } else {
                renderer.QueueLine(from, to, 0.16f, gold);
            }
        }
    }
    // 衝撃波（予備の動力で立ち直ったとき）：広がって薄れる輪。
    if (shockAge_ < 0.45f) {
        const float t = shockAge_ / 0.45f;
        circle(shockCenter_, shockRadius_ * (0.3f + 0.7f * t), 0.3f * (1.0f - t) + 0.05f, {1.8f, 1.5f, 0.6f, 1.0f - t}, 0.0f);
    }
    QueueSubWeapons(renderer, cameraForward);
}

float HeroAbilityCore::HeroDamageUnit(float scale) const
{
    return heroWorld_.resources.player_->GetStats().bulletDamage * (std::max)(0.0f, scale) * HeroPowerScale();
}

uint32_t HeroAbilityCore::DealHeroDamage(Collider* target, bool rival, uint32_t amount, const myEngine::Vector3& from)
{
    if (!target || amount == 0) {
        return 0;
    }
    if (rival) {
        static_cast<Enemy*>(target)->TakeDamage(amount);
        return amount;
    }
    auto* enemy = static_cast<ExpEnemy*>(target);
    if (enemy->IsDead()) {
        return 0;
    }
    // 会心（計画書 p8 の F4）：衛星・火炎放射・衝撃の輪・光線など、弾を使わない削りにも効く。
    const float crit = heroWorld_.resources.player_->RollSurvivorCrit();
    if (crit > 1.0f) {
        amount = static_cast<uint32_t>(std::round(static_cast<float>(amount) * crit));
    }
    // 会心の数字（計画書 p9 の H2）。
    ExpEnemy::SetNextHitCritical(crit > 1.0f);
    enemy->TakeDirectionalDamage(amount, from);
    ExpEnemy::SetNextHitCritical(false);
    return amount;
}

void HeroAbilityCore::UpdateHeroPerks(float dt)
{
    using survivor::PerkId;
    auto& player = *heroWorld_.resources.player_;
    Player::SurvivorPerkEffects effects;
    // 会心率は、機体の土台（計画書 p13 の A1）＋パーク「会心の照準」。
    const float perkCrit = HasPerk(PerkId::Crit) ? PerkValue(PerkId::Crit) : 0.0f;
    effects.critChance = (std::min)(0.9f, Hero().critChance + perkCrit);
    effects.critScale = survivor::kCritScale;
    effects.areaScale = HeroAreaScale();
    player.SetSurvivorPerkEffects(effects);
    // 反応装甲：防いだら光らせ、間隔のあいだ待ってから構え直す。
    if (player.GetSurvivorGuardBlocks() != guardSeen_) {
        guardSeen_ = player.GetSurvivorGuardBlocks();
        guardFlash_ = 0.35f;
        guardTimer_ = 0.0f;
    }
    guardFlash_ = (std::max)(0.0f, guardFlash_ - dt);
    if (HasPerk(PerkId::Guard) && !player.IsSurvivorGuardReady()) {
        guardTimer_ += dt;
        if (guardTimer_ >= survivor::GuardCooldown(PerkValue(PerkId::Guard))) {
            guardTimer_ = 0.0f;
            player.SetSurvivorGuardReady(true);
        }
    }
    // 予備の動力：取ったときに1回ぶん渡す。立ち直ったら、まわりを押し返して敵の弾も消す。
    if (HasPerk(PerkId::Revive) && !reviveGranted_) {
        reviveGranted_ = true;
        player.SetSurvivorRevives(1, PerkValue(PerkId::Revive));
    }
    if (player.ConsumeSurvivorRevived()) {
        TriggerShockwave(player.GetWorldPosition(), 6.0f, HeroDamageUnit(3.0f), 1.2f, true);
        ShowHeroRevived();
    }
}

void HeroAbilityCore::ShowHeroRevived()
{
    heroWorld_.combatFlow->SetEventCallout("予備の動力で立ち直った", 1.5f);
}

int HeroAbilityCore::TriggerShockwave(const myEngine::Vector3& origin, float radius, float damage, float strength, bool clearBullets)
{
    radius *= HeroAreaScale();
    shockCenter_ = origin;
    shockRadius_ = radius;
    shockAge_ = 0.0f;
    int pushed = 0;
    const auto amount = static_cast<uint32_t>((std::max)(1.0f, std::round(damage)));
    for (ExpEnemy* enemy : heroWorld_.resources.enemyManager_->GetEnemyPtrs()) {
        if (!enemy || enemy->IsDead() || enemy->IsRunResource()) {
            continue;
        }
        const myEngine::Vector3 position = enemy->GetWorldPosition();
        const myEngine::Vector3 away{position.x - origin.x, position.y - origin.y, 0.0f};
        if (myEngine::Length(away) > radius + enemy->GetRadius()) {
            continue;
        }
        enemy->ApplyKnockback(myEngine::Length(away) > 0.001f ? away : myEngine::Vector3{1.0f, 0.0f, 0.0f}, strength);
        shockwaveDamage_ += DealHeroDamage(enemy, false, amount, origin);
        ++pushed;
    }
    if (HeroBossTargetActive()) {
        Enemy& rival = *heroWorld_.resources.enemy_;
        const myEngine::Vector3 position = rival.GetWorldPosition();
        const myEngine::Vector3 away{position.x - origin.x, position.y - origin.y, 0.0f};
        if (myEngine::Length(away) <= radius + rival.GetRadius()) {
            rival.ApplyKnockback(myEngine::Length(away) > 0.001f ? away : myEngine::Vector3{1.0f, 0.0f, 0.0f}, strength * 0.5f);
            shockwaveDamage_ += DealHeroDamage(&rival, true, amount, origin);
            ++pushed;
        }
    }
    if (clearBullets) {
        for (Bullet* bullet : heroWorld_.resources.bulletManager_->GetBulletPtrs()) {
            if (bullet && !bullet->IsDead() && bullet->GetOwner() != kPlayer &&
                myEngine::Length(myEngine::Vector3{bullet->GetWorldPosition().x - origin.x, bullet->GetWorldPosition().y - origin.y, 0.0f}) <= radius) {
                bullet->ApplyBulletDurabilityDamage(1000000.0f);
            }
        }
    }
    return pushed;
}

void HeroAbilityCore::OnHeroKill()
{
    const int max = survivor::BattleSenseMaxStacks(HeroSkillTier(survivor::HeroSkill::BattleSense));
    if (max <= 0) {
        return;
    }
    battleStacks_ = (std::min)(max, battleStacks_ + 1);
    battleStacksMax_ = (std::max)(battleStacksMax_, battleStacks_);
    battleTimer_ = survivor::kBattleSenseSeconds;
}

void HeroAbilityCore::UpdateBurstGun(float dt, const survivor::AbilityDefinition& ability)
{
    survivor::BurstGunStats stats = survivor::BurstGunAt(ability, UpgradeTier(0));
    // 専用スキル（計画書 p8 の F2）。
    auto& self = *heroWorld_.resources.player_;
    const myEngine::Vector3 position = self.GetWorldPosition();
    if (skillHasLastPosition_ && dt > 0.0f) {
        const float dx = position.x - skillLastPosition_.x, dy = position.y - skillLastPosition_.y;
        const float speed = std::sqrt(dx * dx + dy * dy) / dt;
        steadyTimer_ = speed < survivor::kSteadyAimSpeed ? steadyTimer_ + dt : 0.0f;
    }
    skillLastPosition_ = position;
    skillHasLastPosition_ = true;
    const int steadyTier = HeroSkillTier(survivor::HeroSkill::SteadyAim);
    const bool steady = steadyTier > 0 && steadyTimer_ >= survivor::kSteadyAimDelay;
    if (steady) {
        stats.damage *= survivor::SteadyAimDamage(steadyTier);
        if (steadyTier >= 3) {
            stats.spreadDeg *= 0.5f;
        }
    }
    stats.shots += survivor::AmmoBeltShots(HeroSkillTier(survivor::HeroSkill::AmmoBelt));
    battleTimer_ -= dt;
    if (battleTimer_ <= 0.0f) {
        battleStacks_ = 0;
    }
    stats.rate *= 1.0f + survivor::kBattleSensePerStack * static_cast<float>(battleStacks_);
    burstCooldown_ = (std::max)(0.0f, burstCooldown_ - dt);
    if (burstShotsLeft_ <= 0) {
        // 待ち時間が明けて、押していれば次の連射を始める（自動で撃つなら押していることになる）。
        if (burstCooldown_ > 0.0f || !primaryHeld_) {
            return;
        }
        burstShotsLeft_ = stats.shots;
        burstShotTimer_ = 0.0f;
        ++burstVolleys_;
        burstShotsPerVolleyMax_ = (std::max)(burstShotsPerVolleyMax_, stats.shots);
    }
    auto& player = *heroWorld_.resources.player_;
    const myEngine::Vector3 aim = myEngine::NormalizeOr(player.GetDirection(), myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.001f);
    burstShotTimer_ -= dt;
    while (burstShotsLeft_ > 0 && burstShotTimer_ <= 0.0f) {
        burstShotTimer_ += 1.0f / (std::max)(0.5f, stats.rate);
        // 向いている方から ±spreadDeg 度ばらける（xorshift で十分）。
        burstRandom_ ^= burstRandom_ << 13;
        burstRandom_ ^= burstRandom_ >> 17;
        burstRandom_ ^= burstRandom_ << 5;
        const float unit = static_cast<float>(burstRandom_ & 0xFFFFu) / 65535.0f * 2.0f - 1.0f;
        const float angle = unit * stats.spreadDeg * 3.14159265f / 180.0f;
        const float c = std::cos(angle), s = std::sin(angle);
        Player::SurvivorShot shot;
        shot.direction = myEngine::Vector3{aim.x * c - aim.y * s, aim.x * s + aim.y * c, 0.0f};
        shot.damageScale = stats.damage * HeroPowerScale();
        shot.speedScale = 1.3f;
        shot.size = stats.size;
        shot.pierce = stats.pierce;
        shot.bulletHp = stats.bulletHp;
        shot.blastRadius = stats.blastRadius;
        shot.blastCenter = 1.0f;
        shot.blastSplash = 0.5f;
        shot.burnScale = stats.burnDps;
        shot.burnSeconds = stats.burnSeconds;
        if (player.FireSurvivorShot(shot)) {
            ++burstShots_;
            steadyShots_ += steady ? 1 : 0;
        }
        if (--burstShotsLeft_ <= 0) {
            burstCooldown_ = stats.cooldown;
        }
    }
}

std::string HeroAbilityCore::DescribeHeroAbilities() const
{
    // 画面に収まるよう、ボタンと状態だけにする（技の名前は始めの案内と Tab の画面に出す）。
    if (Ultimate().kind == AbilityKind::None) {
        return {};
    }
    const float ratio = ultimateCharge_ / Hero().ultimateCharge;
    // 5% 刻み（文字が変わるたびに文字の画像が増えるので、細かく変えない）。
    return std::string("Q ") + (ratio >= 1.0f ? std::string("使える") : std::to_string(static_cast<int>(ratio * 20.0f) * 5) + "%");
}

} // namespace gameplay
