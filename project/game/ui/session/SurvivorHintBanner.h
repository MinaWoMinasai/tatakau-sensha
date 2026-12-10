#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>
#include "Sprite.h"
#include "TextLabel.h"

namespace gameplay {
/// @brief 画面の下に短く出す、最小の案内。それぞれ初めて出てきたときに1回だけ、頼まれた順に1つずつ出す。
/// @note 文字の画像は案内ごとに始めに作り、遊んでいる間は書き換えない（描画中の SetText は落ちる原因になるため）。
class SurvivorHintBanner {
public:
    enum class Hint {
        Move,  // 始め：機体の操作（SetText で機体に合わせて書き換える）
        Heat,  // 熱が7割を超えた
        Swarm, // 群れの予告
        Ring,  // 包囲の輪の予告
        Rival, // 宿敵が現れた
        Count
    };

    void Initialize();
    /// @brief 案内の文を書き換える。描画の途中では呼ばない。
    void SetText(Hint hint, const std::string& text);
    /// @brief 案内を出す順番に並べる。すでに並べた案内は何もしない。
    void Queue(Hint hint);
    /// @brief 出している案内の時間を進め、終わったら次を出す。dt は基準時間。
    void Update(float dt);
    void Draw();

    /// @brief 出している案内の番号（無ければ負）と、出てからの秒。自動確認の写真用。
    int Showing() const
    {
        return showing_;
    }
    float Age() const
    {
        return age_;
    }

private:
    static constexpr size_t kCount = static_cast<size_t>(Hint::Count);

    std::array<std::unique_ptr<myEngine::TextLabel>, kCount> texts_;
    std::unique_ptr<myEngine::Sprite> panel_;
    std::array<bool, kCount> queued_{};
    std::vector<Hint> queue_;
    int showing_ = -1;
    float age_ = 0.0f;
};
} // namespace gameplay
