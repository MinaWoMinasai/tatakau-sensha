#pragma once
#include <string>
#include <vector>
#include "game/run/SurvivorHeroes.h"
#include "game/ui/session/NeonMenuKit.h"

namespace gameplay {
/// @brief 機体を選ぶ画面（計画書 p16 の A3）。左に機体の枠（横5台、縦に3段まで）、右に選んでいる機体の形・技・固有の働き。
/// @note 中身は機体の表（設定の heroes）から作るので、機体を足してもこの画面は直さない。
class HeroSelectScreen {
public:
    enum class Result { None, Picked, Back };

    /// @brief 画面が使う絵を読み込んでおく。
    void Preload(NeonMenuKit& kit);
    /// @param heroes 使える機体（並べる順）。
    /// @param selected 始めに合わせておく機体のキー。
    /// @param commonColor 色を決めていない機体の色（共通の自機の色）。
    void Open(std::vector<survivor::HeroDefinition> heroes, const std::string& selected, const myEngine::Vector4& commonColor);
    bool IsOpen() const
    {
        return open_;
    }
    Result Update(float dt, const MenuInput& input);
    void Queue(NeonMenuKit& kit) const;
    /// @brief 選んでいる機体のキー。
    const std::string& GetKey() const
    {
        return heroes_[selected_].key;
    }

private:
    myEngine::Vector4 ColorOf(const survivor::HeroDefinition& hero) const;
    std::vector<survivor::HeroDefinition> heroes_;
    myEngine::Vector4 commonColor_{};
    size_t selected_ = 0;
    float age_ = 0.0f;
    bool open_ = false;
};
} // namespace gameplay
