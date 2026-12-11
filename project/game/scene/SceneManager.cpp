#include "SceneManager.h"
#include "game/scene/PresentationToggles.h"
#include <Windows.h>
#include "FixedTimestep.h"
#include "LogWrite.h"
#include "StartupTrace.h"

#include <chrono>
#include <utility>

bool SceneManager::SetSceneFactory(std::unique_ptr<AbstractSceneFactory> sceneFactory)
{
    if (!sceneFactory) {
        myEngine::LogWrite().Log("[SceneManager] Rejected a nullptr scene factory. "
                                 "The existing factory remains unchanged.\n");
        return false;
    }
    if (currentScene_) {
        myEngine::LogWrite().Log("[SceneManager] Cannot set a scene factory after a scene has been initialized. "
                                 "The existing factory remains unchanged.\n");
        return false;
    }
    if (sceneFactory_) {
        myEngine::LogWrite().Log("[SceneManager] Cannot replace an already configured scene factory. "
                                 "The existing factory remains unchanged.\n");
        return false;
    }

    sceneFactory_ = std::move(sceneFactory);
    return true;
}

bool SceneManager::ContainsScene(std::string_view sceneName) const
{
    return sceneFactory_ && sceneFactory_->ContainsScene(sceneName);
}

std::vector<std::string> SceneManager::GetRegisteredSceneNames() const
{
    return sceneFactory_ ? sceneFactory_->GetRegisteredSceneNames() : std::vector<std::string>{};
}

std::unique_ptr<IScene> SceneManager::CreateScene(const std::string& sceneName)
{
    auto scene = sceneFactory_->CreateScene(sceneName);
    if (scene) {
        scene->SetSceneLookup([this](std::string_view name) {
            return ContainsScene(name);
        });
    }
    return scene;
}

bool SceneManager::Initialize(const std::string& firstSceneName)
{
    myEngine::StartupTrace::Scope startupScope("Scene.Initialize." + firstSceneName);

    if (!sceneFactory_) {
        myEngine::LogWrite().Log("[SceneManager] Cannot initialize scene '" + firstSceneName +
                                 "' because no scene factory has been configured.\n");
        return false;
    }

    // 最初のシーンを生成
    std::unique_ptr<IScene> firstScene = CreateScene(firstSceneName);
    if (!firstScene) {
        myEngine::LogWrite().Log("[SceneManager] Failed to initialize first scene '" + firstSceneName +
                                 "'. The existing active scene, if any, remains unchanged.\n");
        return false;
    }

    currentScene_ = std::move(firstScene);
    currentSceneName_ = firstSceneName;
    failedTransitionFromSceneName_.clear();
    failedTransitionToSceneName_.clear();
    currentScene_->Initialize();
    return true;
}

void SceneManager::Finalize()
{
    pendingScene_.reset();
    pendingSceneName_.clear();
    // シーンのリソースは、SrvManagerなどエンジンが所有するマネージャーを参照することがある。
    // プロセス終了時の静的破棄の順番に頼らず、
    // それらのマネージャーが生きている間に明示的に破棄する。
    currentScene_.reset();
    sceneFactory_.reset();
    currentSceneName_.clear();
    failedTransitionFromSceneName_.clear();
    failedTransitionToSceneName_.clear();
}

void SceneManager::Update()
{
    if (!currentScene_) {
        return;
    }

    if (pendingScene_) {
        // 1フレームに複数ステップ（約33ms）進めることで、読み込み中の文字のアニメーションを保ちつつ、
        // コルーチンの1ステップごとにvsync1回分の待ち時間が生じるのを避ける。
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(33);
        bool initialized = false;
        do {
            initialized = pendingScene_->InitializeStep();
        } while (!initialized && std::chrono::steady_clock::now() < deadline);
        if (initialized) {
            currentScene_ = std::move(pendingScene_);
            currentSceneName_ = std::move(pendingSceneName_);
            myEngine::StartupTrace::Mark("transition.initialized." + currentSceneName_);
            myEngine::StartupTrace::Flush();
        } else {
            currentScene_->Update(); // 非表示ワールドのフォント登録の後で、タイトルの文字を用意する。
        }
        return;
    }

    // シーンが終了していたら切り替え
    if (currentScene_->IsFinished()) {
        // 次のシーン名をシーン自身から取得する
        std::string nextSceneName = currentScene_->GetNextSceneName();

        const bool alreadyReported = failedTransitionFromSceneName_ == currentSceneName_ && failedTransitionToSceneName_ == nextSceneName;
        if (!alreadyReported) {
            // Factory に新しいシーンを作ってもらう
            // ここで SceneManager は「何が作られるか」を具体的に知らなくて済む
            std::unique_ptr<IScene> nextScene = CreateScene(nextSceneName);

            if (nextScene) {
                myEngine::StartupTrace::Mark("transition.begin." + currentSceneName_ + "." + nextSceneName);
                if (currentScene_->KeepTitleDuringTransition()) {
                    currentScene_->PrepareForTransition();
                    pendingScene_ = std::move(nextScene);
                    pendingSceneName_ = nextSceneName;
                    myEngine::StartupTrace::Flush();
                    return;
                }
                {
                    myEngine::StartupTrace::Scope scope("Scene.DestroyPrevious." + currentSceneName_);
                    currentScene_ = std::move(nextScene);
                }
                currentSceneName_ = nextSceneName;
                failedTransitionFromSceneName_.clear();
                failedTransitionToSceneName_.clear();
                {
                    myEngine::StartupTrace::Scope scope("Scene.Initialize." + nextSceneName);
                    currentScene_->Initialize();
                }
                myEngine::StartupTrace::Mark("transition.initialized." + nextSceneName);
                myEngine::StartupTrace::Flush();
            } else {
                failedTransitionFromSceneName_ = currentSceneName_;
                failedTransitionToSceneName_ = nextSceneName;
                myEngine::LogWrite().Log("[SceneManager] Transition from '" + currentSceneName_ + "' to '" + nextSceneName +
                                         "' failed. The current scene remains active.\n");
            }
        }
    } else {
        failedTransitionFromSceneName_.clear();
        failedTransitionToSceneName_.clear();
    }

    currentScene_->Update();
}

void SceneManager::Draw()
{
    if (currentScene_) {
        currentScene_->Draw();
    }
}

void SceneManager::DrawShadow()
{
    if (currentScene_) {
        currentScene_->DrawShadow();
    }
}

void SceneManager::DrawPostEffect3D()
{
    if (currentScene_) {
        currentScene_->DrawPostEffect3D();
    }
}

void SceneManager::DrawAfterPostEffect3D()
{
    if (currentScene_) {
        currentScene_->DrawAfterPostEffect3D();
    }
}

void SceneManager::DrawSprite()
{
    if (currentScene_) {
        currentScene_->DrawSprite();
    }
}

float SceneManager::GetFinalDeltaTime()
{
    return currentScene_ ? currentScene_->GetFinalDeltaTime() : myEngine::kFixedStepSeconds;
}

float SceneManager::GetPostGaussianIntensity()
{
    return currentScene_ ? currentScene_->GetPostGaussianIntensity() : 0.0f;
}

IScene::PostEffectPulse SceneManager::GetPostEffectPulse()
{
    return currentScene_ ? currentScene_->GetPostEffectPulse() : IScene::PostEffectPulse{};
}

IScene::ScreenEffectState SceneManager::GetScreenEffectState()
{
    return currentScene_ ? currentScene_->GetScreenEffectState() : IScene::ScreenEffectState{};
}

IScene::DeveloperShowcaseState SceneManager::GetDeveloperShowcaseState()
{
    return currentScene_ ? currentScene_->GetDeveloperShowcaseState() : IScene::DeveloperShowcaseState{};
}

void SceneManager::RecordDeveloperFrame(myEngine::DirectXCommon& dx)
{
    if (currentScene_) {
        currentScene_->RecordDeveloperFrame(dx);
    }
}

void SceneManager::RecordDeveloperPostParameters(const myEngine::BloomParam& param)
{
    if (currentScene_) {
        currentScene_->RecordDeveloperPostParameters(param);
    }
}

IScene::WaterPostProcessSettings SceneManager::GetWaterPostProcessSettings()
{
    return currentScene_ ? currentScene_->GetWaterPostProcessSettings() : IScene::WaterPostProcessSettings{};
}

IScene::BloomViewSettings SceneManager::GetBloomViewSettings()
{
    // MYENGINE_BLOOM_OFF=1 なら、起動したときからブルームを切っておく（比べるときや、重いPC向け）。
    static const bool startOff = [] {
        char value[4]{};
        if (GetEnvironmentVariableA("MYENGINE_BLOOM_OFF", value, sizeof(value)) > 0 && value[0] == '1') {
            PresentationToggles::TurnBloomOff();
        }
        return true;
    }();
    (void)startOff;
    // F12 でブルームを切っている間は、どのシーンでも「オフ」にする（画面全体と物ごとのブルームの両方に効く）。
    if (PresentationToggles::IsBloomOff()) {
        IScene::BloomViewSettings off;
        off.view = 1;
        return off;
    }
    return currentScene_ ? currentScene_->GetBloomViewSettings() : IScene::BloomViewSettings{};
}

IScene::ArenaLookSettings SceneManager::GetArenaLookSettings()
{
    return currentScene_ ? currentScene_->GetArenaLookSettings() : IScene::ArenaLookSettings{};
}

void SceneManager::SetRenderProfile(const IScene::RenderProfile& profile)
{
    if (currentScene_) {
        currentScene_->SetRenderProfile(profile);
    }
}
