#include "game/render/neon/NeonGridRenderer.h"
#include "game/run/hero/traits/TraitBehavior.h"

// ドローンの回収：ドローンから radius の中に落ちている経験値の欠片も、自機へ引き寄せる。

namespace gameplay::trait {
namespace {
using survivor::TraitDefinition;

class DroneGatherTrait final : public TraitBehavior {
public:
    const survivor::TraitInfo& Info() const override
    {
        static const survivor::TraitInfo kInfo{"ドローンの回収",
                                               {{"拾う範囲", &TraitDefinition::radius, 0.05f, 0.5f, 30.0f, "%.2f"}},
                                               [](const TraitDefinition&) { return std::string("ドローンのまわりの経験値も引き寄せる"); }};
        return kInfo;
    }

    float GatherRadius(const TraitDefinition& trait) const override
    {
        return trait.radius;
    }

    // 拾う範囲の薄い輪。
    void Draw(const HeroHost& host, const TraitDefinition& trait, const HeroPartDraw& draw) const override
    {
        const myEngine::Vector4 color = host.HeroColor();
        for (const myEngine::Vector3& drone : host.Companions()) {
            draw.Circle(drone, trait.radius, 0.02f, {color.x, color.y, color.z, 0.1f}, 0.0f, 32);
        }
    }

    void AppendRecord(std::ostream&) const override {}
};
} // namespace

std::unique_ptr<TraitBehavior> MakeDroneGather()
{
    return std::make_unique<DroneGatherTrait>();
}

} // namespace gameplay::trait
