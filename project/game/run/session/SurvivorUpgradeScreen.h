#pragma once
#include "game/session/GameWorld.h"
#include "game/ui/session/SurvivorLevelUpScreen.h"

namespace gameplay {
class SurvivorAudio;
class SurvivorHero;
struct SurvivorTestOptions;

/// @brief 強化の画面（SurvivorLevelUpScreen）に、マウス・キー・コントローラーと音をつなぐ。レベルアップと Tab の持ち物の画面が、同じ1つを使う。
class SurvivorUpgradeScreen {
public:
    SurvivorUpgradeScreen(GameWorld& world, SurvivorAudio& audio, const SurvivorTestOptions& options)
        : world_(world), audio_(audio), options_(options)
    {
    }

    /// @brief 板を作る。
    void Initialize()
    {
        screen_.Initialize();
    }

    /// @brief view を開く。試し見せには hero の主武器・形・色を使う。primaryIcon は主武器のアイコンの名前。
    void Open(const SurvivorLevelUpScreen::View& view, const SurvivorHero& hero, const std::string& primaryIcon);
    /// @brief 入力を読んで画面を進め、決まった札の番号を返す（無ければ -1）。columns は札の列の数。
    int Update(float dt, int columns);

    void Draw()
    {
        screen_.Draw();
    }

    bool IsClosing() const
    {
        return screen_.IsClosing();
    }

    /// @brief 画面そのもの（自動確認が、札を選んだりプレビューを替えたりする）。
    SurvivorLevelUpScreen& Screen()
    {
        return screen_;
    }

private:
    SurvivorLevelUpScreen::Input ReadInput(int columns);

    GameWorld& world_;
    SurvivorAudio& audio_;
    const SurvivorTestOptions& options_;
    SurvivorLevelUpScreen screen_;
    myEngine::Vector2 mouse_{};
};
} // namespace gameplay
