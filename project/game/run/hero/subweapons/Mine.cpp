#include "game/run/hero/subweapons/SubWeaponCommon.h"

// 置き地雷：間隔ごとに足元へ置く（多すぎたら古い物から消す）。置いて少し経つと、敵が近づいたら爆発する。

namespace gameplay::subweapon {
namespace {
// 置く間隔・威力・爆発の半径。
struct MineTier {
    float interval;
    float damage;
    float radius;
};
constexpr std::array<MineTier, survivor::kMaxSubWeaponTier> kMine{{{2.5f, 2.5f, 2.4f}, {2.1f, 3.0f, 2.5f}, {1.7f, 3.5f, 2.6f}, {1.5f, 3.8f, 2.9f}, {1.5f, 4.0f, 3.4f}}};
constexpr size_t kMineMax = 6;
constexpr float kMineArm = 0.6f;
constexpr float kMineTrigger = 1.4f;
const myEngine::Vector4 kMineColor{2.2f, 0.9f, 0.25f, 1.0f};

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
        const MineTier& t = TierOf(kMine, tier);
        timer_ -= dt;
        if (timer_ <= 0.0f) {
            timer_ += t.interval;
            if (mines_.size() >= kMineMax) {
                mines_.erase(mines_.begin());
            }
            mines_.push_back({player.GetWorldPosition(), 0.0f});
        }
        for (auto it = mines_.begin(); it != mines_.end();) {
            it->age += dt;
            bool trigger = false;
            if (it->age >= kMineArm) {
                for (const ExpEnemy* enemy : world.resources.enemyManager_->GetEnemyPtrs()) {
                    if (enemy && !enemy->IsDead() && !enemy->IsRunResource() &&
                        Planar(it->position, enemy->GetWorldPosition()) <= kMineTrigger + enemy->GetRadius()) {
                        trigger = true;
                        break;
                    }
                }
                if (!trigger && host.SubBossTarget()) {
                    const Enemy& rival = *world.resources.enemy_;
                    trigger = Planar(it->position, rival.GetWorldPosition()) <= kMineTrigger + rival.GetRadius();
                }
            }
            if (!trigger) {
                ++it;
                continue;
            }
            const float mineRadius = t.radius * host.SubAreaScale();
            player.TriggerBlastAt(it->position, mineRadius, t.damage * host.SubShotPower(), kMineColor, 0.0f);
            ++blasts_;
            // 覚醒：まわりに小さな爆発が3つ続く。
            if (IsAwakened(tier)) {
                for (int i = 0; i < 3; ++i) {
                    const float a = host.SubSpinAngle() + SubWeaponDraw::kTwoPi * static_cast<float>(i) / 3.0f;
                    const myEngine::Vector3 offset{std::cos(a) * mineRadius * 0.9f, std::sin(a) * mineRadius * 0.9f, 0.0f};
                    player.TriggerBlastAt(it->position + offset, mineRadius * 0.6f, t.damage * 0.5f * host.SubShotPower(), kMineColor,
                                          0.15f + 0.05f * static_cast<float>(i));
                }
            }
            it = mines_.erase(it);
        }
    }

    // 橙の小さな四角。動き出したら点滅する。
    void Draw(const SubWeaponHost&, int, const SubWeaponDraw& draw) const override
    {
        for (const Placed& mine : mines_) {
            const bool armed = mine.age >= kMineArm;
            const float blink = armed ? 0.55f + 0.45f * std::sin(mine.age * 10.0f) : 0.35f;
            draw.Circle(mine.position, 0.45f, 0.14f, {kMineColor.x, kMineColor.y, kMineColor.z, blink}, 0.785398f, 4);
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
