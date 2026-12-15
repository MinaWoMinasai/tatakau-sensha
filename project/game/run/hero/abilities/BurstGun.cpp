#include "game/run/hero/abilities/AbilityCommon.h"

// 拡散連射（主武器。計画書 p7 の E5）：撃つ操作の間（自動で撃つなら いつも）、毎秒 rate 発で duration 発を撃ち、撃ち終えたら cooldown 秒待つ。
// 弾は向いている方から ±radius 度ばらけ、威力は主砲1発の power 倍、大きさは size 倍。
// 標準型の専用スキル（計画書 p8 の F2）もここで効かせる：狙いすます・弾帯・戦場の勘。

namespace gameplay::ability {
namespace {
using survivor::AbilityDefinition;
using survivor::HeroSkill;
constexpr float kShotSpeed = 1.3f;

/// @brief 強化の段を効かせた後の値。
struct Stats {
    int shots = 5;
    float rate = 2.5f;
    float cooldown = 1.0f;
    float damage = 1.0f;
    float spreadDeg = 8.0f;
    float size = 1.0f;
    int pierce = 0;
    float bulletHp = 1.0f;
    float blastRadius = 0.0f;
    float burnDps = 0.0f;
    float burnSeconds = 0.0f;
};

/// @brief 段ごとに足すこと。文は下の Info の tiers（Lv1 が段0なので、tier 1 で Lv2）。
Stats StatsAt(const AbilityDefinition& ability, int tier)
{
    Stats stats;
    stats.shots = (std::max)(1, static_cast<int>(std::lround(ability.duration)));
    stats.rate = (std::max)(0.5f, ability.rate);
    stats.cooldown = (std::max)(0.0f, ability.cooldown);
    stats.damage = ability.power;
    stats.spreadDeg = ability.radius;
    stats.size = ability.size > 0.0f ? ability.size : 1.0f;
    if (tier >= 1) {
        stats.pierce += 1;
        stats.bulletHp += 1.0f;
    }
    if (tier >= 2) {
        stats.cooldown *= 0.7f;
    }
    if (tier >= 3) {
        stats.rate *= 1.4f;
    }
    if (tier >= 4) {
        stats.pierce += 1;
        stats.bulletHp += 1.0f;
        stats.damage *= 1.2f;
    }
    if (tier >= 5) {
        stats.blastRadius = 1.4f;
    }
    if (tier >= 6) {
        stats.burnDps = ability.power * 0.6f;
        stats.burnSeconds = 3.0f;
        stats.cooldown *= 0.7f;
        stats.rate *= 1.2f;
    }
    return stats;
}

class BurstGunAbility final : public AbilityBehavior {
public:
    const survivor::AbilityInfo& Info() const override
    {
        static const survivor::AbilityInfo kInfo{
            .label = "拡散連射",
            .slot = survivor::AbilitySlot::Primary,
            .icon = "main",
            .summary = "5発を広げて続けて撃つ",
            .tiers = {{"弾が敵を1体・敵の弾を1つ貫く", "弾が敵を1体・敵の弾を1つ貫く"},
                      {"撃ち終えてからの待ち時間 ×0.7", "次の連射までの待ち時間 ×0.7"},
                      {"連射が速くなる ×1.4", "連射の速さ ×1.4"},
                      {"さらに1つ貫き、威力 ×1.2", "貫く数 +1・威力 ×1.2"},
                      {"弾が当たった所で小さく爆発する", "当たると小さく爆発"},
                      {"覚醒：当たった敵が燃えて3秒削られる。待ち時間 ×0.7・連射 ×1.2",
                       "当たった敵が3秒燃える\n待ち時間 ×0.7・連射の速さ ×1.2"}},
            .numbers = {{"撃ち終えてからの待ち（秒）", &AbilityDefinition::cooldown, 0.05f, 0.0f, 60.0f, "%.2f"},
                        {"一度の連射の弾の数", &AbilityDefinition::duration, 0.02f, 1.0f, 30.0f, "%.0f"},
                        {"弾1発の威力（主砲の倍）", &AbilityDefinition::power, 0.01f, 0.0f, 50.0f, "%.3f"},
                        {"ばらけ（度）", &AbilityDefinition::radius, 0.05f, 0.0f, 40.0f, "%.2f"},
                        {"毎秒の発射数", &AbilityDefinition::rate, 0.01f, 0.0f, 60.0f, "%.2f"},
                        {"弾の大きさ", &AbilityDefinition::size, 0.01f, 0.0f, 10.0f, "%.2f"}},
        };
        return kInfo;
    }

    void Reset() override
    {
        shotsLeft_ = 0;
        shotTimer_ = 0.0f;
        cooldown_ = 0.0f;
        hasLastPosition_ = false;
        steadyTimer_ = 0.0f;
        battleStacks_ = 0;
        battleTimer_ = 0.0f;
    }

    void OnKill(const HeroHost& host) override
    {
        const int max = survivor::BattleSenseMaxStacks(host.SkillTier(HeroSkill::BattleSense));
        if (max <= 0) {
            return;
        }
        battleStacks_ = (std::min)(max, battleStacks_ + 1);
        battleStacksMax_ = (std::max)(battleStacksMax_, battleStacks_);
        battleTimer_ = survivor::kBattleSenseSeconds;
    }

    void Update(HeroHost& host, const AbilityDefinition& ability, int tier, float dt) override
    {
        auto& player = *host.HostWorld().resources.player_;
        Stats stats = StatsAt(ability, tier);
        const bool steady = ApplySkills(host, stats, player.GetWorldPosition(), dt);
        cooldown_ = (std::max)(0.0f, cooldown_ - dt);
        if (shotsLeft_ <= 0) {
            // 待ち時間が明けて、押していれば次の連射を始める（自動で撃つなら押していることになる）。
            if (cooldown_ > 0.0f || !host.PrimaryHeld()) {
                return;
            }
            shotsLeft_ = stats.shots;
            shotTimer_ = 0.0f;
            ++volleys_;
            shotsPerVolleyMax_ = (std::max)(shotsPerVolleyMax_, stats.shots);
        }
        const myEngine::Vector3 aim = myEngine::NormalizeOr(player.GetDirection(), myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.001f);
        shotTimer_ -= dt;
        while (shotsLeft_ > 0 && shotTimer_ <= 0.0f) {
            shotTimer_ += 1.0f / (std::max)(0.5f, stats.rate);
            // 向いている方から ±spreadDeg 度ばらける。
            const float unit = static_cast<float>(host.NextRandom() & 0xFFFFu) / 65535.0f * 2.0f - 1.0f;
            const float angle = unit * stats.spreadDeg * myEngine::kDegToRad;
            const float c = std::cos(angle), s = std::sin(angle);
            PlayerWeapons::SurvivorShot shot;
            shot.direction = myEngine::Vector3{aim.x * c - aim.y * s, aim.x * s + aim.y * c, 0.0f};
            shot.damageScale = stats.damage * host.ShotPower();
            shot.speedScale = kShotSpeed;
            shot.size = stats.size;
            shot.pierce = stats.pierce;
            shot.bulletHp = stats.bulletHp;
            shot.blastRadius = stats.blastRadius;
            shot.blastCenter = 1.0f;
            shot.blastSplash = 0.5f;
            shot.burnScale = stats.burnDps;
            shot.burnSeconds = stats.burnSeconds;
            if (player.FireSurvivorShot(shot)) {
                CountShot();
                steadyShots_ += steady ? 1 : 0;
            }
            if (--shotsLeft_ <= 0) {
                cooldown_ = stats.cooldown;
            }
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"burstShots\":" << GetShots() << ",\"burstVolleys\":" << volleys_ << ",\"burstShotsPerVolleyMax\":" << shotsPerVolleyMax_
            << ",\"steadyShots\":" << steadyShots_ << ",\"battleStacksMax\":" << battleStacksMax_;
    }

private:
    /// @brief 専用スキルを値に効かせる。狙いすますが効いていれば真。
    bool ApplySkills(const HeroHost& host, Stats& stats, const myEngine::Vector3& position, float dt)
    {
        if (hasLastPosition_ && dt > 0.0f) {
            steadyTimer_ = Planar(position, lastPosition_) / dt < survivor::kSteadyAimSpeed ? steadyTimer_ + dt : 0.0f;
        }
        lastPosition_ = position;
        hasLastPosition_ = true;
        const int steadyTier = host.SkillTier(HeroSkill::SteadyAim);
        const bool steady = steadyTier > 0 && steadyTimer_ >= survivor::kSteadyAimDelay;
        if (steady) {
            stats.damage *= survivor::SteadyAimDamage(steadyTier);
            stats.spreadDeg *= steadyTier >= 3 ? 0.5f : 1.0f;
        }
        stats.shots += survivor::AmmoBeltShots(host.SkillTier(HeroSkill::AmmoBelt));
        battleTimer_ -= dt;
        if (battleTimer_ <= 0.0f) {
            battleStacks_ = 0;
        }
        stats.rate *= 1.0f + survivor::kBattleSensePerStack * static_cast<float>(battleStacks_);
        return steady;
    }

    // 今の連射の残りの発数・次の弾までの秒・撃ち終えてからの残りの待ち時間・撃った連射の数。
    int shotsLeft_ = 0;
    float shotTimer_ = 0.0f;
    float cooldown_ = 0.0f;
    int volleys_ = 0;
    // 専用スキル：狙いすます（前の位置と、落ち着いている秒）・戦場の勘（重なりと残り秒）。
    myEngine::Vector3 lastPosition_{};
    bool hasLastPosition_ = false;
    float steadyTimer_ = 0.0f;
    int battleStacks_ = 0;
    float battleTimer_ = 0.0f;
    // 記録：狙いすますが効いた弾・戦場の勘の一番多い重なり・連射の弾の一番多い数。
    int steadyShots_ = 0;
    int battleStacksMax_ = 0;
    int shotsPerVolleyMax_ = 0;
};
} // namespace

std::unique_ptr<AbilityBehavior> MakeBurstGun()
{
    return std::make_unique<BurstGunAbility>();
}

} // namespace gameplay::ability
