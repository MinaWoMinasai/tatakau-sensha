#pragma once
#include "game/run/session/SurvivorItemPages.h"
#include "game/run/session/SurvivorOffer.h"
#include "game/run/session/SurvivorUpgradeCards.h"
#include "game/run/session/SurvivorUpgradeScreen.h"
#include <random>
#include <string>
#include <vector>

namespace myEngine {
class NeonGridRenderer;
}

namespace gameplay {
struct SurvivorRunState;

/// @brief レベルアップ：上がった瞬間の演出（光の輪と少しのスロー）のあと画面を開き、並んだ3枚から強化を1つ選ぶ。
/// @note 札の引き方と効き目は SurvivorHeroBuild・SurvivorHero。画面は設定の hud.levelUpScreen で、新しい形か、ショップと同じ形かを選ぶ。
class SurvivorLevelUp final : private SurvivorItemPage {
public:
    SurvivorLevelUp(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state, SurvivorHero& hero,
                    SurvivorAudio& audio, SurvivorUpgradeScreen& screen, SurvivorItemPages& pages, std::mt19937& random)
        : world_(world), config_(config), state_(state), hero_(hero), audio_(audio), screen_(screen), pages_(pages), random_(random),
          cards_(config, hero)
    {
    }

    /// @brief 強化を選べる回数を count 増やし、開いていなければ開く。
    void Add(int count);
    /// @brief 選べる回数が残っていれば、演出なしで開く（次の波の始め）。
    void OpenIfPending();
    /// @brief 閉じて、開く前の演出もやめる（波の終わり）。選べる回数は残る。
    void Interrupt();

    /// @brief 演出の時間を進め、待ち終わったら画面を開く。dt は止めたり遅くしたりしない時間。paused の間は待つ。
    void UpdateMoment(float dt, bool paused);
    /// @brief 開いている画面を進め、決まったら選ぶ。
    void Update(float dt);
    /// @brief 並んでいる index 番目を選ぶ。まだ選べる回数が残っていれば引き直し、無ければ閉じる。
    void Choose(size_t index);
    void QueueBurst(myEngine::NeonGridRenderer& renderer) const;

    bool IsOpen() const
    {
        return open_;
    }

    /// @brief 上がった瞬間の演出の途中か（少しゆっくりにする）。
    bool IsWaiting() const
    {
        return delay_ > 0.0f;
    }

    /// @brief 上がった瞬間の演出と、札が自機へ吸い込まれる演出を使うか。
    bool UsesEffect() const
    {
        return config_.hud.levelUpScreen && config_.hud.levelUpEffect;
    }

    int GetPending() const
    {
        return pending_;
    }

    const std::vector<SurvivorOffer>& GetOffers() const
    {
        return offers_;
    }

    /// @brief 選んだ物の記録（レベル:名前）。
    const std::vector<std::string>& GetLog() const
    {
        return log_;
    }

    /// @brief 広がる輪の、出てからの秒（出ていなければ負）。
    float GetBurstAge() const
    {
        return burstAge_;
    }

    /// @brief 輪を出した回数と、押し返した敵の数（記録）。
    int GetBursts() const
    {
        return bursts_;
    }

    int GetPushed() const
    {
        return pushed_;
    }

private:
    SurvivorItemScreen::View BuildView() const override;
    void HandleEvent(const SurvivorItemScreen::Event& event, const SurvivorItemScreen::Item* source) override;
    bool HandleKeys(myEngine::Input& input) override;

    /// @brief 演出を使うなら、輪を広げて少しゆっくりにしてから開く。
    void Request();
    /// @brief 3枚を引いて開く（並べる物が無ければ開かない）。
    void Open();
    void Close();
    SurvivorLevelUpScreen::View BuildScreenView() const;
    /// @brief まわりの敵を押し返す（傷は付けない）。
    void PushEnemies();

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    SurvivorHero& hero_;
    SurvivorAudio& audio_;
    SurvivorUpgradeScreen& screen_;
    SurvivorItemPages& pages_;
    std::mt19937& random_;
    SurvivorUpgradeCards cards_;
    bool open_ = false;
    int pending_ = 0;
    std::vector<SurvivorOffer> offers_;
    std::vector<std::string> log_;
    // 画面が開くまでの残りの秒（0以下なら待っていない）と、広がる輪。
    float delay_ = 0.0f;
    float burstAge_ = -1.0f;
    myEngine::Vector3 burstAt_{};
    int bursts_ = 0;
    int pushed_ = 0;
};
} // namespace gameplay
