#pragma once
#include "InitializationTask.h"
#include "TextLabel.h"
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"
#include "game/ui/session/SurvivorCompactHud.h"
#include "game/ui/session/SurvivorDamageNumbers.h"
#include "game/ui/session/SurvivorPlayerNumbers.h"
#include <memory>
#include <string>

namespace gameplay {
class SurvivorHero;
class SurvivorRival;
class SurvivorTutorial;
struct SurvivorRunState;

/// @brief 戦っている間の画面の表示：与えたダメージの数字・自機の上の数字・HP や経験値の管・時間。
/// @note 文字を減らした形（設定の hud.compact）と、左上と左下に文字を並べる形がある。
class SurvivorRunHud {
public:
    SurvivorRunHud(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state, const SurvivorHero& hero,
                   const SurvivorRival& rival, const SurvivorTutorial& tutorial)
        : world_(world), config_(config), state_(state), hero_(hero), rival_(rival), tutorial_(tutorial)
    {
    }

    /// @brief 左上・左下の文字を作る。
    void CreateLabels();
    /// @brief 数字と管の入れ物を、小分けに作る。
    myEngine::InitializationTask BuildInitialization();
    /// @brief 設定のダメージの数字の見た目を渡す（始めと、調整パネルで変えたとき）。
    void ApplyConfig();

    /// @brief 数字と管を進める。dt は止めたり遅くしたりしない時間。
    void Update(float dt);
    /// @brief 左上と左下の文字を、間をあけて書き直す。dt は実時間。
    void UpdateLabels(float dt);
    /// @brief 今すぐ書き直す。
    void RefreshLabels();
    /// @brief 与えたダメージの数字と、HP・時間などを描く。
    void DrawStatus();
    /// @brief 自機の上の数字を描く（説明の絵より上）。
    void DrawPlayerNumbers();

    /// @brief ダメージの数字を消す（波の終わり）。
    void ClearDamageNumbers()
    {
        damageNumbers_.Clear();
    }

    /// @brief 回復の数字を出す。数字を使わない設定では、文字 text を出す。
    void ShowHeal(int amount, const std::string& text);
    /// @brief 予備の動力で立ち直った数字を出す。数字を使わない設定なら、出さずに偽。
    bool ShowRevived();

    SurvivorDamageNumbers& DamageNumbers()
    {
        return damageNumbers_;
    }

    const SurvivorDamageNumbers& DamageNumbers() const
    {
        return damageNumbers_;
    }

    const SurvivorPlayerNumbers& PlayerNumbers() const
    {
        return playerNumbers_;
    }

private:
    void UpdateCompactHud(float dt);
    void UpdatePlayerNumbers(float dt);
    std::string StageText() const;

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    const SurvivorHero& hero_;
    const SurvivorRival& rival_;
    const SurvivorTutorial& tutorial_;
    SurvivorDamageNumbers damageNumbers_;
    SurvivorCompactHud compactHud_;
    SurvivorPlayerNumbers playerNumbers_;
    /// @brief 前の更新までに減った HP の合計（増えた分を数字で出す）。
    uint64_t lastHpLost_ = 0;

    // 文字を並べる形：ステージと時間・レベルポイント・Q の状態。
    std::unique_ptr<myEngine::TextLabel> stageText_;
    std::unique_ptr<myEngine::TextLabel> pointText_;
    std::unique_ptr<myEngine::TextLabel> ultimateText_;
    // 次に書き直すまでの秒。ポイントは欠片ごとに細かく変わるので、間を長くあける（文字が変わるたびに、文字の画像が増えて解放されないため）。
    float labelWait_ = 0.0f;
    float pointWait_ = 0.0f;
    int pointsShown_ = -1;
};
} // namespace gameplay
