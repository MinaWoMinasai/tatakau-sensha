#pragma once
#include "game/run/autotest/SurvivorAutoTest.h"

namespace gameplay {
/// @brief 自動確認：出撃している機体の技を、一瞬ずつ写真に撮る（MYENGINE_SURVIVOR_ABILITYDEMO=1）。
/// どの機体でも同じ手順なので、機体や技を足したときの見た目の確認にそのまま使える。
class SurvivorAbilityDemo {
public:
    SurvivorAbilityDemo(SurvivorRunParts& run, SurvivorTestShots& shots) : run_(run), shots_(shots) {}

    /// @brief 環境変数で選ばれているか。
    static bool IsRequested();
    /// @brief 撮っている間は真（ほかの確認をしない）。
    bool Update();

private:
    /// @brief 敵を並べ直し、場面に合わせて機体の段と塗りを変える。
    void Prepare();
    void PlaceEnemies();

    SurvivorRunParts& run_;
    SurvivorTestShots& shots_;
    size_t scene_ = 0;
    size_t moment_ = 0;
    // 並べ直すのを待っているか・技が出た時刻（負ならまだ）・技を待ち始める時刻・その前の技の数。
    bool waiting_ = true;
    float startedAt_ = -1.0f;
    float readyAt_ = 0.0f;
    int shotCount_ = 0;
};
} // namespace gameplay
