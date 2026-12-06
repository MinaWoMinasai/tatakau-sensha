#include "game/demo/TitleDemoController.h"
#include "game/session/GameplaySystems.h"
#include <filesystem>

namespace gameplay {

void TitleDemoController::InitializeTitleDemo()
{
    if (!world_.demo.titleDemo_) {
        return;
    }
    // 無限の場の見本：自機は倒れない。動きは SurvivorRunController が決める（計画書 p11 の R1）。
    world_.presentation.debugPlayerNoDamage_ = true;
    world_.demo.titleDemoSeconds_ = 0.0f;
    world_.combat.phase_ = Phase::kMain;
}

void TitleDemoController::UpdateTitleDemo(float dt)
{
    if (world_.demo.titleDemo_) {
        world_.demo.titleDemoSeconds_ += dt;
    }
}

void TitleDemoController::RequestTitleDemoCapture(const std::string& name)
{
    if (!world_.demo.titleDemo_ || !world_.run.tankRunCapturePath_.empty()) {
        return;
    }
    std::filesystem::create_directories("generated/title_demo");
    world_.run.tankRunCapturePath_ = "generated/title_demo/" + name + ".png";
}

void TitleDemoController::CopyTitleDemoCapture()
{
    if (world_.demo.titleDemo_) {
        world_.runCapture->Copy();
    }
}

void TitleDemoController::FlushTitleDemoCapture()
{
    if (world_.demo.titleDemo_) {
        world_.runCapture->Finish();
    }
}

void TitleDemoController::EnableTitleDemo()
{
    world_.demo.titleDemo_ = true;
}

bool TitleDemoController::IsTitleDemo() const
{
    return world_.demo.titleDemo_;
}

} // namespace gameplay
