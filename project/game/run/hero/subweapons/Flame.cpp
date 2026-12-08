#include "game/run/hero/subweapons/SubWeaponCommon.h"

// 火炎放射：間隔ごとに決まった秒だけ、向いている方の扇に入った敵を削って燃やす（覚醒では出し続ける）。

namespace gameplay::subweapon {
namespace {
// 間隔（0 なら出し続ける）・出す秒・届く長さ・扇の半分の角度（度）・0.25秒ごとの威力・燃える毎秒の威力。
struct FlameTier {
    float interval;
    float duration;
    float range;
    float halfAngle;
    float damage;
    float burn;
};
constexpr std::array<FlameTier, survivor::kMaxSubWeaponTier> kFlame{{{3.0f, 1.2f, 4.5f, 25.0f, 0.5f, 0.4f},
                                                                     {2.8f, 1.6f, 5.0f, 25.0f, 0.6f, 0.45f},
                                                                     {2.6f, 1.6f, 5.0f, 32.0f, 0.7f, 0.6f},
                                                                     {2.0f, 1.6f, 6.0f, 32.0f, 0.8f, 0.7f},
                                                                     {0.0f, 0.0f, 6.5f, 42.0f, 0.9f, 0.9f}}};
constexpr float kFlameTick = 0.25f;
constexpr float kFlameBurnSeconds = 2.0f;
constexpr float kDegToRad = 3.14159265f / 180.0f;

class FlameWeapon final : public SubWeaponBehavior {
public:
    void Reset() override
    {
        timer_ = 0.0f;
        wait_ = 0.5f;
    }

    void Update(SubWeaponHost& host, int tier, float dt) override
    {
        if (tier <= 0) {
            return;
        }
        GameWorld& world = host.SubWorld();
        auto& player = *world.resources.player_;
        const myEngine::Vector3 self = player.GetWorldPosition();
        const FlameTier& t = TierOf(kFlame, tier);
        const bool always = t.interval <= 0.0f;
        if (!always && timer_ <= 0.0f) {
            wait_ -= dt;
            if (wait_ <= 0.0f) {
                wait_ += t.interval;
                timer_ = t.duration;
            }
        }
        const bool on = always || timer_ > 0.0f;
        timer_ = (std::max)(0.0f, timer_ - dt);
        if (!on) {
            tick_ = 0.0f;
            return;
        }
        age_ += dt;
        direction_ = myEngine::NormalizeOr(player.GetDirection(), direction_, 0.001f);
        tick_ -= dt;
        if (tick_ > 0.0f) {
            return;
        }
        tick_ += kFlameTick;
        const float cosHalf = std::cos(t.halfAngle * kDegToRad);
        const uint32_t amount = DamageAmount(host.SubDamageUnit(t.damage));
        const float burn = host.SubDamageUnit(t.burn);
        const float reach = t.range * host.SubAreaScale();
        auto inside = [&](const myEngine::Vector3& position, float radius) {
            const myEngine::Vector3 to{position.x - self.x, position.y - self.y, 0.0f};
            const float distance = myEngine::Length(to);
            if (distance > reach + radius) {
                return false;
            }
            if (distance < radius + 0.6f) {
                return true;
            }
            return (to.x * direction_.x + to.y * direction_.y) / distance >= cosHalf;
        };
        for (ExpEnemy* enemy : world.resources.enemyManager_->GetEnemyPtrs()) {
            if (enemy && !enemy->IsDead() && !enemy->IsRunResource() && inside(enemy->GetWorldPosition(), enemy->GetRadius())) {
                damage_ += host.SubDealDamage(enemy, false, amount, self);
                if (!enemy->IsDead()) {
                    enemy->ApplyBurn(burn, kFlameBurnSeconds);
                }
            }
        }
        if (host.SubBossTarget() && inside(world.resources.enemy_->GetWorldPosition(), world.resources.enemy_->GetRadius())) {
            damage_ += host.SubDealDamage(world.resources.enemy_.get(), true, amount, self);
        }
    }

    // 扇の中に、ゆらめく橙と黄の炎の筋を何本も出す。
    void Draw(const SubWeaponHost& host, int tier, const SubWeaponDraw& draw) const override
    {
        if (tier <= 0) {
            return;
        }
        const FlameTier& t = TierOf(kFlame, tier);
        if (t.interval > 0.0f && timer_ <= 0.0f) {
            return;
        }
        const myEngine::Vector3 self = draw.self;
        const myEngine::Vector3 floor{0.0f, 0.0f, SubWeaponDraw::kFloorOffset};
        const float base = std::atan2(direction_.y, direction_.x);
        const float half = t.halfAngle * kDegToRad;
        for (int n = 0; n < 14; ++n) {
            // 時間と筋の番号から、ゆらぎを作る。
            const float wobble = std::sin(age_ * 23.0f + static_cast<float>(n) * 2.7f);
            const float a = base + half * (static_cast<float>(n) / 6.5f - 1.0f) + 0.08f * wobble;
            const float length = t.range * host.SubAreaScale() * (0.55f + 0.45f * std::fabs(std::sin(age_ * 17.0f + static_cast<float>(n) * 1.3f)));
            const myEngine::Vector3 dir{std::cos(a), std::sin(a), 0.0f};
            const myEngine::Vector3 start = self + dir * 0.9f;
            const bool core = n % 3 == 1;
            const myEngine::Vector4 color = core ? myEngine::Vector4{2.4f, 1.9f, 0.5f, 0.85f} : myEngine::Vector4{2.4f, 0.75f, 0.15f, 0.7f};
            if (draw.tubes) {
                // 管の線：自機のすぐ前から、1本おきに長さと太さを変えた細い筋を出す。
                const bool thin = n % 2 == 1;
                const float from = (std::min)(length * 0.5f, 1.15f + 0.2f * wobble);
                tubefx::Line(draw.renderer, draw.look, self + dir * from + floor, self + dir * (thin ? length * 0.72f : length) + floor, thin ? 0.028f : 0.045f,
                             {color.x * 0.3f, color.y * 0.3f, color.z * 0.3f, 0.7f}, draw.cameraForward, 0.8f);
                continue;
            }
            draw.renderer.QueueLine(start + floor, self + dir * length + floor, core ? 0.16f : 0.22f, color);
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"flameDamage\":" << damage_;
    }

private:
    // 出している残り秒・次に出すまでの秒・次に当てるまでの秒・経った秒と出している向き（見た目）。
    float timer_ = 0.0f;
    float wait_ = 0.0f;
    float tick_ = 0.0f;
    float age_ = 0.0f;
    myEngine::Vector3 direction_{1.0f, 0.0f, 0.0f};
    uint64_t damage_ = 0;
};
} // namespace

std::unique_ptr<SubWeaponBehavior> MakeFlame()
{
    return std::make_unique<FlameWeapon>();
}

} // namespace gameplay::subweapon
