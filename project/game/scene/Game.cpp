#include "Game.h"
#include "../modules/GameModuleBootstrap.h"
#include "Audio.h"
#include "Input.h"
#include "SceneManager.h"
#include "TitleScene.h"
#include "game/debug/MenuFlow.h"
#include "game/settings/UserSettings.h"
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
#include "game/debug/NeonShowcaseCapture.h"
#endif

namespace {

/// @brief 環境変数が"1"のときtrueを返す。
bool TestEnabled(const char* name)
{
    char flag[8]{};
    return GetEnvironmentVariableA(name, flag, sizeof(flag)) == 1 && flag[0] == '1';
}

} // namespace

Game::Game() = default;
Game::~Game() = default;

bool Game::RegisterGameModules(GameModuleRegistry& registry)
{
    return RegisterAvailableGameModules(registry);
}

std::string_view Game::GetFallbackGameModuleId() const
{
    return "builtin";
}

std::string_view Game::GetFallbackSceneName() const
{
    return "TITLE";
}

std::string_view Game::GetProgressiveStartupSceneName() const
{
    return "TITLE";
}

std::string_view Game::GetStartupValidationSceneName() const
{
    return "TANK_SURVIVOR";
}

void Game::OnBeforeEngineInitialize(const std::string& startupScene)
{
    usersettings::ApplyWindow();
    if (startupScene == "TITLE") {
        TitleScene::StartAssetPreloads();
    }
}

void Game::OnLoadSharedAssets()
{
    myEngine::Audio::GetInstance()->LoadAudio(L"bulletShoot", L"resources/bulletShoot.mp3", 5);
}

bool Game::IsBackgroundValidationActive() const
{
    // 非表示で行う決定的な検証は、ユーザーが別のアプリに切り替えても一時停止してはならない。
    return menuflow::IsActive();
}

void Game::OnMainLoopStarting()
{
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    startupCapture_ = std::make_unique<NeonShowcaseCapture>();
    captureStartup_ = TestEnabled("MYENGINE_STARTUP_CAPTURE");
#endif
}

void Game::OnMainLoopFinished()
{
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    // キャプチャはGPU資源を持つので、エンジンの終了処理より前に解放する。
    startupCapture_.reset();
#endif
}

void Game::OnFrameInputReady([[maybe_unused]] myEngine::Input& input)
{
    menuflow::Step(input);
}

void Game::OnStartupFrameRecorded([[maybe_unused]] myEngine::DirectXCommon& dx, [[maybe_unused]] bool firstFrame)
{
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    if (captureStartup_ && firstFrame) {
        startupCapture_->Request("generated/async_startup_capture", "first_title", {{"stage", "first_title"}});
    }
    startupCapture_->Record(dx);
#endif
}

void Game::OnStartupFramePresented([[maybe_unused]] myEngine::DirectXCommon& dx)
{
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    startupCapture_->Resolve(dx);
#endif
}
