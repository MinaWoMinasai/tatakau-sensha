#include "game/run/hero/subweapons/SubWeaponCommon.h"

// 随伴機：自機のまわりの輪の上をゆっくり回る位置へ、遅れて付いていく。間隔ごとに、それぞれが近い敵へ1発撃つ。

namespace gameplay::subweapon {
namespace {
// 数・撃つ間隔・威力・貫く数。
struct DroneTier {
    int count;
    float interval;
    float damage;
    int pierce;
};
constexpr std::array<DroneTier, survivor::kMaxSubWeaponTier> kDrone{{{1, 0.9f, 0.9f, 0}, {1, 0.7f, 1.0f, 0}, {2, 0.7f, 1.0f, 0}, {2, 0.55f, 1.2f, 1}, {3, 0.5f, 1.3f, 2}}};
constexpr float kDroneRange = 13.0f;
constexpr float kDroneRing = 2.2f;
const myEngine::Vector4 kDroneColor{2.2f, 1.9f, 0.4f, 1.0f};
constexpr size_t kMaxDrones = 3;

class DroneWeapon final : public SubWeaponBehavior {
public:
    void Reset() override
    {
        placed_ = false;
        timer_ = 0.5f;
    }

    void Update(SubWeaponHost& host, int tier, float dt) override
    {
        if (tier <= 0) {
            placed_ = false;
            return;
        }
        GameWorld& world = host.SubWorld();
        auto& player = *world.resources.player_;
        const myEngine::Vector3 self = player.GetWorldPosition();
        const DroneTier& t = TierOf(kDrone, tier);
        angle_ = std::fmod(angle_ + 0.9f * dt, SubWeaponDraw::kTwoPi);
        const float follow = 1.0f - std::exp(-6.0f * dt);
        for (int i = 0; i < t.count; ++i) {
            const float a = angle_ + SubWeaponDraw::kTwoPi * static_cast<float>(i) / static_cast<float>(t.count);
            const myEngine::Vector3 goal = self + myEngine::Vector3{std::cos(a) * kDroneRing, std::sin(a) * kDroneRing, 0.0f};
            myEngine::Vector3& position = positions_[static_cast<size_t>(i)];
            position = placed_ ? position + (goal - position) * follow : goal;
        }
        placed_ = true;
        timer_ -= dt;
        if (timer_ > 0.0f) {
            return;
        }
        timer_ += t.interval;
        timer_ = (std::max)(timer_, 0.05f);
        const auto enemies = world.resources.enemyManager_->GetEnemyPtrs();
        for (int i = 0; i < t.count; ++i) {
            const myEngine::Vector3 from = positions_[static_cast<size_t>(i)];
            float nearest = kDroneRange;
            myEngine::Vector3 target{};
            bool found = false;
            for (const ExpEnemy* enemy : enemies) {
                if (!enemy || enemy->IsDead() || enemy->IsRunResource()) {
                    continue;
                }
                const float distance = Planar(from, enemy->GetWorldPosition());
                if (distance < nearest) {
                    nearest = distance;
                    target = enemy->GetWorldPosition();
                    found = true;
                }
            }
            if (host.SubBossTarget() && Planar(from, world.resources.enemy_->GetWorldPosition()) < nearest) {
                target = world.resources.enemy_->GetWorldPosition();
                found = true;
            }
            if (!found) {
                continue;
            }
            Player::SurvivorShot shot;
            shot.direction = myEngine::Vector3{target.x - from.x, target.y - from.y, 0.0f};
            shot.damageScale = t.damage * host.SubShotPower();
            shot.speedScale = 1.5f;
            shot.size = 0.6f;
            shot.pierce = t.pierce;
            shot.color = kDroneColor;
            shot.useOrigin = true;
            shot.origin = from;
            if (player.FireSurvivorShot(shot)) {
                ++shots_;
            }
        }
    }

    // 黄色の小さな三角（回りながら）。管の線では、自機から見て外を向いた矢じり。
    void Draw(const SubWeaponHost&, int tier, const SubWeaponDraw& draw) const override
    {
        if (tier <= 0 || !placed_) {
            return;
        }
        for (int i = 0; i < TierOf(kDrone, tier).count; ++i) {
            const myEngine::Vector3& p = positions_[static_cast<size_t>(i)];
            if (draw.tubes) {
                // 敵のいる外側へ撃つ機体に見えるように。
                const myEngine::Vector3 out = myEngine::NormalizeOr(p - draw.self, myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.001f);
                const myEngine::Vector3 side{-out.y, out.x, 0.0f};
                const myEngine::Vector3 c = p + myEngine::Vector3{0.0f, 0.0f, SubWeaponDraw::kFloorOffset};
                const myEngine::Vector3 points[4]{c + out * 0.5f, c - out * 0.3f + side * 0.34f, c - out * 0.08f, c - out * 0.3f - side * 0.34f};
                for (int edge = 0; edge < 4; ++edge) {
                    tubefx::Line(draw.renderer, draw.look, points[edge], points[(edge + 1) % 4], 0.045f, {1.0f, 0.85f, 0.18f, 0.95f}, draw.cameraForward, 0.6f);
                }
                continue;
            }
            draw.Circle(p, 0.42f, 0.14f, kDroneColor, angle_ * 4.0f, 3);
            draw.Circle(p, 0.16f, 0.16f, {2.4f, 2.2f, 1.2f, 0.9f}, 0.0f, 6);
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"droneShots\":" << shots_;
    }

private:
    // 位置（自機を追う）・置いたか・回る角度・次に撃つまでの秒。
    std::array<myEngine::Vector3, kMaxDrones> positions_{};
    bool placed_ = false;
    float angle_ = 0.0f;
    float timer_ = 0.0f;
    int shots_ = 0;
};
} // namespace

std::unique_ptr<SubWeaponBehavior> MakeDrone()
{
    return std::make_unique<DroneWeapon>();
}

} // namespace gameplay::subweapon
