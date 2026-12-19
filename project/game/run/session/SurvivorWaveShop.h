#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/SurvivorItemPages.h"
#include "game/run/session/SurvivorOffer.h"
#include <functional>
#include <random>
#include <string>
#include <vector>

namespace gameplay {
class SurvivorHero;
struct SurvivorRunState;

/// @brief 波の間のショップ：ランダムに並ぶ技の強化とパーク・修理・引き直しを、レベルポイントで買う。開いている間は止まる。
class SurvivorWaveShop final : private SurvivorItemPage {
public:
    /// @brief 進行の側にしてもらうこと。
    struct Events {
        /// @brief 出撃を終えて結果へ行く。
        std::function<void()> leave;
        /// @brief 次の波へ進む。
        std::function<void()> next;
    };

    /// @brief 使った数の記録。
    struct Stats {
        /// @brief 買った物（波:名前:値段）と、買い物に使ったポイント・引き直した回数。
        std::vector<std::string> log;
        int spent = 0;
        int rerolls = 0;
        /// @brief 修理した回数と、使ったポイント。
        int repairs = 0;
        int repairSpent = 0;
    };

    SurvivorWaveShop(GameWorld& world, const survivor::SpawnConfig& config, SurvivorRunState& state, SurvivorHero& hero,
                     SurvivorItemPages& pages, std::mt19937& random, Events events)
        : world_(world), config_(config), state_(state), hero_(hero), pages_(pages), random_(random), events_(std::move(events))
    {
    }

    /// @brief 並ぶ物と引き直しの値段を新しくして開く。
    void Open();

    void Close()
    {
        pages_.Close(*this);
    }

    bool IsOpen() const
    {
        return pages_.IsOpen(*this);
    }

    const std::vector<SurvivorOffer>& GetOffers() const
    {
        return offers_;
    }

    int PriceOf(const SurvivorOffer& offer) const;
    int RerollPrice() const;

    const Stats& GetStats() const
    {
        return stats_;
    }

private:
    /// @brief ボタンの番号。
    enum class Command {
        Leave,
        Next,
        Repair,
        Reroll
    };
    SurvivorItemScreen::View BuildView() const override;
    void HandleEvent(const SurvivorItemScreen::Event& event, const SurvivorItemScreen::Item* source) override;

    /// @brief 並ぶ物を引き直す。
    void Roll();
    /// @brief 並んでいる index 番目を買う。ポイントが足りなければ何もしない。
    void Buy(size_t index);
    void Reroll();
    /// @brief 傷を全部と HP を治す。
    void Repair();
    /// @brief 修理できるか（傷か HP が減っていて、ポイントが足りる）。
    bool CanRepair() const;

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    SurvivorRunState& state_;
    SurvivorHero& hero_;
    SurvivorItemPages& pages_;
    std::mt19937& random_;
    Events events_;
    std::vector<SurvivorOffer> offers_;
    /// @brief この波で引き直した回数（値段が上がる）。
    int rerolls_ = 0;
    Stats stats_;
};
} // namespace gameplay
