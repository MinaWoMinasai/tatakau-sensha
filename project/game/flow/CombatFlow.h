#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief CombatFlowの処理を担当し、同じプレイの共有状態を借用する。
class CombatFlow {
public:
    explicit CombatFlow(GameWorld& world) : world_(world) {}

    /// @brief 基準時間で撃破/死亡演出の終了を判定し、結果表示とその選択入力を処理する。
    /// @param baseDeltaTime 演出と進行に使う経過秒。戦闘の減速倍率を掛けない。
    void UpdateGameFlow(float baseDeltaTime);

    /// @brief 適用済みHPの差分・行動イベント・死亡状態を読み、演出と戦闘終了状態を反映する。
    void UpdateGameplayEventEffects();

    /// @brief ボス撃破演出状態へ移り、次回の戦闘更新を止める。敵・弾はこの関数では消去しない。
    void BeginBossDefeatSequence();

    /// @brief 自機死亡を進行へ記録し、ゲームオーバー状態へ移って次回の戦闘更新を止める。
    void BeginGameOver();

    /// @brief 結果状態を開始する。
    void EnterResultState(bool stageClear);

    /// @brief リザルト画面の選択を確定し、対応する次画面へ進む。
    void ConfirmResultSelection();

    /// @brief 結果文字を更新する。
    void UpdateResultText();

    /// @brief 画面の明転・暗転のどこか。
    Phase GetPhase() const
    {
        return phase_;
    }

    /// @brief 暗転が終わり、次の場面へ移ってよいか。
    bool IsFinished() const
    {
        return finished_;
    }

    /// @brief 次の場面の名前。
    const std::string& GetNextSceneName() const
    {
        return nextSceneName_;
    }

    /// @brief 結果の画面で選んでいる項目（0：もう1回、1：タイトル）。
    int GetResultSelection() const
    {
        return resultSelection_;
    }

    /// @brief 受けたダメージの合計。
    int GetDamageTaken() const
    {
        return damageTaken_;
    }

    /// @brief 倒した敵の数。
    int GetDefeatedEnemies() const
    {
        return defeatedEnemies_;
    }

    /// @brief 戦闘の進み方（戦闘中・撃破の演出・クリア・やられた）。
    GameFlowState GetState() const
    {
        return combatFlow_.GetState();
    }

    /// @brief 結果を出してよいか（クリアした、またはやられた演出が終わった）。
    bool IsResultShown() const;

    /// @brief ボス撃破の演出の進み（0〜1）。
    float GetBossDefeatProgress() const;

    /// @brief 画面の明転を始める。
    void StartFadeIn();

    /// @brief 明転を待たずに始める（タイトルの見本）。
    void SkipFadeIn()
    {
        phase_ = Phase::kMain;
    }

    /// @brief 明転・暗転を進める。
    void UpdateFade();

    void DrawFade();

    /// @brief ダメージの見張りを、この HP から始める。
    void WatchPlayerHpFrom(int hp);

    /// @brief ボスが出た。次に倒れたら、撃破として扱う。
    void WaitForBossDefeat()
    {
        bossDefeatHandled_ = false;
    }

    /// @brief 結果の画面の選ぶ項目を決める。
    void SelectResult(int selection)
    {
        resultSelection_ = selection;
    }

    void CountEnemyDefeat()
    {
        ++defeatedEnemies_;
    }

    /// @brief 倒した敵の数を決める（説明が終わって数え直すとき・画面の確認）。
    void SetDefeatedEnemies(int count)
    {
        defeatedEnemies_ = count;
    }

private:
    GameWorld& world_;
    CombatFlowController combatFlow_;
    std::unique_ptr<Fade> fade_ = nullptr;
    Phase phase_ = Phase::kFadeIn;
    // 終了フラグ
    bool finished_ = false;
    std::string nextSceneName_ = "TITLE";
    int resultSelection_ = 0;
    int damageTaken_ = 0;
    int defeatedEnemies_ = 0;
    int previousPlayerHp_ = -1;
    bool previousDashing_ = false;
    bool bossDefeatHandled_ = false;
    bool playerDeathHandled_ = false;
};
} // namespace gameplay
