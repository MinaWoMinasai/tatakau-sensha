#pragma once
#include "Player.h"

/// @brief 自機の性能・体力・部屋ごとのリセットを担当する。
class PlayerProgression {
public:
    /// @brief 戦闘主体である自機を借用する。
    explicit PlayerProgression(Player& player) : player_(player) {}

    using BalanceConfig = Player::BalanceConfig;

    /// @brief 性能調整設定を現在の状態へ適用する。
    void ApplyBalanceConfig(const BalanceConfig& config);

    /// @brief ラン補正をコピーして性能・装備へ反映する。補正の有効化・無効化に伴う状態も初期化する。
    void SetRunModifiers(const TankRunModifiers& modifiers);

    /// @brief ラン中の自機のHPを回復する。
    /// @note amountが正で生存中の場合、最大HPまで回復する。ラン補正無効なら何もしない。
    void HealRunPlayer(int amount);

    /// @brief ラン中の自機のHPを費用として消費する。
    /// @return 正のamountを支払ってHPが1以上残る場合true。ラン補正無効・死亡中・支払不可なら変更せずfalse。
    bool SpendRunHealth(int amount);

    /// @brief 部屋移動時に一時的な戦闘状態・イベントをリセットし、指定ワールド座標へ移す。
    /// @note ラン補正有効かつ生存中に行う。HP・成長は保ち、スタミナを全回復して短い無敵時間を設定する。
    /// 通常入力はマウスボタンを解放するまで攻撃を待つ。生成済みの弾はここでは消去しない。
    void ResetRunRoomState(const myEngine::Vector3& position);

    /// @brief 経験値を加算してレベル・強化ポイントを更新する。通貨方式では獲得通貨として保留する。
    /// @param amount 獲得した経験値。呼び出し側では非負の値を渡す。
    /// @note 通常方式ではレベル上限で加算を止める。通貨方式の保留上限は1000000。
    void AddExp(int amount);

    /// @brief 強化レベルを返す。
    /// @param index 強化項目の添字（0～6）。範囲外なら0。
    int GetUpgradeLevel(int index) const;

    /// @brief 現在のレベルから、次のレベルアップに必要な経験値を計算する。
    int GetNextLevelExp() const;

    /// @brief 基礎性能に、強化・ランの補正を掛けて性能を再計算する。
    /// @param healToFull HPを新しい最大値まで回復するか。
    /// @note falseでも再計算前が満タンなら新しい最大HPにする。それ以外は新しい上限内に保つ。
    void RecalculateStatsFromBase(bool healToFull);

private:
    Player& player_;
};
