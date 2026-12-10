#include "game/render/neon/NeonGridRenderer.h"
#include "game/run/hero/traits/TraitBehavior.h"

// ドローンの守り：出ているドローン1機ごとに、受けるダメージが value ずつ減る（limit まで）。必殺技で増えている間は、さらに硬い。

namespace gameplay::trait {
namespace {
using survivor::TraitDefinition;

class DroneGuardTrait final : public TraitBehavior {
public:
    const survivor::TraitInfo& Info() const override
    {
        static const survivor::TraitInfo kInfo{
            "ドローンの守り",
            {{"1機ごとの減り方（割合）", &TraitDefinition::value, 0.002f, 0.0f, 1.0f, "%.3f"},
             {"上限（割合）", &TraitDefinition::limit, 0.005f, 0.0f, 0.95f, "%.2f"}},
            [](const TraitDefinition& trait) {
                return "ドローン1機ごとに、受けるダメージ -" + survivor::PercentText(trait.value) + "%（-" + survivor::PercentText(trait.limit) + "% まで）";
            }};
        return kInfo;
    }

    void Reset() override
    {
        guard_ = 0.0f;
    }

    void Update(HeroHost& host, const TraitDefinition& trait, float) override
    {
        guard_ = (std::min)(trait.limit, trait.value * static_cast<float>(host.Companions().size()));
        guardMax_ = (std::max)(guardMax_, guard_);
    }

    float DamageTakenScale(const TraitDefinition&) const override
    {
        return 1.0f - guard_;
    }

    // 守りの線：ドローンと自機をつなぐ。
    void Draw(const HeroHost& host, const TraitDefinition&, const HeroPartDraw& draw) const override
    {
        const myEngine::Vector4 color = host.HeroColor();
        const myEngine::Vector3 offset{0.0f, 0.0f, HeroPartDraw::kFloorOffset};
        for (const myEngine::Vector3& drone : host.Companions()) {
            const myEngine::Vector3 out = myEngine::NormalizeOr(drone - draw.self, myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.001f);
            tubefx::Line(draw.renderer, draw.look, draw.self + out * 1.2f + offset, drone - out * 0.5f + offset, 0.025f, {color.x, color.y, color.z, 0.3f},
                         draw.cameraForward, 0.5f);
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"droneGuardMax\":" << guardMax_;
    }

private:
    float guard_ = 0.0f;
    float guardMax_ = 0.0f;
};
} // namespace

std::unique_ptr<TraitBehavior> MakeDroneGuard()
{
    return std::make_unique<DroneGuardTrait>();
}

} // namespace gameplay::trait
