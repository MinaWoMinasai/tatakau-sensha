#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/TankPose.h"
#include "game/session/GameWorld.h"
#include <optional>
#include <string>

namespace gameplay {
/// @brief 育つ戦車の見た目：設定（glow）と今の状態を、描画が読む値（presentation.runNeonLook_）と弾の描画へ渡す。
/// 混み具合（敵の多さ）と、自機と宿敵の履帯戦車の向きを持つ。
/// @note 設定は調整パネル（F2）で変わるので、控えずに毎回受け取る。
class SurvivorNeonLook {
public:
    /// @brief 自機の戦車に塗る、機体の色と形。
    struct HeroPaint {
        myEngine::Vector4 color{};
        std::string shape;
    };

    explicit SurvivorNeonLook(GameWorld& world) : world_(world) {}

    /// @brief 自機の弾を細い針で描くか（計画書 p10 の16章の M2）。
    static bool NeedleShots(const survivor::SpawnConfig& config);
    /// @brief 宿敵を履帯戦車で描くか（計画書 p12 の E1）。
    static bool BossTank(const survivor::SpawnConfig& config);

    /// @brief ネオン管の見た目（計画書 p9 の H1）を、設定と今の敵の数から書く。
    /// @param dt 混み具合をならす時間。
    /// @param panelsOpen 調整の窓を開いているか（開発用の小さな窓も出す）。
    void Update(float dt, const survivor::SpawnConfig& config, bool panelsOpen, int aliveEnemies);
    /// @brief 針の弾の見た目を、弾の描画へ渡す。
    void ApplyNeedle(const survivor::SpawnConfig& config);
    /// @brief 自機の履帯戦車の、車体の向きと履帯の流れを進める（計画書 p10 の16章の M1）。
    void UpdatePlayerTank(float dt, const survivor::SpawnConfig& config, const std::optional<HeroPaint>& paint);
    /// @brief 宿敵の車体の向きと履帯を、動いた向きから決める。
    void UpdateBossTank(float dt, const survivor::SpawnConfig& config);

    /// @brief 自機の車体の向き（ラジアン）。
    float PlayerHullAngle() const
    {
        return playerPose_.HullAngle();
    }

private:
    /// @brief 爆発・破片・副武器（計画書 p10 の16章の M3）。
    void UpdateEffects(const survivor::SpawnConfig& config);

    GameWorld& world_;
    /// @brief 敵の多さ（0〜1）。0.5秒ほどでならす。
    float crowd_ = 0.0f;
    TankPose playerPose_;
    TankPose bossPose_;
};
} // namespace gameplay
