#pragma once
#include "game/session/GameWorld.h"
#include <string>

namespace gameplay {
class SurvivorAudio;
class SurvivorHero;
class SurvivorPickups;
class SurvivorRival;
class SurvivorRunHud;
class SurvivorSpawner;
struct SurvivorRunState;

/// @brief 効果音のつなぎ：戦闘の処理には手を入れず、毎フレームの回数の増え方（撃った数・倒した数など）から鳴らす。
class SurvivorSoundCues {
public:
    SurvivorSoundCues(GameWorld& world, const SurvivorRunState& state, const SurvivorHero& hero, const SurvivorRival& rival,
                      const SurvivorSpawner& spawner, const SurvivorRunHud& hud, const SurvivorPickups& pickups, SurvivorAudio& audio)
        : world_(world), state_(state), hero_(hero), rival_(rival), spawner_(spawner), hud_(hud), pickups_(pickups), audio_(audio)
    {
    }

    /// @brief 前の更新から増えた分の音を鳴らす。dt は実時間（続けて拾った音を高くしていくのに使う）。
    void Update(float dt);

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
        uint64_t pickups = 0;
        uint64_t merges = 0;
    };

    Counters Read() const;
    /// @brief cue を鳴らす。無ければ（または間をあけている間なら）代わりの fallback を鳴らす。
    void PlayOr(const std::string& cue, const char* fallback);
    void PlayShots(const Counters& now);
    /// @brief 経験値を拾った音。間をあけずに続けて拾うと、半音ずつ高くしていく（連鎖の気持ちよさ）。
    void PlayPickups(const Counters& now, float dt);

    GameWorld& world_;
    const SurvivorRunState& state_;
    const SurvivorHero& hero_;
    const SurvivorRival& rival_;
    const SurvivorSpawner& spawner_;
    const SurvivorRunHud& hud_;
    const SurvivorPickups& pickups_;
    SurvivorAudio& audio_;
    /// @brief 続けて拾った数と、最後に拾ってからの秒。
    int pickupChain_ = 0;
    float sincePickup_ = 0.0f;
    Counters before_{};
    bool ready_ = false;
};
} // namespace gameplay
