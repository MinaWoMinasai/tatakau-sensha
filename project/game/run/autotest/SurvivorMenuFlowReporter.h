#pragma once
#include "game/run/session/SurvivorRunParts.h"

namespace gameplay {
/// @brief 画面の出入りの確認（MenuFlow）に、今の画面・目標の場所を知らせ、確認用の命令（倒れる・時間を進めるなど）を行う。
class SurvivorMenuFlowReporter {
public:
    explicit SurvivorMenuFlowReporter(SurvivorRunParts& run) : run_(run) {}

    void Update();

private:
    void RunCommands();
    /// @brief 説明の輪・欠片か、いちばん近い敵の場所を知らせる。
    void ReportTarget();
    void ReportScreen();

    SurvivorRunParts& run_;
    /// @brief 自機を倒している途中か。
    bool dying_ = false;
};
} // namespace gameplay
