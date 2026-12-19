#include "game/demo/TitleDemoController.h"
#include "game/session/GameplaySystems.h"
#include <filesystem>

namespace gameplay {

void TitleDemoController::InitializeTitleDemo()
{
    if (!titleDemo_) {
        return;
    }
    // 無限の場の見本：自機は倒れない。動きは SurvivorRunController が決める（計画書 p11 の R1）。
    world_.resources.player_->GetVitality().SetDebugNoDamage(true);
    world_.combatFlow->SkipFadeIn();
}

void TitleDemoController::RequestTitleDemoCapture(const std::string& name)
{
    if (!titleDemo_ || !world_.runCapture->IsIdle()) {
        return;
    }
    std::filesystem::create_directories("generated/title_demo");
    world_.runCapture->RequestFile("generated/title_demo/" + name + ".png");
}

void TitleDemoController::CopyTitleDemoCapture()
{
    if (titleDemo_) {
        world_.runCapture->Copy();
    }
}

void TitleDemoController::FlushTitleDemoCapture()
{
    if (titleDemo_) {
        world_.runCapture->Finish();
    }
}

void TitleDemoController::EnableTitleDemo()
{
    titleDemo_ = true;
}

bool TitleDemoController::IsTitleDemo() const
{
    return titleDemo_;
}

} // namespace gameplay
