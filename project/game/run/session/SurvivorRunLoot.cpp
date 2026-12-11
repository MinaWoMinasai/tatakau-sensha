#include "game/run/session/SurvivorRunController.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

// 育つ戦車の試作の、敵が落とす物と出撃中の袋（計画書 p3 の W3）。

namespace gameplay {

void SurvivorRunController::UpdateBagText(float dt)
{
    // 袋の一行。文字が変わったときだけ作り直す。
    // 機体の遊び方ではお金が欠片ごとに細かく増えるので、0.5秒に1回まで（文字が変わるたびに文字の画像が増えて解放されないため）。
    lootTextWait_ = (std::max)(0.0f, lootTextWait_ - dt);
    const std::string bag = DescribeBag();
    if (lootText_ && bag != lootTextShown_ && lootTextWait_ <= 0.0f) {
        lootText_->SetText(bag);
        lootTextShown_ = bag;
        lootTextWait_ = 0.5f;
    }
}

std::string SurvivorRunController::DescribeBag() const
{
    std::ostringstream text;
    // 機体の遊び方では、お金はレベルポイントで、素材・チップ・武器は落ちない。
    text << "レベルポイント " << state_.points;
    return text.str();
}

} // namespace gameplay
