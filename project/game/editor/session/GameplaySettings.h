#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief GameplaySettingsの処理を担当し、同じプレイの共有状態を借用する。
class GameplaySettings {
public:
    explicit GameplaySettings(GameWorld& world) : world_(world) {}

    /// @brief ポストエフェクトのパラメーターを編集するImGuiの欄を表示する。
    void DrawPostEffectParamControls(const char* labelPrefix, myEngine::BloomParam& param);

    /// @brief ゲーム後処理演出設定を読み込む。
    bool LoadGamePostEffectConfig(const std::string& filePath = "resources/configs/gamePostEffects.json");

    /// @brief ゲーム後処理演出設定を保存する。
    bool SaveGamePostEffectConfig(const std::string& filePath = "resources/configs/gamePostEffects.json") const;

    /// @brief ゲーム後処理演出設定を組み立てる。
    nlohmann::json BuildGamePostEffectConfig() const;

    /// @brief ゲーム後処理演出設定を現在の状態へ適用する。
    void ApplyGamePostEffectConfig(const nlohmann::json& configJson);

    /// @brief ゲーム表示設定を読み込む。
    bool LoadGameVisualConfig(const std::string& filePath = "resources/configs/gameVisuals.json");

    /// @brief ゲーム表示設定を保存する。
    bool SaveGameVisualConfig(const std::string& filePath = "resources/configs/gameVisuals.json") const;

    /// @brief ゲーム表示設定を組み立てる。
    nlohmann::json BuildGameVisualConfig() const;

    /// @brief ゲーム表示設定を現在の状態へ適用する。
    void ApplyGameVisualConfig(const nlohmann::json& configJson);

    /// @brief 性能調整のJSONを、編集画面の値へ読み込む。
    void LoadBalanceEditorFromJson(const nlohmann::json& balanceJson);

    /// @brief 編集画面の値から、性能調整のJSONを組み立てる。
    nlohmann::json BuildBalanceJsonFromEditor() const;

    /// @brief 性能調整編集画面へのレベルファイルを保存する。
    bool SaveBalanceEditorToLevelFile(const std::string& filePath);

    /// @brief ポスト設定の、最後の読み書きの結果。
    const std::string& GetPostEffectStatus() const
    {
        return postEffectConfigStatus_;
    }
    /// @brief 見た目設定の、最後の読み書きの結果。
    const std::string& GetVisualStatus() const
    {
        return visualConfigStatus_;
    }
    /// @brief 調整画面で編集する値。
    BalanceEditorState& EditBalance()
    {
        return balanceEditor_;
    }
private:
    GameWorld& world_;
    BalanceEditorState balanceEditor_;
    std::string postEffectConfigStatus_;
    std::string visualConfigStatus_;
};
} // namespace gameplay
