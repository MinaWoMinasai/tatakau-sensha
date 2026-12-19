#include "game/run/hero/subweapons/SubWeaponCommon.h"

// 見張りの砲：間隔ごとに、近い敵（覚醒では近い3体）へ1発ずつ撃つ。届く範囲に敵がいなければ待つ。

namespace gameplay::subweapon {
namespace {
const myEngine::Vector4 kTurretColor{0.4f, 2.0f, 1.2f, 1.0f};
// 届く範囲に敵がいないとき、次に見るまでの秒。
constexpr float kRetrySeconds = 0.1f;

class TurretWeapon final : public SubWeaponBehavior {
public:
    void Reset() override { timer_ = 0.5f; }

    void Update(HeroHost& host, int tier, float dt) override
    {
        if (tier <= 0) {
            return;
        }
        GameWorld& world = host.HostWorld();
        auto& player = *world.resources.player_;
        const myEngine::Vector3 self = player.GetWorldPosition();
        const survivor::TurretNumbers& numbers = host.SubNumbers().turret;
        const auto& t = TierOf(numbers.tiers, tier);
        timer_ -= dt;
        if (timer_ > 0.0f) {
            return;
        }
        std::array<std::pair<float, myEngine::Vector3>, survivor::kMaxTurretTargets> targets{};
        size_t found = 0;
        auto consider = [&](const myEngine::Vector3& position) {
            const float distance = Planar(self, position);
            if (distance > numbers.range) {
                return;
            }
            if (found < targets.size()) {
                targets[found++] = {distance, position};
                return;
            }
            auto farthest = std::max_element(targets.begin(), targets.end(), [](const auto& a, const auto& b) {
                return a.first < b.first;
            });
            if (distance < farthest->first) {
                *farthest = {distance, position};
            }
        };
        for (const ExpEnemy* enemy : world.resources.enemyManager_->GetEnemyPtrs()) {
            if (enemy && !enemy->IsDead() && !enemy->IsRunResource()) {
                consider(enemy->GetWorldPosition());
            }
        }
        if (host.BossTarget()) {
            consider(world.resources.enemy_->GetWorldPosition());
        }
        if (found == 0) {
            timer_ = kRetrySeconds;
            return;
        }
        timer_ += t.interval;
        timer_ = (std::max)(timer_, 0.05f);
        std::sort(targets.begin(), targets.begin() + found, [](const auto& a, const auto& b) {
            return a.first < b.first;
        });
        for (size_t i = 0; i < (std::min)(found, static_cast<size_t>(t.targets)); ++i) {
            PlayerWeapons::SurvivorShot shot;
            shot.direction = myEngine::Vector3{targets[i].second.x - self.x, targets[i].second.y - self.y, 0.0f};
            shot.damageScale = t.damage * host.SubShotPower();
            shot.speedScale = numbers.shotSpeed;
            shot.size = numbers.shotSize;
            shot.pierce = t.pierce;
            shot.color = kTurretColor;
            if (player.FireSurvivorShot(shot)) {
                ++shots_;
            }
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"turretShots\":" << shots_;
    }

private:
    float timer_ = 0.0f;
    int shots_ = 0;
};
} // namespace

std::unique_ptr<SubWeaponBehavior> MakeTurret()
{
    return std::make_unique<TurretWeapon>();
}

} // namespace gameplay::subweapon
