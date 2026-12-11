#include "game/run/session/SurvivorRunController.h"
#include "game/session/GameplaySystems.h"

// 育つ戦車の試作の BGM と効果音のつなぎ。戦闘の処理には手を入れず、毎フレームの回数の増え方（撃った数・倒した数など）から鳴らす。

namespace gameplay {

SurvivorRunController::AudioCounters SurvivorRunController::ReadAudioCounters() const
{
    const auto& player = *world_.resources.player_;
    AudioCounters counters;
    counters.shots = player.GetPrimaryAttackCount() + static_cast<uint32_t>(player.GetSpecialCombatStats().railShots);
    counters.hits = damageNumbers_.GetSpawnedCount();
    counters.kills = world_.combatFlow->GetDefeatedEnemies();
    counters.blasts = world_.resources.bulletManager_->GetShooterStats().impactBlasts;
    counters.hp = player.GetHp();
    counters.mines = spawner_.Elites().GetStats().mineExplosions;
    counters.warps = spawner_.Elites().GetStats().warps;
    counters.heals = spawner_.Elites().GetStats().heals;
    counters.cleared = state_.cleared;
    counters.bossSpawned = rival_.IsSpawned();
    counters.bossDefeated = rival_.IsDefeated();
    counters.ultimateUses = GetUltimateUses();
    counters.ultimateFills = GetUltimateFills();
    counters.ultimateShots = UltimateBehavior().GetShots();
    counters.primaryShots = PrimaryBehavior().GetShots();
    return counters;
}

void SurvivorRunController::UpdateAudio(float dt)
{
    if (world_.titleDemoController->IsTitleDemo()) {
        return;
    }
    const AudioCounters now = ReadAudioCounters();
    const AudioCounters& before = audioCounters_;
    if (audioCountersReady_) {
        if (now.shots > before.shots) {
            const survivor::WeaponDefinition* weapon = ActiveWeapon();
            if (!weapon || !audio_.Play("fire_" + weapon->key)) {
                audio_.Play("fire");
            }
        }
        // 主武器の技の音（斬撃など、弾を撃たない物。fire_crescentSlash など。無ければ鳴らさない）。
        if (now.primaryShots > before.primaryShots) {
            audio_.Play(std::string("fire_") + survivor::AbilityKindKey(Hero().primaryAbility.kind));
        }
        if (now.hits > before.hits) {
            audio_.Play("hit");
        }
        if (now.kills > before.kills) {
            audio_.Play("kill");
        }
        if (now.blasts > before.blasts) {
            audio_.Play("explosion");
        }
        if (now.hp < before.hp) {
            audio_.Play("player_hurt");
        }
        // Q：技の種類ごとの音（ability_barrage など）が無ければ、共通の ability を鳴らす。
        if (now.ultimateUses > before.ultimateUses && !audio_.Play(std::string("ability_") + survivor::AbilityKindKey(Ultimate().kind))) {
            audio_.Play("ability");
        }
        // 必殺技の発射（技の種類ごとの音 fire_barrage など。無ければふつうの発射の音）。
        if (now.ultimateShots > before.ultimateShots && !audio_.Play(std::string("fire_") + survivor::AbilityKindKey(Ultimate().kind))) {
            audio_.Play("fire");
        }
        if (now.ultimateFills > before.ultimateFills) {
            audio_.Play("ultimate_ready");
        }
        if (now.mines > before.mines) {
            audio_.Play("mine_explode");
        }
        if (now.warps > before.warps) {
            audio_.Play("warp");
        }
        if (now.heals > before.heals) {
            audio_.Play("heal");
        }
        if (now.cleared && !before.cleared) {
            audio_.Play("stage_clear");
        }
        if (now.bossSpawned && !before.bossSpawned) {
            audio_.Play("boss_appear");
        }
        if (now.bossDefeated && !before.bossDefeated) {
            audio_.Play("boss_defeat");
        }
    }
    audioCounters_ = now;
    audioCountersReady_ = true;

    // 曲：拠点・休憩部屋・ステージ1・ステージ2・ボスステージ。持ち物の画面と調整パネルを開いている間は下げる。
    std::string track;
    if (baseScreenOpen_) {
        track = "base";
    } else if (restRoomOpen_ || IsResultVisible()) {
        track = "rest";
    } else {
        track = IsBossStage(config_, state_) ? "boss" : state_.stage == 0 ? "stage1" : "stage2";
    }
    audio_.SetMusic(track);
    audio_.Update(dt, inventoryOpen_ || ((tuningOpen_ || heroTableOpen_) && tuningPause_));
}

} // namespace gameplay
