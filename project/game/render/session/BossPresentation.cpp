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
    if (!neonBossVisual_ || !world_.resources.enemy_) {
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
    input.encounterActive = world_.gameplayQueries->IsRunRivalActive() && world_.resources.enemy_->IsRunEncounterEnabled();
    input.damageFeedback = world_.resources.enemy_->GetDamageFeedbackRatio();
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
    const auto decision = bossVisualBridge_.Update(bridgeInput, deltaTime);
    // Resetはこの戦闘の最初の表示Updateより前のまま。橋渡し役は
    // 観測できる値を対応付けて演出の履歴を持つだけで、戦闘は扱わない。
    if (decision.resetEncounter) {
        neonBossVisual_->ResetEncounter();
    }
    input.phaseTwo = decision.phaseTwo;
    input.action = decision.action;
    {
        myEngine::RuntimeProfiler::CpuScope modelScope("Neon Boss Model Update");
        neonBossVisual_->Update(input, deltaTime);
    }
}

bool BossPresentation::UseNeonBossVisual() const
{
    return neonBossVisual_ && world_.gameplayQueries->IsRunRivalActive() &&
           (neonBossVisual_->HasResources() || neonBossVisual_->IsFinished());
}

bool BossPresentation::UsesBossTank() const
{
    return world_.runLook->bossTank;
}

void BossPresentation::DrawNeonBossVisual()
{
    if (!UseNeonBossVisual()) {
        return;
    }
    if (neonBossVisual_) {
        neonBossVisual_->Draw();
    }
}

void BossPresentation::CreateModel()
{
    neonBossVisual_ = std::make_unique<NeonBossVisual>();
    neonBossVisual_->Initialize(world_.resources.camera.get(), world_.resources.debugCamera.get());
}

void BossPresentation::SetUpright(bool upright, float scale)
{
    if (neonBossVisual_) {
        neonBossVisual_->SetUpright(upright, scale);
    }
}

} // namespace gameplay
