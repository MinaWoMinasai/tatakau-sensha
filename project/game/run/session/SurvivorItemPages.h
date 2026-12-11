#pragma once
#include "game/session/GameWorld.h"
#include "game/ui/session/SurvivorItemScreen.h"

namespace myEngine {
class Input;
}

namespace gameplay {
class SurvivorAudio;
struct SurvivorTestOptions;

/// @brief アイコン中心の画面（SurvivorItemScreen）に出す画面1つ：中身を作り、起きた事象を受ける。
class SurvivorItemPage {
public:
    virtual ~SurvivorItemPage() = default;
    virtual SurvivorItemScreen::View BuildView() const = 0;
    /// @brief クリック・ボタンを受ける。source は押したマスの中身（無ければ nullptr）。
    virtual void HandleEvent(const SurvivorItemScreen::Event& event, const SurvivorItemScreen::Item* source) = 0;

    /// @brief この画面だけのキーを読む。使ったら真（この更新ではマウスを読まない）。
    virtual bool HandleKeys(myEngine::Input& input)
    {
        (void)input;
        return false;
    }
};

/// @brief アイコン中心の画面を1つだけ開き、マウスとキーを今の画面へ渡す。どの画面かは SurvivorItemPage が決める。
class SurvivorItemPages {
public:
    SurvivorItemPages(GameWorld& world, SurvivorAudio& audio, const SurvivorTestOptions& options)
        : world_(world), audio_(audio), options_(options)
    {
    }

    /// @brief 板と文字を作り、アイコンを読み込む。
    void Initialize();
    /// @brief page を開く（開いていれば中身を作り直す）。
    void Open(SurvivorItemPage& page);
    /// @brief page を開いていれば閉じる。
    void Close(const SurvivorItemPage& page);
    /// @brief 今の画面の中身を作り直す。
    void Refresh();

    bool IsOpen() const
    {
        return page_ != nullptr;
    }

    bool IsOpen(const SurvivorItemPage& page) const
    {
        return page_ == &page;
    }

    /// @brief 今の画面の、マウスとキーを読む（自動確認の間は読まない）。
    void ReadInput();
    /// @brief hit の所を、マウスと同じ道筋で押す（自動確認）。
    void Click(const SurvivorItemScreen::Hit& hit);

    void Draw()
    {
        screen_.Draw();
    }

private:
    /// @brief マウスの状態を画面へ渡し、起きた事象を今の画面へ渡す。
    void DrivePointer(const myEngine::Vector2& mouse, bool leftDown, bool rightTrigger, int wheel);

    GameWorld& world_;
    SurvivorAudio& audio_;
    const SurvivorTestOptions& options_;
    SurvivorItemScreen screen_;
    SurvivorItemPage* page_ = nullptr;
};
} // namespace gameplay
