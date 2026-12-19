#include "game/run/autotest/SurvivorMenuFlowReporter.h"
#include "game/debug/MenuFlow.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorInventory.h"
#include "game/run/session/SurvivorLevelUp.h"
#include "game/run/session/SurvivorPauseMenu.h"
#include "game/run/session/SurvivorResultScreen.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorTutorial.h"
#include "game/session/GameplaySystems.h"
#include <cmath>

namespace gameplay {

namespace {
// 確認用の命令の値：進めた先の秒（途中・終わりの手前）と、持ち物を増やしたときのレベル・倒した数。
constexpr float kLateSeconds = 402.0f;
constexpr float kEndSeconds = 596.0f;
constexpr int kGearLevel = 14;
constexpr int kGearKills = 1207;
constexpr uint32_t kFatalDamage = 9999;
} // namespace

void SurvivorMenuFlowReporter::Update()
{
    if (!menuflow::IsActive() || run_.world.titleDemoController->IsTitleDemo()) {
        return;
    }
    std::string shot;
    if (run_.world.runCapture->IsIdle() && menuflow::TakeShot(shot)) {
        run_.world.runCapture->RequestFile(std::string(survivorrun::kAutoTestDirectory) + "/" + shot + ".png");
    }
    RunCommands();
    ReportTarget();
    ReportScreen();
}

void SurvivorMenuFlowReporter::RunCommands()
{
    dying_ = dying_ || menuflow::TakeCommand("die");
    if (dying_) {
        run_.world.resources.player_->TakeDamage({.amount = kFatalDamage});
    }
    if (menuflow::TakeCommand("clear")) {
        run_.rival.MarkDefeated();
        run_.finishWave();
    }
    const auto skipTo = [this](float seconds) {
        run_.state.elapsed = seconds;
        run_.spawner.SkipTimeline();
    };
    if (menuflow::TakeCommand("late")) {
        skipTo(kLateSeconds);
    }
    if (menuflow::TakeCommand("end")) {
        skipTo(kEndSeconds);
    }
    if (menuflow::TakeCommand("gear")) {
        constexpr std::array<int, 3> kSubTiers{4, 3, 1}, kPerkTiers{2, 1, 3};
        for (size_t i = 0; i < kSubTiers.size(); ++i) {
            run_.hero.SetSubWeaponTier(i, kSubTiers[i]);
            run_.hero.Build().SetPerkTier(i, kPerkTiers[i]);
        }
        run_.hero.Build().SetSkillTier(static_cast<survivor::HeroSkill>(0), 2);
        run_.world.combatFlow->SetDefeatedEnemies(kGearKills);
        run_.state.level = kGearLevel;
    }
}

void SurvivorMenuFlowReporter::ReportTarget()
{
    const myEngine::Vector3 self = run_.world.resources.player_->GetWorldPosition();
    myEngine::Vector3 target = self + myEngine::Vector3{1.0f, 0.0f, 0.0f};
    if (!run_.tutorial.FindGoal(target)) {
        float best = 1.0e9f;
        for (const ExpEnemy* enemy : run_.world.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead()) {
                continue;
            }
            const myEngine::Vector3 at = enemy->GetWorldPosition();
            if (const float distance = std::hypot(at.x - self.x, at.y - self.y); distance < best) {
                best = distance;
                target = at;
            }
        }
    }
    const myEngine::Vector2 from = run_.world.gameplayHud->WorldToScreen(self), to = run_.world.gameplayHud->WorldToScreen(target);
    menuflow::SetTarget(from.x, from.y, to.x, to.y);
}

void SurvivorMenuFlowReporter::ReportScreen()
{
    const std::string device = run_.world.resources.input_->IsGamepadActive() ? "p" : "k";
    if (run_.pause.IsOpen()) {
        menuflow::SetScreen(run_.pause.ScreenName(), run_.pause.Describe(device));
    } else if (run_.levelUp.IsOpen()) {
        menuflow::SetScreen("cards", device);
    } else if (run_.inventory.IsOpen()) {
        menuflow::SetScreen("inventory", device);
    } else if (run_.world.combatFlow->IsResultShown()) {
        menuflow::SetScreen("result", std::to_string(run_.result.GetSelected()) + device);
    } else if (run_.tutorial.IsActive()) {
        menuflow::SetScreen("tutorial" + std::to_string(run_.tutorial.GetStepIndex()),
                            std::to_string(run_.tutorial.GetStepProgress()) + device);
    } else if (run_.world.combatFlow->GetState() == GameFlowState::Playing && !run_.state.cleared) {
        menuflow::SetScreen("play", device);
    } else {
        menuflow::SetScreen("dying");
    }
}

} // namespace gameplay
