#include "game/render/neon/NeonGridRenderer.h"
#include "game/run/hero/traits/TraitBehavior.h"
#include "game/session/GameWorld.h"

// 倒すと加速：敵を倒すたびに移動が value ずつ速くなる（limit まで）。seconds 秒倒さないでいると、少しずつ元に戻る。

namespace gameplay::trait {
namespace {
using survivor::TraitDefinition;
// 倒さない間に戻る速さ（上限に対する割合、毎秒）。
constexpr float kFallPerSecond = 0.8f;

class KillRushTrait final : public TraitBehavior {
public:
    const survivor::TraitInfo& Info() const override
    {
        static const survivor::TraitInfo kInfo{
            "倒すと加速",
            {{"1体ごとの速さ（割合）", &TraitDefinition::value, 0.002f, 0.0f, 1.0f, "%.3f"},
             {"上限（割合）", &TraitDefinition::limit, 0.005f, 0.0f, 3.0f, "%.2f"},
             {"続く秒", &TraitDefinition::seconds, 0.05f, 0.1f, 30.0f, "%.2f"}},
            [](const TraitDefinition& trait) {
                return "敵を倒すたびに移動 +" + survivor::PercentText(trait.value) + "%（+" + survivor::PercentText(trait.limit) + "% まで）";
            }};
        return kInfo;
    }

    void Reset() override
    {
        bonus_ = 0.0f;
        left_ = 0.0f;
    }

    void OnKill(const TraitDefinition& trait) override
    {
        bonus_ = (std::min)(trait.limit, bonus_ + trait.value);
        bonusMax_ = (std::max)(bonusMax_, bonus_);
        left_ = trait.seconds;
    }

    void Update(HeroHost& host, const TraitDefinition& trait, float dt) override
    {
        left_ = (std::max)(0.0f, left_ - dt);
        if (left_ <= 0.0f) {
            bonus_ = (std::max)(0.0f, bonus_ - trait.limit * kFallPerSecond * dt);
        }
        // 通った所を、残像の線のために控える。
        const myEngine::Vector3 self = host.HostWorld().resources.player_->GetWorldPosition();
        if (dt > 0.0f) {
            for (size_t i = trail_.size() - 1; i > 0; --i) {
                trail_[i] = trail_[i - 1];
            }
            trail_[0] = self;
            filled_ = (std::min)(filled_ + 1, trail_.size());
        }
    }

    float MoveScale(const TraitDefinition&) const override
    {
        return 1.0f + bonus_;
    }

    // 速くなっているほど長く濃い線を、左右の履帯の後ろに引く。
    void Draw(const HeroHost& host, const TraitDefinition& trait, const HeroPartDraw& draw) const override
    {
        const float strength = trait.limit > 0.0f ? bonus_ / trait.limit : 0.0f;
        const size_t count = (std::min)(filled_, static_cast<size_t>(static_cast<float>(trail_.size()) * strength));
        const myEngine::Vector4 color = host.HeroColor();
        constexpr size_t kStep = 4;
        constexpr float kSide = 0.78f;
        for (size_t i = kStep; i < count; i += kStep) {
            const myEngine::Vector3 from = trail_[i - kStep], to = trail_[i];
            const float length = Planar(from, to);
            if (length < 0.05f || length > 2.0f) {
                continue;
            }
            const myEngine::Vector3 side{-(to.y - from.y) / length * kSide, (to.x - from.x) / length * kSide, HeroPartDraw::kFloorOffset};
            const float fade = 0.5f * (1.0f - static_cast<float>(i) / static_cast<float>(count));
            for (const float sign : {-1.0f, 1.0f}) {
                const myEngine::Vector3 shift{side.x * sign, side.y * sign, side.z};
                tubefx::Line(draw.renderer, draw.look, from + shift, to + shift, 0.035f, {color.x, color.y, color.z, fade}, draw.cameraForward, 0.6f);
            }
        }
    }

    void AppendRecord(std::ostream& out) const override
    {
        out << ",\"killRushMax\":" << bonusMax_;
    }

private:
    // 今の上がり分・戻り始めるまでの秒・一番上がったときの値（記録）。
    float bonus_ = 0.0f;
    float left_ = 0.0f;
    float bonusMax_ = 0.0f;
    // 通った所（新しい順）。
    std::array<myEngine::Vector3, 40> trail_{};
    size_t filled_ = 0;
};
} // namespace

std::unique_ptr<TraitBehavior> MakeKillRush()
{
    return std::make_unique<KillRushTrait>();
}

} // namespace gameplay::trait
