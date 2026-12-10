#include "game/enemy/actor/Enemy.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/run/hero/traits/TraitBehavior.h"
#include "game/session/GameWorld.h"
#include "game/session/GameplaySystems.h"

// 囲まれると防御：radius の中にいる敵1体ごとに、受けるダメージが value ずつ減る（limit まで）。

namespace gameplay::trait {
namespace {
using survivor::TraitDefinition;

class CorneredTrait final : public TraitBehavior {
public:
    const survivor::TraitInfo& Info() const override
    {
        static const survivor::TraitInfo kInfo{
            "囲まれると防御",
            {{"1体ごとの減り方（割合）", &TraitDefinition::value, 0.002f, 0.0f, 1.0f, "%.3f"},
             {"上限（割合）", &TraitDefinition::limit, 0.005f, 0.0f, 0.95f, "%.2f"},
             {"数える範囲", &TraitDefinition::radius, 0.05f, 0.5f, 30.0f, "%.2f"}},
            [](const TraitDefinition& trait) {
                return "まわりの敵1体ごとに、受けるダメージ -" + survivor::PercentText(trait.value) + "%（-" + survivor::PercentText(trait.limit) + "% まで）";
            }};
        return kInfo;
    }

    void Reset() override
    {
        guard_ = 0.0f;
    }

    void Update(HeroHost& host, const TraitDefinition& trait, float) override
    {
        GameWorld& world = host.HostWorld();
        const myEngine::Vector3 self = world.resources.player_->GetWorldPosition();
        int close = 0;
        for (const ExpEnemy* enemy : world.resources.enemyManager_->GetEnemyPtrs()) {
            close += enemy && !enemy->IsDead() && !enemy->IsRunResource() && Planar(enemy->GetWorldPosition(), self) <= trait.radius + enemy->GetRadius() ? 1 : 0;
        }
        guard_ = (std::min)(trait.limit, trait.value * static_cast<float>(close));
        guardMax_ = (std::max)(guardMax_, guard_);
    }

    float DamageTakenScale(const TraitDefinition&) const override
    {
        return 1.0f - guard_;
    }

    // 硬いほど濃い八角の枠。
    void Draw(const HeroHost& host, const TraitDefinition& trait, const HeroPartDraw& draw) const override
    {
        const float strength = trait.limit > 0.0f ? guard_ / trait.limit : 0.0f;
        if (strength > 0.05f) {
            const myEngine::Vector4 color = host.HeroColor();
            draw.Circle(draw.self, 1.55f, 0.05f, {color.x, color.y, color.z, 0.15f + 0.55f * strength}, HeroPartDraw::kTwoPi / 16.0f, 8);
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"corneredMax\":" << guardMax_;
    }

private:
    float guard_ = 0.0f;
    float guardMax_ = 0.0f;
};
} // namespace

std::unique_ptr<TraitBehavior> MakeCornered()
{
    return std::make_unique<CorneredTrait>();
}

} // namespace gameplay::trait
