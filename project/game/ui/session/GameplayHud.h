#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief GameplayHudの処理を担当し、同じプレイの共有状態を借用する。
class GameplayHud {
public:
    explicit GameplayHud(GameWorld& world) : world_(world) {}

    /// @brief 描画
    void DrawSprite();

    /// @brief 戦闘の画面の文字（流れの見出し・最終ボスの黒帯とタイトル・出来事・結果）を作る。
    void InitializeCombatTextUi();

    /// @brief 追従HPバー一括処理を初期化する。
    void InitializeFollowHpBarBatch();

    /// @brief 追従HPバーを描画する。
    void DrawFollowHpBar(const void* ownerKey, const myEngine::Vector3& worldPos, int hp, int maxHp, float width, float yOffset);

    /// @brief 追従スタミナバーを描画する。
    void DrawFollowStaminaBar(const myEngine::Vector3& worldPos, float stamina, float maxStamina, float width, float yOffset);

    /// @brief 機体に付いて動くバーの形。
    struct FollowBarLayout {
        float width = 0.0f;
        float height = 0.0f;
        float inset = 0.0f;   // 枠と中身のすき間
        float yOffset = 0.0f; // 機体の中心からの高さ
    };

    /// @brief 機体に付いて動くバー（背景・中身・枠）を描画待ちに積む。ratio は残りの割合。
    void QueueFollowBar(const myEngine::Vector3& worldPos, const FollowBarLayout& layout, float ratio,
                        std::vector<myEngine::VertexData>& fillVertices, size_t alphaBucket);

    /// @brief HPバーの四角形を描画待ちに積む。
    void QueueHpBarQuad(std::vector<myEngine::VertexData>& vertices, const myEngine::Vector2& center, const myEngine::Vector2& size);

    /// @brief HPバー一括処理を描画する。
    void DrawHpBarBatch(uint32_t startVertex, uint32_t vertexCount, const std::string& textureFilePath,
                        const HpBarMaterialBuffer& material);

    /// @brief 積んでおいたHPバーをまとめて描画する。
    void DrawHpBarBatches();

    /// @brief ワールド座標をカメラの画面座標へ変換する。
    myEngine::Vector2 WorldToScreen(const myEngine::Vector3& worldPos) const;

    /// @brief ゲーム文字外観を現在の状態へ適用する。
    void ApplyGameTextAppearance();

    /// @brief ゲーム文字ブルームを描画する。
    void DrawGameTextBloom();

    /// @brief 性能の見出し（開発用）を作る。
    void InitializePostProfileText();

    /// @brief 光る文字の効果を作る。
    void InitializeGameTextNeon();

    /// @brief 画面の上に、出来事の見出しを duration 秒出す。
    void ShowCallout(const std::string& text, float duration);

    /// @brief 出来事の見出しの残り時間を進める。
    void UpdateCallout(float dt);

    /// @brief 撃破・結果のときに真ん中へ出す見出しを決める。
    void SetFlowBanner(const std::string& text);

    /// @brief ブルームの見比べ・切り替えの説明を、画面の下に短く出す。
    void ShowBloomCaption(const std::string& text);

    /// @brief ブルームの説明の残り時間を進める。
    void UpdateBloomCaption(float dt);

private:
    GameWorld& world_;
    float bloomViewLabelTimer_ = 0.0f;
    std::unique_ptr<myEngine::TextLabel> postProfileText_;
    std::unique_ptr<myEngine::TextLabel> flowBannerText_;
    // Bloom比較用の見出し（演出確認用）。
    std::unique_ptr<myEngine::TextLabel> bloomViewText_;
    std::unique_ptr<myEngine::TextLabel> eventCalloutText_;
    float eventCalloutTimer_ = 0.0f;
    std::unique_ptr<NeonTextEffect> gameTextNeonEffect_;
    std::array<std::vector<myEngine::VertexData>, 4> hpBarBackgroundVertices_;
    std::array<std::vector<myEngine::VertexData>, 4> hpBarFillVertices_;
    std::vector<myEngine::VertexData> staminaBarFillVertices_;
    std::array<std::vector<myEngine::VertexData>, 4> hpBarOutlineVertices_;
    std::unordered_map<const void*, HpBarVisibility> hpBarVisibility_;
    std::array<HpBarMaterialBuffer, 13> hpBarMaterials_;
    Microsoft::WRL::ComPtr<ID3D12Resource> hpBarVertexResource_;
    D3D12_VERTEX_BUFFER_VIEW hpBarVertexBufferView_{};
    myEngine::VertexData* hpBarVertexData_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D12Resource> hpBarTransformResource_;
    myEngine::TransformationMatrixWithShadow* hpBarTransformData_ = nullptr;
};
} // namespace gameplay
