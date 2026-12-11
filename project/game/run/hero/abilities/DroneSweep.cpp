#include "game/run/hero/abilities/DroneShape.h"

// 全方位掃射（必殺技。計画書 p16 の A2）：duration 秒、ドローンが count 機に増えて自機のまわりを回り、それぞれが外へ毎秒 rate 発撃つ。
// 威力は主砲1発の power 倍。回りながら撃つので、弾は渦を巻いて全方位へ広がる。

namespace gameplay::ability {
namespace {
using survivor::AbilityDefinition;
// 回る輪の半径・広がりきるまでの秒・回る速さ（ラジアン/秒）・弾の速さと大きさ。
constexpr float kRing = 3.4f;
constexpr float kOpenSeconds = 0.25f;
constexpr float kSpinSpeed = 2.2f;
constexpr float kShotSpeed = 1.5f;
constexpr float kShotSize = 0.75f;

class DroneSweepAbility final : public AbilityBehavior {
public:
    const survivor::AbilityInfo& Info() const override
    {
        static const survivor::AbilityInfo kInfo{
            .label = "ドローンの全方位掃射",
            .slot = survivor::AbilitySlot::Ultimate,
            .icon = "ult_sweep",
            .summary = "ドローンが増え、全方位へ撃ち続ける",
            .tiers = {{"威力 ×1.25", "威力 ×1.25"},
                      {"効く時間 ×1.25", "効く時間 ×1.25"},
                      {"挙動が変わる：掃射の弾が2体を貫く", "掃射の弾が2体を貫く"}},
            .numbers = {{"増える数", &AbilityDefinition::count, 0.05f, 1.0f, 16.0f, "%.0f"},
                        {"効く時間（秒）", &AbilityDefinition::duration, 0.02f, 0.1f, 30.0f, "%.2f"},
                        {"弾1発の威力（主砲の倍）", &AbilityDefinition::power, 0.01f, 0.0f, 50.0f, "%.3f"},
                        {"1機の毎秒の発射数", &AbilityDefinition::rate, 0.02f, 0.1f, 30.0f, "%.2f"}},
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
        age_ = 0.0f;
        shotTimer_ = kOpenSeconds;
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
        auto& player = *host.HostWorld().resources.player_;
        left_ = (std::max)(0.0f, left_ - dt);
        age_ += dt;
        angle_ = std::fmod(angle_ + kSpinSpeed * dt, HeroPartDraw::kTwoPi);
        self_ = player.GetWorldPosition();
        count_ = (std::clamp)(static_cast<int>(std::lround(ability.count)), 1, 16);
        shotTimer_ -= dt;
        const myEngine::Vector4 color = host.HeroColor();
        while (shotTimer_ <= 0.0f) {
            shotTimer_ += 1.0f / (std::max)(0.1f, ability.rate);
            for (int i = 0; i < count_; ++i) {
                Player::SurvivorShot shot;
                shot.useOrigin = true;
                shot.origin = PositionOf(i);
                shot.direction = DirectionOf(i);
                shot.damageScale = ability.power * host.ShotPower();
                shot.speedScale = kShotSpeed;
                shot.size = kShotSize;
                shot.pierce = tier >= 3 ? 2 : 0;
                shot.color = {color.x * 2.0f, color.y * 2.0f, color.z * 2.0f, 1.0f};
                if (player.FireSurvivorShot(shot)) {
                    CountShot();
                }
            }
        }
    }

    // 残りの時間の弧（自機のまわり）。
    void Draw(const HeroHost& host, const AbilityDefinition& ability, int, const HeroPartDraw& draw) const override
    {
        if (left_ > 0.0f) {
            const myEngine::Vector4 color = host.HeroColor();
            draw.RemainingArc(left_ / (std::max)(0.001f, ability.duration), {color.x, color.y, color.z, 0.9f});
        }
    }

    void DrawFront(const HeroHost& host, const AbilityDefinition&, int, const HeroFrontDraw& draw) const override
    {
        if (left_ <= 0.0f) {
            return;
        }
        for (int i = 0; i < count_; ++i) {
            DrawDrone(draw, PositionOf(i), DirectionOf(i), host.HeroColor(), 0.85f * Open(), 0.5f);
        }
    }

    void AppendCompanions(std::vector<myEngine::Vector3>& out) const override
    {
        for (int i = 0; left_ > 0.0f && i < count_; ++i) {
            out.push_back(PositionOf(i));
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"sweepShots\":" << GetShots();
    }

private:
    /// @brief 出てくるときと戻るときの広がり（0〜1）。
    float Open() const
    {
        return (std::clamp)((std::min)(age_, left_) / kOpenSeconds, 0.05f, 1.0f);
    }
    myEngine::Vector3 DirectionOf(int index) const
    {
        const float a = angle_ + HeroPartDraw::kTwoPi * static_cast<float>(index) / static_cast<float>(count_);
        return {std::cos(a), std::sin(a), 0.0f};
    }
    myEngine::Vector3 PositionOf(int index) const
    {
        return self_ + DirectionOf(index) * (kRing * Open());
    }

    // 残りの秒・始まってからの秒・次の発射までの秒・回る角度。
    float left_ = 0.0f;
    float age_ = 0.0f;
    float shotTimer_ = 0.0f;
    float angle_ = 0.0f;
    int count_ = 1;
    myEngine::Vector3 self_{};
};
} // namespace

std::unique_ptr<AbilityBehavior> MakeDroneSweep()
{
    return std::make_unique<DroneSweepAbility>();
}

} // namespace gameplay::ability
