#pragma once
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/SurvivorUpgradeCards.h"
#include "game/session/GameWorld.h"
#include "game/ui/session/NeonMenuKit.h"
#include <functional>

namespace gameplay {
class SurvivorAudio;
struct SurvivorRunState;

/// @brief 結果の画面：生きた時間・どこまで進んだかの管・倒した数・レベル・持ち物と、もう1回／タイトルへ。
class SurvivorResultScreen {
public:
    /// @brief 次の場面へ移る（0 もう1回、1 タイトル）。
    using LeaveFunction = std::function<void(int selection)>;

    SurvivorResultScreen(GameWorld& world, const survivor::SpawnConfig& config, const SurvivorRunState& state, NeonMenuKit& kit,
                         SurvivorAudio& audio, const SurvivorUpgradeCards& cards, LeaveFunction leave)
        : world_(world), config_(config), state_(state), kit_(kit), audio_(audio), cards_(cards), leave_(std::move(leave))
    {
    }

    /// @brief 結果が出ている間、毎回呼ぶ。初めて呼んだときに開く。
    void Update(float dt);

    int GetSelected() const
    {
        return menu_.GetSelected();
    }

private:
    void Open();
    void Queue();
    void QueueTime(const myEngine::Vector4& color);
    /// @brief どこまで進んだかの管。目盛りは出来事、白い印は前の最高。
    void QueueProgress(const myEngine::Vector4& color);
    /// @brief 倒した数・レベル・倒された相手の形。
    void QueueNumbers();

    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    const SurvivorRunState& state_;
    NeonMenuKit& kit_;
    SurvivorAudio& audio_;
    const SurvivorUpgradeCards& cards_;
    LeaveFunction leave_;
    NeonMenu menu_;
    bool open_ = false;
    float age_ = 0.0f;
    /// @brief この回より前の、一番長く生きた秒。
    float best_ = 0.0f;
    myEngine::Vector2 mouse_{};
};
} // namespace gameplay
