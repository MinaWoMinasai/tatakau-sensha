#include "game/run/hero/subweapons/SubWeaponCommon.h"

// 迫撃砲（計画書 p8 の F3）：間隔ごとに、届く範囲の敵から何体かを見て、まわりに敵が一番多い所へ落とす
// （落ちる所に印が出て、少し後に爆発）。

namespace gameplay::subweapon {
namespace {
// 間隔・一度に落ちる数・威力（主砲1発に対する倍率）・爆発の半径。
struct MortarTier {
    float interval;
    int shells;
    float damage;
    float radius;
};
constexpr std::array<MortarTier, survivor::kMaxSubWeaponTier> kMortar{{{3.0f, 1, 3.0f, 2.6f}, {3.0f, 1, 3.6f, 2.9f}, {2.6f, 2, 3.6f, 2.9f}, {2.2f, 2, 4.2f, 3.0f}, {2.0f, 3, 4.5f, 3.7f}}};
constexpr float kMortarRange = 16.0f;
constexpr float kMortarFall = 0.7f;
const myEngine::Vector4 kMortarColor{2.3f, 0.5f, 0.3f, 1.0f};

class MortarWeapon final : public SubWeaponBehavior {
public:
    void Reset() override
    {
        timer_ = 1.5f;
        shells_.clear();
    }

    void Update(SubWeaponHost& host, int tier, float dt) override
    {
        if (tier > 0) {
            Fire(host, tier, dt);
        }
        // 落ちている砲弾は、持たなくなっても落ちきる。
        auto& player = *host.SubWorld().resources.player_;
        for (auto it = shells_.begin(); it != shells_.end();) {
            it->timer -= dt;
            if (it->timer > 0.0f) {
                ++it;
                continue;
            }
            player.TriggerBlastAt(it->position, it->radius, it->damage * host.SubShotPower(), kMortarColor, 0.0f);
            ++blasts_;
            it = shells_.erase(it);
        }
    }

    // 落ちる所に、赤い輪が縮みながら点滅する。
    void Draw(const SubWeaponHost&, int, const SubWeaponDraw& draw) const override
    {
        for (const Shell& shell : shells_) {
            const float t = (std::clamp)(shell.timer / kMortarFall, 0.0f, 1.0f);
            const float blink = 0.55f + 0.45f * std::sin(shell.timer * 40.0f);
            draw.Circle(shell.position, shell.radius * (0.35f + 0.65f * t), 0.12f, {kMortarColor.x, kMortarColor.y, kMortarColor.z, 0.85f * blink}, 0.0f, 20);
            draw.Circle(shell.position, shell.radius, 0.06f, {kMortarColor.x, kMortarColor.y, kMortarColor.z, 0.4f}, 0.0f, 20);
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"mortarBlasts\":" << blasts_;
    }

private:
    /// @brief 間隔が来たら、狙う所を選んで砲弾を落とし始める。
    void Fire(SubWeaponHost& host, int tier, float dt)
    {
        GameWorld& world = host.SubWorld();
        const myEngine::Vector3 self = world.resources.player_->GetWorldPosition();
        const MortarTier& t = TierOf(kMortar, tier);
        timer_ -= dt;
        if (timer_ > 0.0f) {
            return;
        }
        std::vector<myEngine::Vector3> candidates;
        for (const ExpEnemy* enemy : world.resources.enemyManager_->GetEnemyPtrs()) {
            if (enemy && !enemy->IsDead() && !enemy->IsRunResource() && Planar(self, enemy->GetWorldPosition()) <= kMortarRange) {
                candidates.push_back(enemy->GetWorldPosition());
            }
        }
        if (host.SubBossTarget() && Planar(self, world.resources.enemy_->GetWorldPosition()) <= kMortarRange) {
            candidates.push_back(world.resources.enemy_->GetWorldPosition());
        }
        if (candidates.empty()) {
            timer_ = 0.2f;
            return;
        }
        timer_ += t.interval;
        timer_ = (std::max)(timer_, 0.1f);
        for (int shell = 0; shell < t.shells; ++shell) {
            // 何体かを選び、まわりの敵の数で比べる（同じ所に落ちないよう、もう印のある所の近くは避ける）。
            myEngine::Vector3 best = candidates[0];
            int bestCount = -1;
            for (int sample = 0; sample < 10; ++sample) {
                const myEngine::Vector3& point = candidates[host.NextSubRandom() % candidates.size()];
                bool taken = false;
                for (const Shell& other : shells_) {
                    taken = taken || Planar(other.position, point) < t.radius;
                }
                int count = taken ? -1000 : 0;
                for (const myEngine::Vector3& other : candidates) {
                    count += Planar(point, other) <= t.radius ? 1 : 0;
                }
                if (count > bestCount) {
                    bestCount = count;
                    best = point;
                }
            }
            shells_.push_back({best, kMortarFall + 0.12f * static_cast<float>(shell), t.radius * host.SubAreaScale(), t.damage});
        }
    }

    // 落ちてくる砲弾（落ちる所・落ちるまでの秒・爆発の半径・威力）。
    struct Shell {
        myEngine::Vector3 position{};
        float timer = 0.0f;
        float radius = 0.0f;
        float damage = 0.0f;
    };
    float timer_ = 0.0f;
    std::vector<Shell> shells_;
    int blasts_ = 0;
};
} // namespace

std::unique_ptr<SubWeaponBehavior> MakeMortar()
{
    return std::make_unique<MortarWeapon>();
}

} // namespace gameplay::subweapon
