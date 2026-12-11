#pragma once
#include "game/run/autotest/SurvivorAutoTest.h"
#include "game/run/session/SurvivorOffer.h"
#include <functional>

namespace gameplay {
/// @brief 区画を通す自動確認で、人の代わりに画面を操作する：強化を選ぶ・拠点で解放して出撃する・ショップで買う。
class SurvivorSectorScreens {
public:
    SurvivorSectorScreens(SurvivorRunParts& run, SurvivorTestShots& shots);
    /// @brief 強化の画面を見て選ぶ。
    void AnswerLevelUp();
    void OperateBase();
    void OperateShop();

    /// @brief 拠点で機体を解放できたか。
    bool IsUnlockOk() const
    {
        return unlockOk_;
    }

private:
    enum class BaseStep {
        Capture,
        Unlock,
        Sortie
    };
    enum class ShopStep {
        Capture,
        Buy,
        Leave
    };
    /// @brief 始めの数回、札とプレビューの画面を保存する。この更新で選ばないなら真。
    bool CaptureLevelUp();
    /// @brief 選ぶ札：環境変数で選ばれた種類 → 主武器 → 副武器 → ほか、の順。
    size_t ChooseOffer() const;
    /// @brief 解放できる機体を1つ解放し、決めた機体を選び直す。
    void TryUnlock();
    /// @brief 買える物を安い順に買う。
    void BuyAll();

    SurvivorRunParts& run_;
    SurvivorTestShots& shots_;
    /// @brief 環境変数で選ばれた、先に選ぶ強化か。
    std::function<bool(const SurvivorOffer&)> isPreferred_;
    size_t previewNext_ = 0;
    size_t levelUpShots_ = 0;
    BaseStep baseStep_ = BaseStep::Capture;
    bool unlockOk_ = false;
    ShopStep shopStep_ = ShopStep::Capture;
};
} // namespace gameplay
