#pragma once
#include "game/run/session/SurvivorUpgradeCards.h"
#include "game/session/GameWorld.h"
#include "game/ui/session/NeonMenuKit.h"
#include "game/ui/session/SettingsScreen.h"
#include <functional>
#include <string>

namespace gameplay {
class SurvivorAudio;

/// @brief 止める画面：つづける・やりなおす・設定・タイトルへ。右上に今の持ち物を出す。
class SurvivorPauseMenu {
public:
    /// @brief 次の場面へ移る（0 もう1回、1 タイトル）。
    using LeaveFunction = std::function<void(int selection)>;

    SurvivorPauseMenu(GameWorld& world, NeonMenuKit& kit, SurvivorAudio& audio, const SurvivorUpgradeCards& cards, LeaveFunction leave)
        : world_(world), kit_(kit), audio_(audio), cards_(cards), leave_(std::move(leave))
    {
    }

    /// @brief 今までに窓から離れた回数を覚える（始める前に離れた分では止めない）。
    void Initialize();
    /// @brief Esc・Start か、窓から離れたときに開く。開いたら真。
    /// @param allowed 今、止める画面を開けるか（戦っている間で、ほかの画面を開いていない）。
    /// @param keyEnabled Esc・Start を受けるか（説明の間は、ながおしで飛ばす操作）。
    bool TryOpen(bool allowed, bool keyEnabled);
    void Update(float dt);

    bool IsOpen() const
    {
        return open_;
    }

    /// @brief 今の画面の名前と、選んでいる項目（画面の出入りの確認）。device は使っている入力の印。
    const char* ScreenName() const
    {
        return settings_.IsOpen() ? "settings" : "pause";
    }

    std::string Describe(const std::string& device) const;

private:
    void Open();
    /// @brief 項目を進める。閉じたら真。
    bool UpdateItems(float dt, const MenuInput& in);
    /// @brief 設定の画面を進めて積む。まだ開いているか、場面を移るなら真（この更新の残りをしない）。
    bool UpdateSettings(float dt, const MenuInput& in);

    GameWorld& world_;
    NeonMenuKit& kit_;
    SurvivorAudio& audio_;
    const SurvivorUpgradeCards& cards_;
    LeaveFunction leave_;
    NeonMenu menu_;
    SettingsScreen settings_;
    bool open_ = false;
    float age_ = 0.0f;
    uint32_t focusLostSeen_ = 0;
    myEngine::Vector2 mouse_{};
};
} // namespace gameplay
