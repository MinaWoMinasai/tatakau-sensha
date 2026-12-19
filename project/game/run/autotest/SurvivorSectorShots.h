#pragma once
#include "game/run/autotest/SurvivorAutoTest.h"

namespace gameplay {
/// @brief 区画を通す自動確認で、初めての場面や決まった時刻に、画面を1回ずつ保存する。
class SurvivorSectorShots {
public:
    SurvivorSectorShots(SurvivorRunParts& run, SurvivorTestShots& shots) : run_(run), shots_(shots) {}

    /// @brief 出来事・数字・回復・副武器が、初めて出た画面を保存する。この更新でほかのことをしないなら真。
    bool CaptureFirstScenes();
    /// @brief 必殺技・新しい敵・案内・演出・予告・宿敵と、決まった時刻の画面を保存する。
    void CaptureScenes();
    /// @brief 調整パネルを1秒だけ開いて、画面を保存する（止めない）。
    void CaptureTuningPanel();

    /// @brief ワープする敵を撮ったときの、自機からの位置（x, y）とディゾルブの進み（z）。
    const myEngine::Vector3& GetWarperOffset() const
    {
        return warperOffset_;
    }

private:
    bool CaptureTimeline();
    bool CapturePlayerNumbers();
    void CaptureElites();
    void CaptureHint();
    void CaptureCinematic();
    void CaptureWarnings();
    void CaptureRival();

    SurvivorRunParts& run_;
    SurvivorTestShots& shots_;
    int timelineSeen_ = 0;
    float timelineCaptureAt_ = -1.0f;
    size_t nextTimed_ = 0;
    myEngine::Vector3 warperOffset_{};
};
} // namespace gameplay
