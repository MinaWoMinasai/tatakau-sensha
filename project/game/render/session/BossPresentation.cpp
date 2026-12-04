#include "game/render/session/BossPresentation.h"
#include "FixedTimestep.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include "game/session/GameplaySystems.h"
#include "Enemy.h"
#include "RuntimeProfiler.h"
#include <cmath>

namespace gameplay {
void BossPresentation::UpdateNeonBossVisual(float deltaTime)
{
    if (!world_.resources.neonBossVisual_ || !world_.resources.enemy_) {
        return;
    }
    myEngine::RuntimeProfiler::CpuScope scope("Neon Boss Update");
    NeonBossVisualInput input;
    input.position = world_.resources.enemy_->GetWorldPosition();
    const auto aim = world_.resources.enemy_->GetAimDirection();
    input.aimAngleRadians = std::atan2(aim.y, aim.x);
    input.radius = world_.resources.enemy_->GetRadius();
    input.hp = world_.resources.enemy_->GetHp();
    input.maxHp = world_.resources.enemy_->GetMaxHp();
    input.alive = !world_.resources.enemy_->IsDead() && input.hp > 0;
    input.encounterActive = world_.gameplayQueries->IsRunRivalActive() && world_.resources.enemy_->IsRunEncounterEnabled() &&
                            !world_.gameplayQueries->IsTutorialCombatSuppressed();
    input.damageFeedback = world_.resources.enemy_->GetDamageFeedbackRatio();
    input.depthEncounter = world_.resources.enemy_->IsNeonDepthEncounterEnabled();
    input.depth = world_.resources.enemy_->GetNeonDepthSnapshot();
    const auto rival = world_.resources.enemy_->GetRivalCombatStatus();
    BossVisualBridgeInput bridgeInput;
    bridgeInput.encounterGeneration = world_.resources.enemy_->GetEncounterGeneration();
    bridgeInput.shotsFired = world_.resources.enemy_->GetShotsFired();
    bridgeInput.position = {input.position.x, input.position.y, input.position.z};
    bridgeInput.hp = input.hp;
    bridgeInput.maxHp = input.maxHp;
    bridgeInput.rivalEnabled = rival.enabled;
    bridgeInput.rivalPhaseTwo = rival.phase2;
    bridgeInput.rivalPhase = rival.phase;
    bridgeInput.prototypeEnabled = world_.resources.enemy_->IsPrototypeCombatEnabled();
    bridgeInput.prototypePhase = world_.resources.enemy_->GetPrototypeCombatPhase();
    const auto decision = world_.resources.bossVisualBridge_.Update(bridgeInput, deltaTime);
    // Resetはこの戦闘の最初の表示Updateより前のまま。橋渡し役は
    // 観測できる値を対応付けて演出の履歴を持つだけで、戦闘は扱わない。
    if (decision.resetEncounter) {
        world_.resources.neonBossVisual_->ResetEncounter();
    }
    input.phaseTwo = decision.phaseTwo;
    input.action = decision.action;
    world_.resources.neonBossVisual_->SetEnabled(world_.resources.neonBossVisualEnabled_);
    {
        myEngine::RuntimeProfiler::CpuScope modelScope("Neon Depth Model Update");
        world_.resources.neonBossVisual_->Update(input, deltaTime);
    }
    world_.depthEncounter->UpdateNeonDepthEffects();
}

bool BossPresentation::UseNeonBossVisual() const
{
    if (world_.resources.enemy_ && world_.resources.enemy_->IsNeonDepthEncounterEnabled()) {
        return true; // 床のコアがゲームプレイを担当する。旧来の装飾用の戦車は使わない。
    }
    return world_.resources.neonBossVisualEnabled_ && world_.resources.neonBossVisual_ && world_.gameplayQueries->IsRunRivalActive() &&
           (world_.resources.neonBossVisual_->HasResources() || world_.resources.neonBossVisual_->IsFinished());
}

bool BossPresentation::UsesBossTank() const
{
    return world_.presentation.runNeonLook_.bossTank;
}

void BossPresentation::DrawNeonBossVisual()
{
    if (!UseNeonBossVisual() || world_.gameplayQueries->IsTutorialCombatSuppressed()) {
        return;
    }
    if (world_.resources.neonBossVisual_) {
        world_.resources.neonBossVisual_->Draw();
    }
}
} // namespace gameplay
