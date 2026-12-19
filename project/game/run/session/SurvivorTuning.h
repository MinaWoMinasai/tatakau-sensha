#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"
#include <functional>
#include <string>

namespace survivor {
struct TuningPanelResult;
struct TuningSnapshot;
} // namespace survivor

namespace gameplay {
class SurvivorLevelUp;
class SurvivorRunRecorder;
class SurvivorSpawner;
struct SurvivorRunState;

/// @brief 調整の窓（F2 の調整パネルと F3 の機体の表）を開け閉めし、設定の保存・再読込と、変えた値の反映をする。
/// @note 窓の中身は survivor::DrawTuningPanel・DrawHeroTable。ImGui の無い構成では、何も出さない。
class SurvivorTuning {
public:
    /// @param numbersChanged 設定の値が変わったので、機体・欠片・HUD などへ渡し直す。
    SurvivorTuning(GameWorld& world, survivor::SpawnConfig& config, const SurvivorRunState& state, SurvivorSpawner& spawner,
                   const SurvivorLevelUp& levelUp, const SurvivorRunRecorder& recorder, std::function<void()> numbersChanged)
        : world_(world), config_(config), state_(state), spawner_(spawner), levelUp_(levelUp), recorder_(recorder),
          numbersChanged_(std::move(numbersChanged))
    {
    }

    /// @brief 設定ファイルを読んだ直後に呼ぶ：出撃の間に替わる値の、ファイルの値を覚える。
    void RememberFileValues();
    /// @brief キーを見て窓を開け閉めし、開いている窓を描く。keyEnabled が偽ならキーを見ない（自動確認の間）。
    void Update(bool keyEnabled);

    bool IsOpen() const
    {
        return panelOpen_ || heroTableOpen_;
    }

    /// @brief 窓を開いている間、ゲームを止めているか。
    bool IsPausing() const
    {
        return IsOpen() && pauseWhileOpen_;
    }

    /// @brief 自動確認：止めずに調整パネルを出す・しまう。
    void ShowWithoutPause(bool show)
    {
        pauseWhileOpen_ = false;
        panelOpen_ = show;
    }

    /// @brief 設定ファイルへ書く形：出撃の間に替わる値（出口の秒・宿敵を出すか・始めの機体）を、ファイルの値へ戻したもの。
    survivor::SpawnConfig ConfigForSaving() const;

private:
    survivor::TuningSnapshot TakeSnapshot() const;
    /// @brief 窓で押されたこと（再読込・変更・保存）を、今の出撃に反映する。
    void Apply(const survivor::TuningPanelResult& result);
    /// @brief 設定ファイルを読み直す。読めたら真。
    bool Reload();

    GameWorld& world_;
    survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    SurvivorSpawner& spawner_;
    const SurvivorLevelUp& levelUp_;
    const SurvivorRunRecorder& recorder_;
    std::function<void()> numbersChanged_;
    bool panelOpen_ = false;
    bool heroTableOpen_ = false;
    bool pauseWhileOpen_ = true;
    std::string status_;
    float fileExitOpenSeconds_ = 180.0f;
    bool fileRivalEnabled_ = true;
    std::string fileHeroStart_;
};
} // namespace gameplay
