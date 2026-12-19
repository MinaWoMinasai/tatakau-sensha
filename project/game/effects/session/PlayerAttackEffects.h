#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief PlayerAttackEffectsの処理を担当し、同じプレイの共有状態を借用する。
class PlayerAttackEffects {
public:
    explicit PlayerAttackEffects(GameWorld& world) : world_(world) {}

    /// @brief 自機のネオンの残像を更新する。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void UpdatePlayerNeonAfterimages(float deltaTime);

    /// @brief 発射イベントから地雷の位置・威力・待機時間・寿命を登録する。
    void SpawnPlayerMine(const Player::MineDropEvent& event);

    /// @brief 地雷の待機時間・寿命を進め、寿命切れまたは待機後の近接で起爆し、終了した爆発表示を消去する。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void UpdatePlayerMines(float deltaTime);

    /// @brief 添字の地雷の範囲ダメージを適用し、爆発表示を登録して地雷を削除する。
    /// @param index 現在の地雷配列の添字。範囲外なら何もしない。
    void DetonatePlayerMine(size_t index);

    /// @brief 自機の地雷を描画待ちに積む。
    void QueuePlayerMines(const myEngine::Vector3& cameraRight, const myEngine::Vector3& cameraUp, const myEngine::Vector3& cameraForward);

    /// @brief 強化/特殊戦闘のイベントを消費して演出へ写し、既存演出の経過時間と特殊弾の表示情報を更新する。
    /// @note 攻撃結果は適用済み。表示上限でもイベントは消費し、ダメージを再適用しない。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void UpdateSpecialCombatPresentation(float deltaTime);

    /// @brief 特殊戦闘の演出を描画待ちに積む。
    void QueueSpecialCombatPresentation();

    /// @brief 自機の残像。
    const std::vector<PlayerNeonAfterimage>& GetAfterimages() const
    {
        return playerNeonAfterimages_;
    }

    /// @brief 自機の地雷。
    const std::vector<PlayerMine>& GetMines() const
    {
        return playerMines_;
    }

    /// @brief 自機の地雷の爆発。
    const std::vector<PlayerMineExplosion>& GetMineExplosions() const
    {
        return playerMineExplosions_;
    }

private:
    GameWorld& world_;
    float playerAfterimageSpawnTimer_ = 0.0f;
    std::vector<PlayerNeonAfterimage> playerNeonAfterimages_;
    std::vector<PlayerMine> playerMines_;
    std::vector<PlayerMineExplosion> playerMineExplosions_;
    std::vector<SpecialCombatFlash> specialCombatFlashes_;
    std::vector<BuildCombatFlash> buildCombatFlashes_;
    std::vector<SpecialProjectileVisual> specialProjectileVisuals_;
};
} // namespace gameplay
