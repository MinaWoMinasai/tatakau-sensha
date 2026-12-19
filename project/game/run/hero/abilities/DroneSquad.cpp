#include "game/run/hero/abilities/DroneShape.h"

// ドローン編隊（主武器。計画書 p16 の A2）：count 機が、向いている方の前に並んで付いてくる。それぞれが cooldown 秒ごとに、
// radius の中の近い敵を自動で撃つ（威力は主砲1発の power 倍）。向いている方の敵を優先する。

namespace gameplay::ability {
namespace {
using survivor::AbilityDefinition;
// 自機からの距離・隣の機体との角度・追いつく速さ。
constexpr float kRing = 2.5f;
constexpr float kSpacing = 0.95f;
constexpr float kFollowSpeed = 9.0f;
// 向いている方（この内積より前）の敵は、距離をこの割合に見る。別の機体がもう狙っている敵は、遠くに見る。
constexpr float kFocusDot = 0.7f;
constexpr float kFocusScale = 0.45f;
constexpr float kTakenScale = 1.6f;
constexpr float kShotSpeed = 1.7f;
// 段で増える物：着弾の爆発の半径、燃やす威力（弾の威力に対する割合）と秒。
constexpr float kBlastRadius = 1.2f;
constexpr float kBurnShare = 0.4f;
constexpr float kBurnSeconds = 2.5f;

class DroneSquadAbility final : public AbilityBehavior {
public:
    const survivor::AbilityInfo& Info() const override
    {
        static const survivor::AbilityInfo kInfo{
            .label = "ドローン編隊",
            .slot = survivor::AbilitySlot::Primary,
            .icon = "main_drone",
            .summary = "ドローンが近い敵を撃つ。向いている方を優先する",
            .tiers = {{"弾が1体を貫く", "弾が1体を貫く"},
                      {"撃つ間隔 ×0.75", "撃つ間隔 ×0.75"},
                      {"威力 ×1.25", "威力 ×1.25"},
                      {"ドローンが1機増える", "ドローン +1機"},
                      {"弾が当たると小さく爆発する", "弾が当たると小さく爆発"},
                      {"覚醒：もう1機増え、弾が敵を燃やす。撃つ間隔 ×0.8", "もう1機増え、弾が燃やす"}},
            .numbers = {{"ドローンの数", &AbilityDefinition::count, 0.05f, 1.0f, 12.0f, "%.0f"},
                        {"撃つ間隔（秒）", &AbilityDefinition::cooldown, 0.005f, 0.05f, 5.0f, "%.3f"},
                        {"弾1発の威力（主砲の倍）", &AbilityDefinition::power, 0.02f, 0.0f, 50.0f, "%.2f"},
                        {"狙う範囲", &AbilityDefinition::radius, 0.05f, 1.0f, 40.0f, "%.2f"},
                        {"弾の大きさ", &AbilityDefinition::size, 0.01f, 0.2f, 3.0f, "%.2f"}},
            .applyTiers =
                [](AbilityDefinition& ability, int tier) {
                    ability.cooldown *= (tier >= 2 ? 0.75f : 1.0f) * (tier >= 6 ? 0.8f : 1.0f);
                    ability.power *= tier >= 3 ? 1.25f : 1.0f;
                    ability.count += (tier >= 4 ? 1.0f : 0.0f) + (tier >= 6 ? 1.0f : 0.0f);
                },
        };
        return kInfo;
    }

    void Reset() override
    {
        drones_.clear();
    }

    void Update(HeroHost& host, const AbilityDefinition& ability, int tier, float dt) override
    {
        GameWorld& world = host.HostWorld();
        auto& player = *world.resources.player_;
        const myEngine::Vector3 self = player.GetWorldPosition();
        const myEngine::Vector3 aim = myEngine::NormalizeOr(player.GetDirection(), myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.001f);
        // 数が変わったら、増えた機体を自機の所から出す。撃つ時をずらして並べる。
        const size_t count = static_cast<size_t>((std::clamp)(std::lround(ability.count), 1L, 12L));
        while (drones_.size() < count) {
            drones_.push_back({self, aim, ability.cooldown * static_cast<float>(drones_.size()) / static_cast<float>(count), 0.0f, nullptr});
        }
        drones_.resize(count);
        const float follow = 1.0f - std::exp(-kFollowSpeed * dt);
        const float center = std::atan2(aim.y, aim.x);
        for (size_t i = 0; i < count; ++i) {
            Drone& drone = drones_[i];
            const float a = center + kSpacing * (static_cast<float>(i) - 0.5f * static_cast<float>(count - 1));
            const myEngine::Vector3 goal = self + myEngine::Vector3{std::cos(a), std::sin(a), 0.0f} * kRing;
            drone.position += (goal - drone.position) * follow;
            drone.flash = (std::max)(0.0f, drone.flash - 6.0f * dt);
            drone.wait -= dt;
            drone.target = nullptr;
        }
        if (dt <= 0.0f || !host.PrimaryHeld()) {
            return;
        }
        for (Drone& drone : drones_) {
            if (drone.wait > 0.0f) {
                continue;
            }
            myEngine::Vector3 target{};
            if (!FindTarget(host, ability, drone, self, aim, target)) {
                drone.wait = 0.0f;
                drone.facing = aim;
                continue;
            }
            drone.wait = (std::max)(0.03f, drone.wait + ability.cooldown);
            drone.facing = myEngine::NormalizeOr(myEngine::Vector3{target.x - drone.position.x, target.y - drone.position.y, 0.0f}, aim, 0.001f);
            PlayerWeapons::SurvivorShot shot;
            shot.useOrigin = true;
            shot.origin = drone.position;
            shot.direction = drone.facing;
            shot.damageScale = ability.power * host.ShotPower();
            shot.speedScale = kShotSpeed;
            shot.size = ability.size;
            shot.pierce = tier >= 1 ? 1 : 0;
            const myEngine::Vector4 color = host.HeroColor();
            shot.color = {color.x * 2.0f, color.y * 2.0f, color.z * 2.0f, 1.0f};
            if (tier >= 5) {
                shot.blastRadius = kBlastRadius * host.AreaScale();
                shot.blastCenter = 1.0f;
                shot.blastSplash = 0.5f;
            }
            if (tier >= 6) {
                shot.burnScale = ability.power * kBurnShare;
                shot.burnSeconds = kBurnSeconds;
            }
            if (player.FireSurvivorShot(shot)) {
                CountShot();
                drone.flash = 1.0f;
            }
        }
    }

    void DrawFront(const HeroHost& host, const AbilityDefinition&, int, const HeroFrontDraw& draw) const override
    {
        for (const Drone& drone : drones_) {
            DrawDrone(draw, drone.position, drone.facing, host.HeroColor(), 1.0f, drone.flash);
        }
    }

    void AppendCompanions(std::vector<myEngine::Vector3>& out) const override
    {
        for (const Drone& drone : drones_) {
            out.push_back(drone.position);
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"squadShots\":" << GetShots() << ",\"squadDrones\":" << drones_.size();
    }

private:
    struct Drone {
        myEngine::Vector3 position{};
        myEngine::Vector3 facing{1.0f, 0.0f, 0.0f};
        /// @brief 次に撃つまでの秒・撃った直後の光り方・今回狙った相手。
        float wait = 0.0f;
        float flash = 0.0f;
        const Collider* target = nullptr;
    };

    /// @brief 一番近い敵を探す。向いている方の敵は近く、ほかの機体が狙っている敵は遠く見る。
    bool FindTarget(const HeroHost& host, const AbilityDefinition& ability, Drone& drone, const myEngine::Vector3& self, const myEngine::Vector3& aim,
                    myEngine::Vector3& target) const
    {
        float best = 0.0f;
        ForEachTarget(host, [&](const Collider* enemy, bool, const myEngine::Vector3& position, float radius) {
            const float distance = Planar(drone.position, position) - radius;
            if (distance > ability.radius) {
                return;
            }
            const myEngine::Vector3 to = myEngine::NormalizeOr(myEngine::Vector3{position.x - self.x, position.y - self.y, 0.0f}, aim, 0.001f);
            float cost = (std::max)(0.1f, distance) * (to.x * aim.x + to.y * aim.y >= kFocusDot ? kFocusScale : 1.0f);
            for (const Drone& other : drones_) {
                cost *= &other != &drone && other.target == enemy ? kTakenScale : 1.0f;
            }
            if (!drone.target || cost < best) {
                best = cost;
                drone.target = enemy;
                target = position;
            }
        });
        return drone.target != nullptr;
    }

    std::vector<Drone> drones_;
};
} // namespace

std::unique_ptr<AbilityBehavior> MakeDroneSquad()
{
    return std::make_unique<DroneSquadAbility>();
}

} // namespace gameplay::ability
