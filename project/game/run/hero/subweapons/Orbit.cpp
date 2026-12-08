#include "game/run/hero/subweapons/SubWeaponCommon.h"

// まわる衛星：球は回り続け、間隔ごとに触れている敵へ当てる。覚醒では押し返し、敵の弾も消す。
// 触れないと当たらないので、1回の威力は砲より高め。

namespace gameplay::subweapon {
namespace {
struct OrbitTier {
    int count;
    float ring;
    float damage;
};
constexpr std::array<OrbitTier, survivor::kMaxSubWeaponTier> kOrbit{{{2, 3.0f, 1.2f}, {2, 3.0f, 1.5f}, {3, 3.0f, 1.6f}, {3, 3.4f, 1.9f}, {4, 4.0f, 2.0f}}};
constexpr float kOrbitSpeed = 2.6f;
constexpr float kOrbitTick = 0.3f;
constexpr float kOrbitBall = 0.65f;
constexpr size_t kMaxBalls = 4;

class OrbitWeapon final : public SubWeaponBehavior {
public:
    void Reset() override { tick_ = 0.0f; }

    void Update(SubWeaponHost& host, int tier, float dt) override
    {
        if (tier <= 0) {
            return;
        }
        GameWorld& world = host.SubWorld();
        const OrbitTier& t = TierOf(kOrbit, tier);
        const myEngine::Vector3 self = world.resources.player_->GetWorldPosition();
        host.SetSubSpinAngle(std::fmod(host.SubSpinAngle() + kOrbitSpeed * dt, SubWeaponDraw::kTwoPi));
        std::array<myEngine::Vector3, kMaxBalls> balls{};
        const size_t count = Positions(host, tier, balls);
        tick_ -= dt;
        const bool tick = tick_ <= 0.0f;
        if (tick) {
            tick_ += kOrbitTick;
        }
        const uint32_t amount = DamageAmount(host.SubDamageUnit(t.damage));
        for (ExpEnemy* enemy : world.resources.enemyManager_->GetEnemyPtrs()) {
            if (!tick || !enemy || enemy->IsDead() || enemy->IsRunResource()) {
                continue;
            }
            const myEngine::Vector3 position = enemy->GetWorldPosition();
            for (size_t i = 0; i < count; ++i) {
                if (Planar(balls[i], position) > kOrbitBall + enemy->GetRadius()) {
                    continue;
                }
                if (IsAwakened(tier)) {
                    enemy->ApplyKnockback(myEngine::Vector3{position.x - self.x, position.y - self.y, 0.0f}, 6.0f);
                }
                damage_ += host.SubDealDamage(enemy, false, amount, balls[i]);
                break;
            }
        }
        if (tick && host.SubBossTarget()) {
            Enemy& rival = *world.resources.enemy_;
            for (size_t i = 0; i < count; ++i) {
                if (Planar(balls[i], rival.GetWorldPosition()) <= kOrbitBall + rival.GetRadius()) {
                    damage_ += host.SubDealDamage(&rival, true, amount, balls[i]);
                    break;
                }
            }
        }
        if (IsAwakened(tier)) {
            for (Bullet* bullet : world.resources.bulletManager_->GetBulletPtrs()) {
                if (!bullet || bullet->IsDead() || bullet->GetOwner() == kPlayer) {
                    continue;
                }
                for (size_t i = 0; i < count; ++i) {
                    if (Planar(balls[i], bullet->GetWorldPosition()) <= kOrbitBall + 0.3f) {
                        bullet->ApplyBulletDurabilityDamage(1000000.0f);
                        ++bulletsCleared_;
                        break;
                    }
                }
            }
        }
    }

    // 水色の球（輪を2つ重ねる）。3段目からは少し明るい。
    void Draw(const SubWeaponHost& host, int tier, const SubWeaponDraw& draw) const override
    {
        std::array<myEngine::Vector3, kMaxBalls> balls{};
        const size_t count = Positions(host, tier, balls);
        const float angle = host.SubSpinAngle();
        const float glow = tier >= 3 ? 1.3f : 1.0f;
        for (size_t i = 0; i < count; ++i) {
            draw.Circle(balls[i], kOrbitBall, 0.16f, {0.5f * glow, 1.6f * glow, 2.2f * glow, 0.95f}, angle * 3.0f, 12);
            if (!draw.tubes) {
                draw.Circle(balls[i], kOrbitBall * 0.45f, 0.2f, {1.2f, 2.0f, 2.4f, 0.9f}, -angle * 4.0f, 8);
                continue;
            }
            // 中に、回る向きを指す小さな山形を入れる（ただの輪に見えないように）。
            const float a = std::atan2(balls[i].y - draw.self.y, balls[i].x - draw.self.x) + 1.57079633f;
            const myEngine::Vector3 forward{std::cos(a), std::sin(a), 0.0f}, side{-std::sin(a), std::cos(a), 0.0f};
            const myEngine::Vector3 c = balls[i] + myEngine::Vector3{0.0f, 0.0f, SubWeaponDraw::kFloorOffset};
            const myEngine::Vector4 color{0.25f * glow, 0.6f * glow, 0.8f * glow, 0.9f};
            for (int chevron = 0; chevron < 2; ++chevron) {
                const myEngine::Vector3 tip = c + forward * (0.26f - 0.24f * static_cast<float>(chevron));
                tubefx::Line(draw.renderer, draw.look, tip - forward * 0.18f + side * 0.16f, tip, 0.032f, color, draw.cameraForward);
                tubefx::Line(draw.renderer, draw.look, tip - forward * 0.18f - side * 0.16f, tip, 0.032f, color, draw.cameraForward);
            }
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"orbitDamage\":" << damage_ << ",\"orbitBulletsCleared\":" << bulletsCleared_;
    }

private:
    /// @brief 球の位置（段で数と輪の半径が変わる）。数を返す。
    static size_t Positions(const SubWeaponHost& host, int tier, std::array<myEngine::Vector3, kMaxBalls>& out)
    {
        if (tier <= 0) {
            return 0;
        }
        const OrbitTier& t = TierOf(kOrbit, tier);
        const myEngine::Vector3 self = host.SubWorld().resources.player_->GetWorldPosition();
        for (int i = 0; i < t.count; ++i) {
            const float a = host.SubSpinAngle() + SubWeaponDraw::kTwoPi * static_cast<float>(i) / static_cast<float>(t.count);
            out[static_cast<size_t>(i)] = self + myEngine::Vector3{std::cos(a) * t.ring, std::sin(a) * t.ring, 0.0f};
        }
        return static_cast<size_t>(t.count);
    }

    float tick_ = 0.0f;
    // 記録（自動確認）：与えた量と消した弾。
    uint64_t damage_ = 0;
    int bulletsCleared_ = 0;
};
} // namespace

std::unique_ptr<SubWeaponBehavior> MakeOrbit()
{
    return std::make_unique<OrbitWeapon>();
}

} // namespace gameplay::subweapon
