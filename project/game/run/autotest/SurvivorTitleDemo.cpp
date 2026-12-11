#include "game/run/autotest/SurvivorTitleDemo.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"
#include <utility>

namespace gameplay {

void SurvivorTitleDemo::ApplyConfig()
{
    const auto& demo = config_.titleDemo;
    config_.growth.enabled = true;
    config_.growth.points = {{0.0f, demo.interval, demo.count, demo.maxAlive}};
    // 大きな四角は硬くて倒しきれずに溜まるので、見本では出さない。
    config_.heavySquare.count = 0;
    for (survivor::HeroDefinition& hero : config_.heroes.heroes) {
        hero.ultimateCharge = demo.ultimateCharge;
    }
}

void SurvivorTitleDemo::Update(float dt)
{
    // 出来事（壁・包囲など）・群れ・敵戦車は出さない。
    const auto& demo = config_.titleDemo;
    if (state_.elapsed < demo.from || state_.elapsed > demo.to) {
        state_.elapsed = demo.from;
    }
    spawner_.DelaySpecials(demo.to * 100.0f);
    bot_.Drive(dt);
    if (std::exchange(options_.ultimatePress, false)) {
        hero_.UseUltimate();
    }
    hero_.SetPrimaryHeld(true);
    world_.resources.player_->GetVitality().SetDebugNoDamage(true);
}

} // namespace gameplay
