#pragma once
#include "game/session/GameWorld.h"
#include <string>

namespace gameplay {
class SurvivorAudio;
class SurvivorHero;
class SurvivorRival;
class SurvivorRunHud;
class SurvivorSpawner;
struct SurvivorRunState;

/// @brief 効果音のつなぎ：戦闘の処理には手を入れず、毎フレームの回数の増え方（撃った数・倒した数など）から鳴らす。
class SurvivorSoundCues {
public:
    SurvivorSoundCues(GameWorld& world, const SurvivorRunState& state, const SurvivorHero& hero, const SurvivorRival& rival,
                      const SurvivorSpawner& spawner, const SurvivorRunHud& hud, SurvivorAudio& audio)
        : world_(world), state_(state), hero_(hero), rival_(rival), spawner_(spawner), hud_(hud), audio_(audio)
    {
    }

    /// @brief 前の更新から増えた分の音を鳴らす。
    void Update();

private:
    struct Counters {
        uint64_t shots = 0;
        uint64_t primaryShots = 0;
        uint64_t hits = 0;
        uint64_t kills = 0;
        uint64_t blasts = 0;
        int hp = 0;
        uint64_t mines = 0;
        uint64_t warps = 0;
        uint64_t heals = 0;
        uint64_t cleared = 0;
        uint64_t bossSpawned = 0;
        uint64_t bossDefeated = 0;
        uint64_t ultimateUses = 0;
        uint64_t ultimateFills = 0;
        uint64_t ultimateShots = 0;
    };

    Counters Read() const;
    /// @brief cue を鳴らす。無ければ（または間をあけている間なら）代わりの fallback を鳴らす。
    void PlayOr(const std::string& cue, const char* fallback);
    void PlayShots(const Counters& now);

    GameWorld& world_;
    const SurvivorRunState& state_;
    const SurvivorHero& hero_;
    const SurvivorRival& rival_;
    const SurvivorSpawner& spawner_;
    const SurvivorRunHud& hud_;
    SurvivorAudio& audio_;
    Counters before_{};
    bool ready_ = false;
};
} // namespace gameplay
