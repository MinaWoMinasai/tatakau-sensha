#include "game/run/autotest/SurvivorAbilityDemo.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"
#include <array>
#include <cmath>

namespace gameplay {

namespace {
/// @brief 撮る場面：主武器（塗り2通り）、主武器の覚醒、必殺技（塗り2通り）。
struct Scene {
    const char* name;
    bool ultimate;
    bool awaken;
    survivor::SlashFill fill;
};

constexpr std::array<Scene, 5> kScenes{{{"primary_dark", false, false, survivor::SlashFill::Dark},
                                        {"primary_glow", false, false, survivor::SlashFill::Glow},
                                        {"primary_max", false, true, survivor::SlashFill::Dark},
                                        {"ultimate_dark", true, false, survivor::SlashFill::Dark},
                                        {"ultimate_glow", true, false, survivor::SlashFill::Glow}}};
// 1つの場面で撮る、技が出てからの秒（1回の技で1枚ずつ撮る）。
constexpr std::array<float, 5> kMoments{0.03f, 0.06f, 0.09f, 0.13f, 0.3f};
constexpr float kStartSeconds = 3.0f;
constexpr float kSettleSeconds = 0.4f;
// 右上に重なった塊の数と、まわりを囲む敵の数。
constexpr int kPileCount = 14;
constexpr int kRingCount = 12;
constexpr int kTargetHp = 100000;
} // namespace

bool SurvivorAbilityDemo::IsRequested()
{
    return GetEnvironmentVariableA("MYENGINE_SURVIVOR_ABILITYDEMO", nullptr, 0) > 0;
}

void SurvivorAbilityDemo::PlaceEnemies()
{
    auto& resources = run_.world.resources;
    const myEngine::Vector3 self = resources.player_->GetWorldPosition();
    resources.enemyManager_->ClearRunActors();
    resources.bulletManager_->ClearAll();
    for (int i = 0; i < kPileCount + kRingCount; ++i) {
        const bool pile = i < kPileCount;
        const float angle = pile ? 0.42f + 0.05f * static_cast<float>(i % 7 - 3) : static_cast<float>(i - kPileCount) * 0.5236f;
        const float distance = pile ? 3.6f + 0.5f * static_cast<float>(i / 4) : 5.0f;
        const myEngine::Vector3 at = self + myEngine::Vector3{std::cos(angle) * distance, std::sin(angle) * distance, 0.0f};
        if (run_.spawner.SpawnShape(survivorrun::kShapePrefabs[static_cast<size_t>(i % 3)], at, false)) {
            ExpEnemy* enemy = resources.enemyManager_->GetEnemyPtrs().back();
            enemy->GetChase().Set(0.0f, 0.0f);
            enemy->SetHp(kTargetHp);
        }
    }
}

void SurvivorAbilityDemo::Prepare()
{
    const Scene& scene = kScenes[scene_];
    PlaceEnemies();
    SurvivorHeroBuild& build = run_.hero.Build();
    for (int target = 0; target < static_cast<int>(survivor::kUpgradeTargets); ++target) {
        build.SetUpgradeTier(target, 0);
    }
    if (scene.awaken) {
        build.SetUpgradeTier(0, survivor::MaxUpgradeTier(run_.hero.Hero(), 0));
    }
    run_.hero.Rebuild(false);
    run_.hero.SetHeroSlashFill(scene.fill);
    waiting_ = false;
    startedAt_ = -1.0f;
    readyAt_ = run_.state.elapsed + kSettleSeconds;
}

bool SurvivorAbilityDemo::Update()
{
    const float now = run_.state.elapsed;
    if (now < kStartSeconds || run_.isPaused() || scene_ >= kScenes.size()) {
        return false;
    }
    const Scene& scene = kScenes[scene_];
    auto& player = *run_.world.resources.player_;
    player.GetControls().SetDemoInput(true, {0.0f, 0.0f}, player.GetWorldPosition() + myEngine::Vector3{9.0f, 4.0f, 0.0f}, false, false);
    if (waiting_) {
        // 写真を書き終えてから、敵を並べ直して次の技を待つ。
        if (shots_.CanTake()) {
            Prepare();
        }
        return true;
    }
    const ability::AbilityBehavior& behavior = scene.ultimate ? run_.hero.UltimateBehavior() : run_.hero.PrimaryBehavior();
    if (startedAt_ < 0.0f) {
        if (scene.ultimate && now >= readyAt_ && !run_.hero.UltimateActive()) {
            run_.hero.SetUltimateRatio(1.0f);
            shotCount_ = behavior.GetShots();
            run_.options.ultimatePress = true;
        }
        if (now < readyAt_) {
            shotCount_ = behavior.GetShots();
        } else if (behavior.GetShots() > shotCount_) {
            startedAt_ = now;
        }
        return true;
    }
    if (now - startedAt_ >= kMoments[moment_]) {
        shots_.Take("ability_" + run_.hero.Hero().key + "_" + scene.name + "_" + std::to_string(moment_));
        waiting_ = true;
        if (++moment_ >= kMoments.size()) {
            moment_ = 0;
            ++scene_;
        }
    }
    return true;
}

} // namespace gameplay
