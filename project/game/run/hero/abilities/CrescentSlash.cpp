#include "game/run/hero/abilities/SlashShape.h"

// 三日月斬り（主武器。計画書 p16 の A1）：cooldown 秒ごとに、向いている方へ angle 度の扇を斬る。届く距離は radius、
// 威力は主砲1発の power 倍、斬った敵を push の強さで外へ押す。1振りは duration 秒で消える。左右交互に振る。

namespace gameplay::ability {
namespace {
using survivor::AbilityDefinition;
constexpr float kDegToRad = 3.14159265f / 180.0f;
// 段で増える物：切り返し（2振り目）までの秒と威力、飛ぶ斬撃の威力・速さ・続く秒。
constexpr float kReturnDelay = 0.16f;
constexpr float kReturnPower = 0.6f;
constexpr float kFlyingPower = 0.6f;
constexpr float kFlyingSpeed = 16.0f;
constexpr float kFlyingSeconds = 0.55f;
constexpr float kFlyingReach = 0.6f;

class CrescentSlashAbility final : public AbilityBehavior {
public:
    const survivor::AbilityInfo& Info() const override
    {
        static const survivor::AbilityInfo kInfo{
            .label = "三日月斬り",
            .slot = survivor::AbilitySlot::Primary,
            .icon = "main_slash",
            .summary = "向いている方を広く斬り、敵を押し返す",
            .tiers = {{"斬った所の敵の弾を消す", "敵の弾も斬って消す"},
                      {"斬る間隔 ×0.75", "斬る間隔 ×0.75"},
                      {"届く距離 ×1.2", "届く距離 ×1.2"},
                      {"威力 ×1.3、扇が30度広がる", "威力 ×1.3・扇 +30度"},
                      {"斬った後、逆から切り返す（威力は6割）", "逆から切り返す（威力6割）"},
                      {"覚醒：斬撃が前へ飛んでいく。斬る間隔 ×0.8", "斬撃が前へ飛ぶ・間隔 ×0.8"}},
            .numbers = {{"斬る間隔（秒）", &AbilityDefinition::cooldown, 0.01f, 0.1f, 10.0f, "%.2f"},
                        {"消えるまでの秒", &AbilityDefinition::duration, 0.005f, 0.05f, 1.0f, "%.3f"},
                        {"威力（主砲の倍）", &AbilityDefinition::power, 0.05f, 0.0f, 50.0f, "%.2f"},
                        {"届く距離", &AbilityDefinition::radius, 0.05f, 1.0f, 20.0f, "%.2f"},
                        {"扇の広さ（度）", &AbilityDefinition::angle, 0.5f, 20.0f, 340.0f, "%.0f"},
                        {"押し出し", &AbilityDefinition::push, 0.005f, 0.0f, 0.95f, "%.3f"}},
            .applyTiers =
                [](AbilityDefinition& ability, int tier) {
                    ability.cooldown *= (tier >= 2 ? 0.75f : 1.0f) * (tier >= 6 ? 0.8f : 1.0f);
                    ability.radius *= tier >= 3 ? 1.2f : 1.0f;
                    ability.power *= tier >= 4 ? 1.3f : 1.0f;
                    ability.angle += tier >= 4 ? 30.0f : 0.0f;
                },
        };
        return kInfo;
    }

    void Reset() override
    {
        slashes_.clear();
        wait_ = 0.3f;
        returnIn_ = -1.0f;
    }

    void Update(HeroHost& host, const AbilityDefinition& ability, int tier, float dt) override
    {
        const myEngine::Vector3 self = host.HostWorld().resources.player_->GetWorldPosition();
        for (Slash& slash : slashes_) {
            slash.age += dt;
            slash.center = slash.IsFlying() ? slash.center + slash.velocity * dt : self;
        }
        wait_ = (std::max)(0.0f, wait_ - dt);
        if (wait_ <= 0.0f && dt > 0.0f && host.PrimaryHeld()) {
            wait_ = (std::max)(0.05f, ability.cooldown);
            Swing(host, ability, 1.0f, tier);
            returnIn_ = tier >= 5 ? kReturnDelay : -1.0f;
            if (tier >= 6) {
                Throw(host, ability);
            }
        }
        if (returnIn_ >= 0.0f) {
            returnIn_ -= dt;
            if (returnIn_ < 0.0f) {
                Swing(host, ability, kReturnPower, tier);
            }
        }
        for (Slash& slash : slashes_) {
            damage_ += HitSlash(host, slash, hits_);
            bulletsCut_ += slash.cutsBullets ? CutBullets(host, slash) : 0;
        }
        std::erase_if(slashes_, [](const Slash& slash) { return slash.age >= slash.life; });
    }

    void DrawFront(const HeroHost& host, const AbilityDefinition&, int, const HeroFrontDraw& draw) const override
    {
        for (const Slash& slash : slashes_) {
            DrawSlash(slash, host.HeroColor(), host.HeroSlashFill(), draw);
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"slashes\":" << GetShots() << ",\"slashHits\":" << hits_ << ",\"slashDamage\":" << damage_ << ",\"slashBulletsCut\":" << bulletsCut_;
    }

private:
    Slash Make(const HeroHost& host, const AbilityDefinition& ability, float power) const
    {
        const auto& player = *host.HostWorld().resources.player_;
        const myEngine::Vector3 aim = myEngine::NormalizeOr(player.GetDirection(), myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.001f);
        Slash slash;
        slash.center = player.GetWorldPosition();
        slash.angle = std::atan2(aim.y, aim.x);
        slash.half = ability.angle * 0.5f * kDegToRad;
        slash.reach = ability.radius * host.AreaScale();
        slash.turn = turn_;
        slash.life = ability.duration;
        slash.damage = ability.power * power;
        slash.push = ability.push;
        return slash;
    }

    /// @brief 1振り足す。振る向きは毎回替える。
    void Swing(const HeroHost& host, const AbilityDefinition& ability, float power, int tier)
    {
        Slash slash = Make(host, ability, power);
        slash.cutsBullets = tier >= 1;
        slashes_.push_back(std::move(slash));
        turn_ = -turn_;
        CountShot();
    }

    /// @brief 覚醒：前へ飛ぶ斬撃を足す。
    void Throw(const HeroHost& host, const AbilityDefinition& ability)
    {
        Slash slash = Make(host, ability, kFlyingPower);
        slash.half = (std::min)(slash.half, 50.0f * kDegToRad);
        slash.reach *= kFlyingReach;
        slash.life = kFlyingSeconds;
        slash.cutsBullets = true;
        slash.velocity = myEngine::Vector3{std::cos(slash.angle), std::sin(slash.angle), 0.0f} * kFlyingSpeed;
        slash.center += slash.velocity * 0.1f;
        slashes_.push_back(std::move(slash));
    }

    std::vector<Slash> slashes_;
    // 次に斬るまでの秒・切り返すまでの秒（負なら無し）・次に振る向き。
    float wait_ = 0.0f;
    float returnIn_ = -1.0f;
    float turn_ = 1.0f;
    // 記録：当てた数・与えた量・消した敵の弾。
    int hits_ = 0;
    uint64_t damage_ = 0;
    int bulletsCut_ = 0;
};
} // namespace

std::unique_ptr<AbilityBehavior> MakeCrescentSlash()
{
    return std::make_unique<CrescentSlashAbility>();
}

} // namespace gameplay::ability
