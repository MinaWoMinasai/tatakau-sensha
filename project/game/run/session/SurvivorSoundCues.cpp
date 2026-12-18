#include "game/run/session/SurvivorSoundCues.h"
#include "game/run/session/SurvivorAudio.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorPickups.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunHud.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

namespace gameplay {

namespace {
// 続けて拾ったとみなす間（秒）と、高くしていく段の数（半音ずつ。上がりきったら、そのまま）。
constexpr float kPickupChainSeconds = 0.4f;
constexpr int kPickupChainSteps = 12;
constexpr float kSemitonesPerOctave = 12.0f;
} // namespace

SurvivorSoundCues::Counters SurvivorSoundCues::Read() const
{
    const auto& player = *world_.resources.player_;
    const auto& elites = spawner_.Elites().GetStats();
    const auto count = [](auto value) {
        return static_cast<uint64_t>(value);
    };
    Counters counters;
    counters.shots = count(player.GetWeapons().GetPrimaryAttackCount()) + count(player.GetWeapons().GetSpecialCombatStats().railShots);
    counters.primaryShots = count(hero_.PrimaryBehavior().GetShots());
    counters.hits = count(hud_.DamageNumbers().GetSpawnedCount());
    counters.kills = count(world_.combatFlow->GetDefeatedEnemies());
    counters.blasts = count(world_.resources.bulletManager_->GetShooterStats().impactBlasts);
    counters.hp = player.GetHp();
    counters.mines = count(elites.mineExplosions);
    counters.warps = count(elites.warps);
    counters.heals = count(elites.heals);
    counters.cleared = count(state_.cleared);
    counters.bossSpawned = count(rival_.IsSpawned());
    counters.bossDefeated = count(rival_.IsDefeated());
    counters.ultimateUses = count(hero_.GetUltimateUses());
    counters.ultimateFills = count(hero_.GetUltimateFills());
    counters.ultimateShots = count(hero_.UltimateBehavior().GetShots());
    counters.pickups = pickups_.GetPickedCount();
    counters.merges = pickups_.GetTierUps();
    return counters;
}

void SurvivorSoundCues::PlayOr(const std::string& cue, const char* fallback)
{
    if (!audio_.Play(cue)) {
        audio_.Play(fallback);
    }
}

void SurvivorSoundCues::PlayShots(const Counters& now)
{
    const std::string ultimate = survivor::AbilityKindKey(hero_.Ultimate().kind);
    if (now.shots > before_.shots) {
        const survivor::WeaponDefinition* weapon = hero_.ActiveWeapon();
        PlayOr(weapon ? "fire_" + weapon->key : std::string("fire"), "fire");
    }
    // 主武器の技の音（斬撃など、弾を撃たない物。fire_crescentSlash など。無ければ鳴らさない）。
    if (now.primaryShots > before_.primaryShots) {
        audio_.Play(std::string("fire_") + survivor::AbilityKindKey(hero_.Hero().primaryAbility.kind));
    }
    // Q：使ったときと撃ったときの、技の種類ごとの音（ability_barrage・fire_barrage など）。無ければ共通の音。
    if (now.ultimateUses > before_.ultimateUses) {
        PlayOr("ability_" + ultimate, "ability");
    }
    if (now.ultimateShots > before_.ultimateShots) {
        PlayOr("fire_" + ultimate, "fire");
    }
}

void SurvivorSoundCues::PlayPickups(const Counters& now, float dt)
{
    sincePickup_ += dt;
    if (now.pickups > before_.pickups) {
        pickupChain_ = sincePickup_ < kPickupChainSeconds ? (std::min)(pickupChain_ + 1, kPickupChainSteps) : 0;
        sincePickup_ = 0.0f;
        audio_.Play("pickup", std::exp2(static_cast<float>(pickupChain_) / kSemitonesPerOctave));
    }
    if (now.merges > before_.merges) {
        audio_.Play("merge");
    }
}

void SurvivorSoundCues::Update(float dt)
{
    const Counters now = Read();
    if (ready_) {
        PlayShots(now);
        PlayPickups(now, dt);
        if (now.hp < before_.hp) {
            audio_.Play("player_hurt");
        }

        // 回数と、増えたときに鳴らす音。
        struct Cue {
            uint64_t Counters::* count;
            const char* name;
        };

        static constexpr std::array<Cue, 10> kCues{{{&Counters::hits, "hit"},
                                                    {&Counters::kills, "kill"},
                                                    {&Counters::blasts, "explosion"},
                                                    {&Counters::ultimateFills, "ultimate_ready"},
                                                    {&Counters::mines, "mine_explode"},
                                                    {&Counters::warps, "warp"},
                                                    {&Counters::heals, "heal"},
                                                    {&Counters::cleared, "stage_clear"},
                                                    {&Counters::bossSpawned, "boss_appear"},
                                                    {&Counters::bossDefeated, "boss_defeat"}}};
        for (const Cue& cue : kCues) {
            if (now.*cue.count > before_.*cue.count) {
                audio_.Play(cue.name);
            }
        }
    }
    before_ = now;
    ready_ = true;
}

} // namespace gameplay
