#include "game/run/hero/abilities/SlashShape.h"

// 大回転斬り（必殺技。計画書 p16 の A1）：自機のまわりを一周斬る。届く距離は radius、威力は主砲1発の power 倍、push の強さで吹き飛ばす。
// 一周は duration 秒。囲まれたときに、まわりを空ける。

namespace gameplay::ability {
namespace {
using survivor::AbilityDefinition;
constexpr float kPi = 3.14159265f;

class SpinSlashAbility final : public AbilityBehavior {
public:
    const survivor::AbilityInfo& Info() const override
    {
        static const survivor::AbilityInfo kInfo{
            .label = "大回転斬り",
            .slot = survivor::AbilitySlot::Ultimate,
            .icon = "ult_spin",
            .summary = "まわりを一周斬り、囲んだ敵を吹き飛ばす",
            .tiers = {{"威力 ×1.25", "威力 ×1.25"},
                      {"届く距離 ×1.2", "届く距離 ×1.2"},
                      {"挙動が変わる：続けて逆へもう一周斬る", "続けてもう一周斬る"}},
            .numbers = {{"一周の秒", &AbilityDefinition::duration, 0.01f, 0.1f, 3.0f, "%.2f"},
                        {"威力（主砲の倍）", &AbilityDefinition::power, 0.1f, 0.0f, 200.0f, "%.1f"},
                        {"届く距離", &AbilityDefinition::radius, 0.05f, 1.0f, 30.0f, "%.2f"},
                        {"吹き飛ばし", &AbilityDefinition::push, 0.01f, 0.0f, 0.95f, "%.2f"}},
            .applyTiers =
                [](AbilityDefinition& ability, int tier) {
                    ability.power *= tier >= 1 ? 1.25f : 1.0f;
                    ability.radius *= tier >= 2 ? 1.2f : 1.0f;
                },
        };
        return kInfo;
    }

    void Reset() override
    {
        turnsLeft_ = 0;
        slash_.age = slash_.life;
    }

    bool Use(HeroHost& host, const AbilityDefinition& ability, int tier) override
    {
        turnsLeft_ = tier >= 3 ? 2 : 1;
        Begin(host, ability);
        return true;
    }

    float SecondsLeft() const override
    {
        return turnsLeft_ > 0 ? slash_.life * static_cast<float>(turnsLeft_) - slash_.age : 0.0f;
    }

    void Update(HeroHost& host, const AbilityDefinition& ability, int, float dt) override
    {
        if (turnsLeft_ <= 0) {
            return;
        }
        slash_.age += dt;
        slash_.center = host.HostWorld().resources.player_->GetWorldPosition();
        damage_ += HitSlash(host, slash_, hits_);
        if (slash_.age >= slash_.life && --turnsLeft_ > 0) {
            Begin(host, ability);
        }
    }

    void DrawFront(const HeroHost& host, const AbilityDefinition&, int, const HeroFrontDraw& draw) const override
    {
        if (turnsLeft_ > 0) {
            DrawSlash(slash_, host.HeroColor(), host.HeroSlashFill(), draw);
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"spins\":" << GetShots() << ",\"spinHits\":" << hits_ << ",\"spinDamage\":" << damage_;
    }

private:
    void Begin(const HeroHost& host, const AbilityDefinition& ability)
    {
        const auto& player = *host.HostWorld().resources.player_;
        const myEngine::Vector3 aim = myEngine::NormalizeOr(player.GetDirection(), myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.001f);
        slash_ = {};
        slash_.center = player.GetWorldPosition();
        // 向いている方の後ろから始めて、一周して後ろへ戻る。
        slash_.angle = std::atan2(aim.y, aim.x);
        slash_.half = kPi;
        slash_.reach = ability.radius * host.AreaScale();
        slash_.turn = turn_;
        slash_.life = (std::max)(0.05f, ability.duration);
        slash_.damage = ability.power;
        slash_.push = ability.push;
        turn_ = -turn_;
        CountShot();
    }

    Slash slash_;
    int turnsLeft_ = 0;
    float turn_ = 1.0f;
    int hits_ = 0;
    uint64_t damage_ = 0;
};
} // namespace

std::unique_ptr<AbilityBehavior> MakeSpinSlash()
{
    return std::make_unique<SpinSlashAbility>();
}

} // namespace gameplay::ability
