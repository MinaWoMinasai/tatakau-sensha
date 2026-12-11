#include "game/run/autotest/SurvivorAutoTest.h"
#include "game/run/autotest/SurvivorMortalTest.h"
#include "game/run/autotest/SurvivorPerfTest.h"
#include "game/run/autotest/SurvivorSectorTest.h"
#include "game/run/autotest/SurvivorTourTest.h"
#include "game/run/session/EnemySeparation.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/session/GameplaySystems.h"
#include <filesystem>
#include <fstream>

namespace gameplay {

using namespace survivorrun;

bool SurvivorTestShots::CanTake() const
{
    return world_.runCapture->IsIdle();
}

void SurvivorTestShots::Take(const std::string& name)
{
    if (CanTake()) {
        world_.runCapture->RequestFile(std::string(kAutoTestDirectory) + "/" + name + ".png");
    }
}

bool SurvivorTestShots::TakeOnce(const std::string& name)
{
    if (!CanTake() || !taken_.insert(name).second) {
        return false;
    }
    Take(name);
    return true;
}

void WriteTestFile(const std::string& name, const std::string& text)
{
    std::ofstream(std::string(kAutoTestDirectory) + "/" + name) << text << "\n";
}

void SurvivorAutoTest::Finish()
{
    run_.options.mode = SurvivorTestOptions::Mode::None;
    PostQuitMessage(0);
}

std::unique_ptr<SurvivorAutoTest> MakeSurvivorAutoTest(SurvivorRunParts& run)
{
    using Mode = SurvivorTestOptions::Mode;
    if (!run.options.IsAutomatic()) {
        return nullptr;
    }
    std::filesystem::create_directories(kAutoTestDirectory);
    run.world.resources.player_->GetVitality().SetDebugNoDamage(true);
    // MYENGINE_SURVIVOR_SEPARATION=0：敵どうしの押し離しを止める（fps の比べ方の確認用）。
    char separation[4]{};
    if (GetEnvironmentVariableA("MYENGINE_SURVIVOR_SEPARATION", separation, sizeof(separation)) > 0 && separation[0] == '0') {
        run.separation.SetEnabled(false);
    }
    if (run.options.mode == Mode::Tour) {
        return std::make_unique<SurvivorTourTest>(run);
    }
    if (run.options.mode == Mode::Perf) {
        return std::make_unique<SurvivorPerfTest>(run);
    }
    if (run.options.mortal) {
        return std::make_unique<SurvivorMortalTest>(run);
    }
    return std::make_unique<SurvivorSectorTest>(run);
}

SurvivorFpsMeter::SurvivorFpsMeter(const uint64_t& drawnFrames) : drawnFrames_(drawnFrames), start_(std::chrono::steady_clock::now()) {}

double SurvivorFpsMeter::Take()
{
    const auto now = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(now - start_).count();
    const double fps = seconds > 0.0 ? static_cast<double>(drawnFrames_ - frames_) / seconds : 0.0;
    start_ = now;
    frames_ = drawnFrames_;
    return fps;
}

} // namespace gameplay
