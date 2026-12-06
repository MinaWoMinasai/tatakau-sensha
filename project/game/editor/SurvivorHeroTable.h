#pragma once
#include "game/editor/SurvivorTuningPanel.h"
#include <string>

namespace survivor {
/// @brief 機体の表（計画書 p13 の A2）。機体を横に並べ、HP・歩きの速さ・会心率・主武器・技の部品・固有パッシブを選んで直す。
/// 下では、選んだ機体の技の数値を直す。変えた値はすぐ config に入り、保存・再読込は調整パネル（F2）と同じ扱い。
/// @param config 書き換える設定。
/// @param open 閉じるボタンで false になる。
/// @param status 保存・再読込の結果の文。
/// @note ImGui の無い構成では何もしない。
TuningPanelResult DrawHeroTable(SpawnConfig& config, bool& open, const std::string& status);
} // namespace survivor
