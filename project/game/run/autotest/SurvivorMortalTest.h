#pragma once
#include "game/run/autotest/SurvivorAutoTest.h"
#include "game/run/autotest/SurvivorEvadingBot.h"
#include <chrono>
#include <map>
#include <nlohmann/json.hpp>

namespace gameplay {
/// @brief 自動確認：ダメージを受ける自機が、敵から離れながら撃ち、経験値を拾う（MYENGINE_SURVIVOR_AUTOTEST=1 と MYENGINE_SURVIVOR_MORTAL=1）。
/// 倒れるか、宿敵を倒すか、10分まで生きたら autotest.json に書いて終わる。画面は保存しない（何本も並べて回すため）。
class SurvivorMortalTest final : public SurvivorAutoTest {
public:
    explicit SurvivorMortalTest(SurvivorRunParts& run);
    void Update(float dt) override;
    bool FinishAtRivalDefeat() override;

private:
    /// @brief 宿敵が出たときの様子。出る前は -1。
    struct AtRival {
        int level = -1;
        int hits = -1;
        int mainTier = -1;
        int subWeapons = -1;
    };

    /// @brief 当たった回数と量を、相手ごとに足す。
    void CountHits();
    /// @brief 自機が囲まれている時間を足す。
    void CountCrowd();
    void Sample();
    /// @brief 強化の画面で選ぶ：主武器 → 副武器 → ほか、の順。
    void ChooseLevelUp();
    double WallSeconds() const;
    void WriteResult(const std::string& outcome);

    SurvivorEvadingBot bot_;
    uint32_t seed_ = 0;
    /// @brief 強化で主武器を選ばない（MYENGINE_SURVIVOR_MORTAL_PICK=nomain）。
    bool avoidMainWeapon_ = false;
    /// @brief 宿敵が見えていれば、近くの図形より宿敵を狙う（MYENGINE_SURVIVOR_MORTAL_BOSSAIM。宿敵の HP が削れるかを測る用）。
    bool aimAtRival_ = false;
    std::chrono::steady_clock::time_point start_;
    // 当たった回数・受けた量（前の更新まで）と、相手ごとの回数と量。
    uint32_t hits_ = 0;
    uint64_t damage_ = 0;
    std::map<std::string, std::pair<uint32_t, uint64_t>> hitsBy_;
    float firstHitAt_ = -1.0f;
    int maxAlive_ = 0;
    bool noDamageSeen_ = false;
    float nextSample_ = 0.0f;
    nlohmann::json samples_ = nlohmann::json::array();
    AtRival atRival_;
    // 囲まれた秒の合計・近くにいた敵の最大・前の更新の時刻。
    float surroundedSeconds_ = 0.0f;
    int maxCrowd_ = 0;
    float lastElapsed_ = 0.0f;
};
} // namespace gameplay
