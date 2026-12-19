#include "game/run/hero/HeroAbilityCore.h"
#include "game/enemy/actor/Enemy.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/session/GameWorld.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>
#include <string>

// 機体（ヒーロー）の技（計画書 p4 の K0〜K7、p5 の H1 で SurvivorRunHero.cpp から移した）：主武器と Q（必殺技）。
// 技は部品（survivor::AbilityKind）に数値を付けたもので、機体ごとの組み合わせは設定の heroes に書く。
// 技1種ずつの動きと見た目は abilities/ の1ファイルずつ（計画書 p16）。ここは、機体に付いている種類の物を呼ぶだけ。
// 右クリック・Shift・E の技と、吸収型・タンク型は計画書 p14 の C2 で消した（必要なら git の履歴から戻せる）。

namespace gameplay {

namespace {
constexpr float kMaxCritChance = 0.9f;
constexpr float kGuardFlashSeconds = 0.35f;
// 予備の動力で立ち直ったときの衝撃波。威力は機体の威力の何倍か。
constexpr float kReviveShockRadius = 6.0f;
constexpr float kReviveShockDamage = 3.0f;
constexpr float kReviveShockStrength = 1.2f;
constexpr float kShockSeconds = 0.45f;
} // namespace

using survivor::AbilityKind;

void HeroAbilityCore::ResetHeroState()
{
    ultimateCharge_ = 0.0f;
    ultimatePulse_ = 0.0f;
    shockAge_ = 10.0f;
    for (auto& ability : abilities_) {
        ability->Reset();
    }
    for (auto& trait : traits_) {
        trait->Reset();
    }
    ResetSubWeapons();
    // 反応装甲は、取ったらすぐに構える（構え直すまでの秒を先に満たしておく）。
    guardTimer_ = survivor::kGuardBaseCooldown;
    guardSeen_ = heroWorld_.resources.player_->GetVitality().GetRecords().guardBlocks;
    guardFlash_ = 0.0f;
    reviveGranted_ = false;
    heroWorld_.resources.player_->GetVitality().SetGuardReady(false);
    heroWorld_.resources.player_->GetVitality().SetRevives(0, 0.5f);
    heroWorld_.resources.player_->SetSurvivorMoveScale(HeroBaseMoveScale());
}

bool HeroAbilityCore::UseUltimate()
{
    if (Ultimate().kind == AbilityKind::None || ultimateCharge_ < Hero().ultimateCharge ||
        !UltimateBehavior().Use(*this, Ultimate(), UpgradeTier(survivor::kUltimateTarget))) {
        return false;
    }
    ultimateCharge_ = 0.0f;
    ++ultimateUses_;
    return true;
}

void HeroAbilityCore::UpdateHeroAbilities(float dt)
{
    Trait().Update(*this, Hero().trait, dt);
    // パーク「軽い足回り」：いつも少し速い。固有の働き（倒すと加速）も掛ける。
    heroWorld_.resources.player_->SetSurvivorMoveScale(PerkScale(survivor::PerkStat::Speed) * Trait().MoveScale(Hero().trait) * HeroBaseMoveScale());
    UltimateBehavior().Update(*this, Ultimate(), UpgradeTier(survivor::kUltimateTarget), dt);
    PrimaryBehavior().Update(*this, Hero().primaryAbility, UpgradeTier(0), dt);
    shockAge_ += dt;
    UpdateHeroPerks(dt);
    UpdateSubWeapons(dt);
    // 押している間の入力は、次に UpdateHeroInput が見るまで離したことにする（持ち物の画面を開いている間など）。
    primaryHeld_ = false;
    if (ultimateCharge_ >= Hero().ultimateCharge) {
        ultimatePulse_ += dt;
    }
    heroWorld_.actorNeonRenderer->SetUltimateGauge((std::clamp)(ultimateCharge_ / Hero().ultimateCharge, 0.0f, 1.0f),
                                                   0.75f + 0.25f * std::sin(ultimatePulse_ * 8.0f));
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
    ultimateCharge_ = (std::min)(full, ultimateCharge_ + amount * PerkScale(survivor::PerkStat::UltCharge));
    if (!wasFull && ultimateCharge_ >= full) {
        ++ultimateFills_;
        ultimatePulse_ = 0.0f;
        if (ultimateFullAt_ < 0.0f) {
            ultimateFullAt_ = HeroClock();
        }
    }
}

void HeroAbilityCore::QueueHeroVisuals(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraForward) const
{
    if (!HeroActive()) {
        return;
    }
    const auto& look = heroWorld_.runLook.Get();
    const HeroPartDraw draw{renderer, look, look.tubeEffects, cameraForward, heroWorld_.resources.player_->GetWorldPosition()};
    Trait().Draw(*this, Hero().trait, draw);
    UltimateBehavior().Draw(*this, Ultimate(), UpgradeTier(survivor::kUltimateTarget), draw);
    PrimaryBehavior().Draw(*this, Hero().primaryAbility, UpgradeTier(0), draw);
    // 衝撃波（予備の動力で立ち直ったとき）：広がって薄れる輪。
    if (shockAge_ < kShockSeconds) {
        const float t = shockAge_ / kShockSeconds;
        draw.Circle(shockCenter_, shockRadius_ * (0.3f + 0.7f * t), 0.3f * (1.0f - t) + 0.05f, {1.8f, 1.5f, 0.6f, 1.0f - t}, 0.0f, 40);
    }
    QueueSubWeapons(draw);
}

void HeroAbilityCore::DrawHeroFront(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraForward,
                                    const myEngine::Matrix4x4& viewProjection, bool noDepth) const
{
    if (!HeroActive()) {
        return;
    }
    const auto& look = heroWorld_.runLook.Get();
    const HeroFrontDraw draw{{renderer, look, look.tubeEffects, cameraForward, heroWorld_.resources.player_->GetWorldPosition()},
                             viewProjection,
                             noDepth,
                             renderer.GetVertexCount()};
    UltimateBehavior().DrawFront(*this, Ultimate(), UpgradeTier(survivor::kUltimateTarget), draw);
    PrimaryBehavior().DrawFront(*this, Hero().primaryAbility, UpgradeTier(0), draw);
    draw.Lines();
}

myEngine::Vector4 HeroAbilityCore::HeroColor() const
{
    const survivor::HeroLook& look = Hero().look;
    return look.HasColor() ? myEngine::Vector4{look.color[0], look.color[1], look.color[2], 1.0f} : heroWorld_.runLook->tankColor;
}

std::vector<myEngine::Vector3> HeroAbilityCore::Companions() const
{
    std::vector<myEngine::Vector3> positions;
    PrimaryBehavior().AppendCompanions(positions);
    UltimateBehavior().AppendCompanions(positions);
    return positions;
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
    const float crit = heroWorld_.resources.player_->GetWeapons().RollCrit();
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
    using survivor::PerkStat;
    auto& player = *heroWorld_.resources.player_;
    PlayerWeapons::SurvivorPerkEffects effects;
    // 会心率は、機体の土台（計画書 p13 の A1）＋パーク「会心の照準」。
    effects.critChance = (std::min)(kMaxCritChance, Hero().critChance + PerkSum(PerkStat::Crit));
    effects.critScale = survivor::kCritScale;
    effects.areaScale = HeroAreaScale();
    player.GetWeapons().SetPerkEffects(effects);
    player.GetVitality().SetDamageTakenScale(Trait().DamageTakenScale(Hero().trait));
    // 反応装甲：防いだら光らせ、間隔のあいだ待ってから構え直す。
    if (player.GetVitality().GetRecords().guardBlocks != guardSeen_) {
        guardSeen_ = player.GetVitality().GetRecords().guardBlocks;
        guardFlash_ = kGuardFlashSeconds;
        guardTimer_ = 0.0f;
    }
    guardFlash_ = (std::max)(0.0f, guardFlash_ - dt);
    if (HasPerkStat(PerkStat::Guard) && !player.GetVitality().IsGuardReady()) {
        guardTimer_ += dt;
        if (guardTimer_ >= survivor::GuardCooldown(PerkSum(PerkStat::Guard))) {
            guardTimer_ = 0.0f;
            player.GetVitality().SetGuardReady(true);
        }
    }
    // 予備の動力：取ったときに1回ぶん渡す。立ち直ったら、まわりを押し返して敵の弾も消す。
    if (HasPerkStat(PerkStat::Revive) && !reviveGranted_) {
        reviveGranted_ = true;
        player.GetVitality().SetRevives(1, PerkSum(PerkStat::Revive));
    }
    if (player.GetVitality().ConsumeRevived()) {
        TriggerShockwave(player.GetWorldPosition(), kReviveShockRadius, HeroDamageUnit(kReviveShockDamage), kReviveShockStrength, true);
        ShowHeroRevived();
    }
}

void HeroAbilityCore::ShowHeroRevived()
{
    heroWorld_.gameplayHud->ShowCallout("予備の動力で立ち直った", 1.5f);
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
                bullet->Erase();
            }
        }
    }
    return pushed;
}

void HeroAbilityCore::OnHeroKill()
{
    PrimaryBehavior().OnKill(*this);
    UltimateBehavior().OnKill(*this);
    Trait().OnKill(Hero().trait);
}

void HeroAbilityCore::AppendAbilityRecords(std::ostream& out) const
{
    for (const auto& ability : abilities_) {
        ability->AppendRecord(out);
    }
    for (const auto& trait : traits_) {
        trait->AppendRecord(out);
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
