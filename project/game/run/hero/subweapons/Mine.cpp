#include "game/run/hero/subweapons/SubWeaponCommon.h"

// 置き地雷：間隔ごとに足元へ置く（多すぎたら古い物から消す）。置いて少し経つと、敵が近づいたら爆発する。

namespace gameplay::subweapon {
namespace {
const myEngine::Vector4 kMineColor{2.2f, 0.9f, 0.25f, 1.0f};
constexpr float kMineSize = 0.45f;
// 覚醒の小さな爆発が、元の爆発から遅れる秒と、1つごとのずれ。
constexpr float kClusterDelay = 0.15f;
constexpr float kClusterStep = 0.05f;

class MineWeapon final : public SubWeaponBehavior {
public:
    void Reset() override
    {
        timer_ = 1.0f;
        mines_.clear();
    }

    void Update(SubWeaponHost& host, int tier, float dt) override
    {
        if (tier <= 0) {
            return;
        }
        GameWorld& world = host.SubWorld();
        auto& player = *world.resources.player_;
        const survivor::MineNumbers& numbers = host.SubNumbers().mine;
        const auto& t = TierOf(numbers.tiers, tier);
        timer_ -= dt;
        if (timer_ <= 0.0f) {
            timer_ += t.interval;
            // F2 で数を減らしたときは、減った分もまとめて消す。
            while (mines_.size() >= static_cast<size_t>(numbers.maxPlaced)) {
                mines_.erase(mines_.begin());
            }
            mines_.push_back({player.GetWorldPosition(), 0.0f});
        }
        for (auto it = mines_.begin(); it != mines_.end();) {
            it->age += dt;
            bool trigger = false;
            if (it->age >= numbers.armSeconds) {
                for (const ExpEnemy* enemy : world.resources.enemyManager_->GetEnemyPtrs()) {
                    if (enemy && !enemy->IsDead() && !enemy->IsRunResource() &&
                        Planar(it->position, enemy->GetWorldPosition()) <= numbers.triggerRadius + enemy->GetRadius()) {
                        trigger = true;
                        break;
                    }
                }
                if (!trigger && host.SubBossTarget()) {
                    const Enemy& rival = *world.resources.enemy_;
                    trigger = Planar(it->position, rival.GetWorldPosition()) <= numbers.triggerRadius + rival.GetRadius();
                }
            }
            if (!trigger) {
                ++it;
                continue;
            }
            const float mineRadius = t.radius * host.SubAreaScale();
            player.TriggerBlastAt(it->position, mineRadius, t.damage * host.SubShotPower(), kMineColor, 0.0f);
            ++blasts_;
            // 覚醒：まわりに小さな爆発が続く。
            if (IsAwakened(tier)) {
                for (int i = 0; i < numbers.clusterCount; ++i) {
                    const float a = host.SubSpinAngle() + SubWeaponDraw::kTwoPi * static_cast<float>(i) / static_cast<float>(numbers.clusterCount);
                    const myEngine::Vector3 offset{std::cos(a) * mineRadius * numbers.clusterDistance, std::sin(a) * mineRadius * numbers.clusterDistance, 0.0f};
                    player.TriggerBlastAt(it->position + offset, mineRadius * numbers.clusterRadius, t.damage * numbers.clusterDamage * host.SubShotPower(), kMineColor,
                                          kClusterDelay + kClusterStep * static_cast<float>(i));
                }
            }
            it = mines_.erase(it);
        }
    }

    // 橙の小さな四角。動き出したら点滅する。
    void Draw(const SubWeaponHost& host, int, const SubWeaponDraw& draw) const override
    {
        for (const Placed& mine : mines_) {
            const bool armed = mine.age >= host.SubNumbers().mine.armSeconds;
            const float blink = armed ? 0.55f + 0.45f * std::sin(mine.age * 10.0f) : 0.35f;
            draw.Circle(mine.position, kMineSize, 0.14f, {kMineColor.x, kMineColor.y, kMineColor.z, blink}, 0.785398f, 4);
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"mineBlasts\":" << blasts_;
    }

private:
    // 置いた地雷（位置と経った秒）。
    struct Placed {
        myEngine::Vector3 position{};
        float age = 0.0f;
    };
    float timer_ = 0.0f;
    std::vector<Placed> mines_;
    int blasts_ = 0;
};
} // namespace

std::unique_ptr<SubWeaponBehavior> MakeMine()
{
    return std::make_unique<MineWeapon>();
}

} // namespace gameplay::subweapon
