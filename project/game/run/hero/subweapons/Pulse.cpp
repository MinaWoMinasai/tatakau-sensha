#include "game/run/hero/subweapons/SubWeaponCommon.h"

// 衝撃の輪：間隔ごとに、自機のまわりを押し返して削る（覚醒では敵の弾も消す）。見た目は機体の衝撃波と同じ。

namespace gameplay::subweapon {
namespace {
class PulseWeapon final : public SubWeaponBehavior {
public:
    void Reset() override { timer_ = 1.0f; }

    void Update(SubWeaponHost& host, int tier, float dt) override
    {
        if (tier <= 0) {
            return;
        }
        const auto& t = TierOf(host.SubNumbers().pulse.tiers, tier);
        timer_ -= dt;
        if (timer_ > 0.0f) {
            return;
        }
        timer_ += t.interval;
        timer_ = (std::max)(timer_, 0.1f);
        host.SubShockwave(host.SubWorld().resources.player_->GetWorldPosition(), t.radius, host.SubDamageUnit(t.damage), t.push, IsAwakened(tier));
        ++pulses_;
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"pulses\":" << pulses_;
    }

private:
    float timer_ = 0.0f;
    int pulses_ = 0;
};
} // namespace

std::unique_ptr<SubWeaponBehavior> MakePulse()
{
    return std::make_unique<PulseWeapon>();
}

} // namespace gameplay::subweapon
