#include "game/run/session/SurvivorKillFeel.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>

namespace gameplay {
namespace {
// 一度にたくさん倒したときは、1体ごとにこの割合だけ強くする（上限は kMaxBoost 倍）。
constexpr float kBoostPerExtraKill = 0.15f;
constexpr float kMaxBoost = 2.0f;
} // namespace

void SurvivorKillFeel::Update(float dt)
{
    cooldown_ = (std::max)(0.0f, cooldown_ - dt);
    const uint64_t now = static_cast<uint64_t>((std::max)(0, world_.combatFlow->GetDefeatedEnemies()));
    const uint64_t killed = ready_ && now > before_ ? now - before_ : 0;
    before_ = now;
    ready_ = true;
    if (killed == 0 || cooldown_ > 0.0f) {
        return;
    }
    const auto& hud = config_.hud;
    cooldown_ = hud.killInterval;
    const float boost = (std::min)(kMaxBoost, 1.0f + kBoostPerExtraKill * static_cast<float>(killed - 1));
    // 被弾や撃破の演出など、もっと強いゆれの途中なら、それを短く切らないように足さない。
    if (hud.killShake > 0.0f && !world_.cameraShake.IsActive()) {
        world_.cameraShake.Start(hud.killShakeSeconds, hud.killShake * boost);
    }
    if (hud.killVibrate > 0.0f) {
        const float strength = (std::min)(1.0f, hud.killVibrate * boost);
        world_.resources.input_->Vibrate(strength * 0.5f, strength, hud.killVibrateSeconds);
    }
}

} // namespace gameplay
