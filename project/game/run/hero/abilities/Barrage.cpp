#include "game/run/hero/abilities/AbilityCommon.h"

// 弾幕（必殺技）：duration 秒、半径 radius の中の近い敵へ順に、毎秒 rate 発、主砲1発の power 倍の弾を撃つ。熱は使わない。

namespace gameplay::ability {
namespace {
using survivor::AbilityDefinition;
const myEngine::Vector4 kGold{2.2f, 1.7f, 0.35f, 1.0f};
// 同時に狙う敵の数（同じ敵ばかりに撃たない）と、弾の速さ・大きさ。
constexpr size_t kTargets = 8;
constexpr float kShotSpeed = 1.8f;
constexpr float kShotSize = 0.8f;

class BarrageAbility final : public AbilityBehavior {
public:
    const survivor::AbilityInfo& Info() const override
    {
        static const survivor::AbilityInfo kInfo{
            .label = "自動で狙う弾幕",
            .slot = survivor::AbilitySlot::Ultimate,
            .icon = "ultimate",
            .summary = "しばらく、近くの敵を自動で撃ち続ける",
            .tiers = {{"威力 ×1.25", "威力 ×1.25"},
                      {"効く時間 ×1.25", "効く時間 ×1.25"},
                      {"挙動が変わる：弾幕の弾が2体を貫く", "弾幕の弾が2体を貫く"}},
            .numbers = {{"効く時間（秒）", &AbilityDefinition::duration, 0.02f, 0.0f, 30.0f, "%.2f"},
                        {"弾1発の威力（主砲の倍）", &AbilityDefinition::power, 0.01f, 0.0f, 50.0f, "%.3f"},
                        {"狙う範囲", &AbilityDefinition::radius, 0.05f, 0.0f, 40.0f, "%.2f"},
                        {"毎秒の発射数", &AbilityDefinition::rate, 0.01f, 0.0f, 60.0f, "%.2f"}},
            .applyTiers =
                [](AbilityDefinition& ability, int tier) {
                    ability.power *= tier >= 1 ? 1.25f : 1.0f;
                    ability.duration *= tier >= 2 ? 1.25f : 1.0f;
                },
        };
        return kInfo;
    }

    void Reset() override
    {
        left_ = 0.0f;
    }

    bool Use(HeroHost&, const AbilityDefinition& ability, int) override
    {
        left_ = ability.duration;
        shotTimer_ = 0.0f;
        return true;
    }

    float SecondsLeft() const override
    {
        return left_;
    }

    void Update(HeroHost& host, const AbilityDefinition& ability, int tier, float dt) override
    {
        if (left_ <= 0.0f) {
            return;
        }
        left_ = (std::max)(0.0f, left_ - dt);
        seconds_ += dt;
        shotTimer_ -= dt;
        GameWorld& world = host.HostWorld();
        auto& player = *world.resources.player_;
        const myEngine::Vector3 origin = player.GetWorldPosition();
        const float interval = 1.0f / (std::max)(1.0f, ability.rate);
        while (shotTimer_ <= 0.0f) {
            shotTimer_ += interval;
            // 狙う範囲の中の近い敵を集め、順に狙う。ボスがいれば候補に入れる。
            std::array<std::pair<float, myEngine::Vector3>, kTargets + 1> targets{};
            size_t count = 0;
            const auto nearer = [](const auto& a, const auto& b) {
                return a.first < b.first;
            };
            for (const ExpEnemy* enemy : world.resources.enemyManager_->GetEnemyPtrs()) {
                if (!enemy || enemy->IsDead()) {
                    continue;
                }
                const myEngine::Vector3 position = enemy->GetWorldPosition();
                const float distance = Planar(position, origin);
                if (distance > ability.radius) {
                    continue;
                }
                if (count < kTargets) {
                    targets[count++] = {distance, position};
                } else {
                    auto farthest = std::max_element(targets.begin(), targets.begin() + kTargets, nearer);
                    if (distance < farthest->first) {
                        *farthest = {distance, position};
                    }
                }
            }
            if (host.BossTarget()) {
                const myEngine::Vector3 position = world.resources.enemy_->GetWorldPosition();
                const float distance = Planar(position, origin);
                if (distance <= ability.radius) {
                    targets[count++] = {distance, position};
                }
            }
            if (count == 0) {
                continue;
            }
            std::sort(targets.begin(), targets.begin() + count, nearer);
            const myEngine::Vector3 target = targets[next_++ % count].second;
            PlayerWeapons::SurvivorShot shot;
            shot.direction = myEngine::Vector3{target.x - origin.x, target.y - origin.y, 0.0f};
            shot.damageScale = ability.power * host.ShotPower();
            shot.speedScale = kShotSpeed;
            shot.size = kShotSize;
            shot.color = kGold;
            // 強化の3段目：弾幕の弾が2体を貫く。
            shot.pierce = tier >= 3 ? 2 : 0;
            if (player.FireSurvivorShot(shot)) {
                CountShot();
            }
        }
    }

    // 自機のまわりの金色の輪。残りの時間の分だけの弧にする。
    void Draw(const HeroHost&, const AbilityDefinition& ability, int, const HeroPartDraw& draw) const override
    {
        if (left_ > 0.0f) {
            draw.RemainingArc(left_ / (std::max)(0.001f, ability.duration), {kGold.x, kGold.y, kGold.z, 0.9f});
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"barrageShots\":" << GetShots() << ",\"barrageSeconds\":" << seconds_;
    }

private:
    // 残りの秒・次の発射までの秒・狙う順番・効いていた秒の合計（記録）。
    float left_ = 0.0f;
    float shotTimer_ = 0.0f;
    size_t next_ = 0;
    float seconds_ = 0.0f;
};
} // namespace

std::unique_ptr<AbilityBehavior> MakeBarrage()
{
    return std::make_unique<BarrageAbility>();
}

} // namespace gameplay::ability
