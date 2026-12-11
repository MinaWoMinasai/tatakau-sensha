#include "game/run/session/SurvivorRunController.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include <cmath>

// 自動確認：出撃している機体の技を、一瞬ずつ写真に撮る（計画書 p16。MYENGINE_SURVIVOR_ABILITYDEMO=1）。
// どの機体でも同じ手順なので、機体や技を足したときの見た目の確認にそのまま使える。

namespace gameplay {

using namespace survivorrun;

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
// 1つの場面で撮る枚数と、技が出てからの秒（1回の技で1枚ずつ撮る）。
constexpr std::array<float, 5> kMoments{0.03f, 0.06f, 0.09f, 0.13f, 0.3f};
} // namespace

bool SurvivorRunController::UpdateAbilityDemo()
{
    if (state_.elapsed < 3.0f || IsPaused()) {
        return false;
    }
    auto& demo = test_.abilityDemo;
    if (demo.scene >= kScenes.size()) {
        return false;
    }
    const Scene& scene = kScenes[demo.scene];
    auto& player = *world_.resources.player_;
    const myEngine::Vector3 self = player.GetWorldPosition();
    player.SetDemoInput(true, {0.0f, 0.0f}, self + myEngine::Vector3{9.0f, 4.0f, 0.0f}, false, false);
    const ability::AbilityBehavior& behavior = scene.ultimate ? UltimateBehavior() : PrimaryBehavior();
    if (demo.waiting) {
        // 写真を書き終えてから、敵を並べ直して次の技を待つ。
        if (!world_.runCapture->IsIdle()) {
            return true;
        }
        world_.resources.enemyManager_->ClearRunActors();
        world_.resources.bulletManager_->ClearAll();
        // 右上に重なった塊と、まわりを囲む敵。
        for (int i = 0; i < 26; ++i) {
            const bool pile = i < 14;
            const float angle = pile ? 0.42f + 0.05f * static_cast<float>(i % 7 - 3) : static_cast<float>(i - 14) * 0.5236f;
            const float distance = pile ? 3.6f + 0.5f * static_cast<float>(i / 4) : 5.0f;
            if (spawner_.SpawnShape(i % 3 == 0 ? "Square" : i % 3 == 1 ? "Triangle" : "Pentagon",
                           self + myEngine::Vector3{std::cos(angle) * distance, std::sin(angle) * distance, 0.0f}, false)) {
                ExpEnemy* enemy = world_.resources.enemyManager_->GetEnemyPtrs().back();
                enemy->SetPlayerChase(0.0f, 0.0f);
                enemy->SetHp(100000);
            }
        }
        SetHeroSlashFill(scene.fill);
        upgradeTiers_.fill(0);
        if (scene.awaken) {
            upgradeTiers_[0] = survivor::MaxUpgradeTier(Hero(), 0);
        }
        RebuildHero(false);
        SetHeroSlashFill(scene.fill);
        demo.waiting = false;
        demo.startedAt = -1.0f;
        demo.readyAt = state_.elapsed + 0.4f;
        return true;
    }
    if (scene.ultimate && demo.startedAt < 0.0f && state_.elapsed >= demo.readyAt && !UltimateActive()) {
        SetUltimateRatio(1.0f);
        demo.shots = behavior.GetShots();
        test_.ultimatePress = true;
    }
    if (demo.startedAt < 0.0f) {
        if (state_.elapsed < demo.readyAt) {
            demo.shots = behavior.GetShots();
        } else if (behavior.GetShots() > demo.shots) {
            demo.startedAt = state_.elapsed;
        }
        return true;
    }
    if (state_.elapsed - demo.startedAt >= kMoments[demo.moment]) {
        RequestCapture("ability_" + Hero().key + "_" + scene.name + "_" + std::to_string(demo.moment));
        demo.waiting = true;
        if (++demo.moment >= kMoments.size()) {
            demo.moment = 0;
            ++demo.scene;
        }
    }
    return true;
}

} // namespace gameplay
