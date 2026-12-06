#pragma once
#include "game/player/editor/PlayerClassEditorTarget.h"
#include "game/player/actor/Player.h"

/// @brief PlayerClassEditorの表示と入力を担当する。自機にはPlayerClassEditorTargetの操作だけで触れる。
class PlayerClassEditor {
public:
    using BodyShape = Player::BodyShape;

    /// @brief 自機と接続する。
    explicit PlayerClassEditor(PlayerClassEditorTarget& player) : player_(player) {}

    /// @brief 機体設定の選択・複製・編集・JSON保存を行う制作画面を表示する。
    /// @note USE_IMGUIが有効な構成で表示する。戦闘の更新と分けて呼ぶ。
    void DrawPlayerClassEditor();

private:
    PlayerClassEditorTarget& player_;
    // 選んでいる機体の番号。
    int selectedClassIndex_ = 0;
};
