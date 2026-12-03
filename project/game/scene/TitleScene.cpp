#include "game/weapon/CombatTypes.h"
#include "FixedTimestep.h"
#include "TitleScene.h"
#include "game/render/settings/ArenaLookConfig.h"
#include "GameScene.h"
#include "GameStartMode.h"
#include "SceneManager.h"
#include "StartupTrace.h"
#include "SkinCluster.h"
#include "TextRenderer.h"
#include "game/run/TankSubmissionValidation.h"
#include "game/debug/MenuFlow.h"
#include "game/settings/UserSettings.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <fstream>
#include <thread>

namespace {
/// @brief 遠征の入口を出すか（計画書 p11 の D2：隠す。コードは残す）。MYENGINE_SHOW_EXPEDITION=1 で戻せる。
bool ExpeditionEntryVisible()
{
    wchar_t flag[4]{};
    static const bool visible = GetEnvironmentVariableW(L"MYENGINE_SHOW_EXPEDITION", flag, 4) > 0 && flag[0] == L'1';
    return visible;
}

// 非表示ワールドの初期化中にフォントを登録すると、古いラベルが無効になることがある。
// Gameがタイトルの描画パスを記録し始める前に、テクスチャの作り直しを済ませる。
void PrepareLabels(std::initializer_list<myEngine::TextLabel*> labels)
{
    for (auto* label : labels) {
        if (label) {
            const bool hadSprite = label->GetSprite() != nullptr;
            const auto size = hadSprite ? label->GetSprite()->GetSize() : myEngine::Vector2{};
            label->PrepareForDraw();
            // フォント登録後に作り直しても、タイトルに合わせた範囲は保つ必要がある。
            if (hadSprite && label->GetSprite()) {
                label->GetSprite()->SetSize(size);
            }
        }
    }
}
} // namespace

TitleScene::TitleScene() = default;
TitleScene::~TitleScene() = default;

void TitleScene::Initialize()
{
    myEngine::StartupTrace::Scope startupScope("TitleScene.Initialize");
    input_ = myEngine::Input::GetInstance();
    myEngine::Object3dCommon::GetInstance()->SetDefaultCamera(nullptr);
    myEngine::Object3dCommon::GetInstance()->SetDebugDefaultCamera(nullptr);
    finished_ = false;
    demoFrozen_ = false;
    nextSceneName_.clear();
    phase_ = Phase::kFadeIn;
    blinkTimer_ = 0;
    capturedStages_ = 0;
    menuMouse_ = input_->GetMousePosition();
    wchar_t test[8]{};
    autoTest_ = GetEnvironmentVariableW(L"MYENGINE_TITLE_AUTOTEST", test, 8) > 0 && test[0] == L'1';
    // 1: デモの準備ができてから1秒後にゲームへ進む。2: タイトルを表示したらすぐ進む（デモ準備中の開始の確認用）。
    startupAutoTest_ = GetEnvironmentVariableW(L"MYENGINE_STARTUP_AUTOTEST", test, 8) > 0 && (test[0] == L'1' || test[0] == L'2');
    startupAutoTestEarly_ = startupAutoTest_ && test[0] == L'2';
    expeditionDemo_ = autoTest_ || tanksubmission::Enabled();
    if (autoTest_) {
        std::filesystem::create_directories("generated/title_demo");
        std::ofstream("generated/title_demo/validation.json") << "{\"completed\":false}\n";
    }
    char asyncFlag[8]{};
    asyncStartup_ = !(GetEnvironmentVariableA("MYENGINE_ASYNC_STARTUP", asyncFlag, sizeof(asyncFlag)) == 1 && asyncFlag[0] == '0');
    engineReady_ = myEngine::SpriteCommon::GetInstance()->GetDxCommon()->ArePipelinesReady();
    stageSamples_ = {};
    fade_ = std::make_unique<Fade>();
    fade_->Initialize();
    fade_->Start(Fade::Status::FadeIn, 0.65f);
    const float w = static_cast<float>(myEngine::WinApp::kClientWidth);
    const float h = static_cast<float>(myEngine::WinApp::kClientHeight);
    backgroundVeil_ = std::make_unique<myEngine::Sprite>();
    backgroundVeil_->Initialize(myEngine::SpriteCommon::GetInstance(), "resources/white512x512.png");
    backgroundVeil_->SetPosition({0, 0});
    backgroundVeil_->SetSize({w, h});
    backgroundVeil_->SetColor({0.004f, 0.009f, 0.016f, 0.42f});
    backgroundVeil_->Update();
    titleShade_ = std::make_unique<myEngine::Sprite>();
    titleShade_->Initialize(myEngine::SpriteCommon::GetInstance(), "resources/endless_ui/shade_title.png");
    titleShade_->SetPosition({0, 0});
    titleShade_->SetSize({w, h});
    titleShade_->SetColor({0.0015f, 0.0015f, 0.0024f, 1});
    titleShade_->Update();
    StartAssetPreloads();
    // デモの準備を待たずにタイトルを出すため、文字はここで作る。
    CreateLabels();
    demoReady_ = false;
    revealed_ = false;
    titleShown_ = false;
    demoReveal_ = 0;
    if (!asyncStartup_) {
        while (!demoReady_) {
            if (!InitializeDemoStep()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        revealed_ = true;
    }
}

void TitleScene::CreateLabels()
{
    // デモ（GameplayHud::ApplyGameTextAppearance）が gameVisuals.json の既定で適用するのと同じ字形。
    // 先に同じ値を入れておけば、後でデモが適用しても何も変わらず、表示中の文字が別の字形へ切り替わらない。
    // 設定が違っていた場合も、Updateの PrepareLabels が新しい字形で作り直す。
    myEngine::TextFontOverride fontOverride{};
    fontOverride.enabled = true;
    fontOverride.fontFamily = "Zen Maru Gothic";
    fontOverride.fontPath = "resources/fonts/ZenMaruGothic-Bold.ttf";
    fontOverride.fontWeight = 700;
    fontOverride.overrideOutline = true;
    myEngine::TextRenderer::GetInstance()->SetFontOverride(fontOverride);

    const float w = static_cast<float>(myEngine::WinApp::kClientWidth);
    const auto label = [](const std::string& text, float size, myEngine::Vector2 position, const myEngine::Vector4& color,
                          bool rounded = false) {
        myEngine::TextStyle style{};
        style.fontFamily = rounded ? "Zen Maru Gothic" : "Meiryo";
        if (rounded) {
            style.fontPath = "resources/fonts/ZenMaruGothic-Bold.ttf";
        }
        style.fontSize = size;
        style.fontWeight = rounded ? 700 : 400;
        style.color = color;
        style.outlineThickness = 0;
        style.padding = 8;
        auto result = std::make_unique<myEngine::TextLabel>();
        result->Initialize(myEngine::SpriteCommon::GetInstance(), text, style);
        result->SetAnchorPoint({0.5f, 0.5f});
        result->SetPosition(position);
        return result;
    };
    // 題は左上（モックの位置）。
    title_ = label("たたかうせんしゃ", 105, {76.8f - 8.0f, 154.0f}, {0.89f, 1, 0.94f, 1}, true);
    title_->SetAnchorPoint({0.0f, 0.5f});
    title_->SetPosition({76.8f - 8.0f, 154.0f});
    demoCaption_ = label(" ", 13, {w - 130, 30}, {0.47f, 0.62f, 0.67f, 1});
    menuKit_.Initialize(400);
    OpenMenu();
    QueueMenu();
    if (tanksubmission::Enabled()) {
        ++tanksubmission::state.titles;
        tanksubmission::state.returned = tanksubmission::state.titles == 2;
        tanksubmission::state.screens["title"] =
            nlohmann::json::array({title_->GetText(), "はじめる", "おわる"});
        tanksubmission::Write();
    }
}

void TitleScene::StartAssetPreloads()
{
    // 何度呼んでも同じ結果になる。GameはDirectXの初期化前にこれを呼び、ファイルのデコードを
    // デバイスやパイプラインの作成と並行させる。タイトルに戻ったときは何もしない。
    auto* textures = myEngine::TextureManager::GetInstance();
    // ゲームが依存するものだけを調べる。動的な文字や無関係なプロジェクト素材は調べない。
    for (const auto* path :
         {"resources/white512x512.png", "resources/skybox.dds", "resources/circle.png", "resources/fade.png", "resources/gradationLine.png",
          "resources/wasd.png", "resources/dashGide.png", "resources/toTitle.png", "resources/ui/salvage_orb.png"}) {
        textures->PreloadTexture(path);
    }
    auto* models = myEngine::ModelManager::GetInstance();
    for (const auto* path : {"ground.obj", "enemy3D.obj", "plane.obj", "player3D.obj", "bloomBlock.obj", "jewelry.obj", "cube.obj",
                             "cubeDamage.obj", "playerHPBarGreenLong.obj", "playerHPBarLong.obj", "expTriangle.obj", "expBlock.obj"}) {
        models->PreloadObjModel(path);
    }
    myEngine::SkinnedModel::PreloadAsset("resources/models/neon_hologram/AvatarSample_B.glb");
}

bool TitleScene::InitializeDemoStep()
{
    myEngine::ModelManager::GetInstance()->PumpPreloads();
    if (!myEngine::ModelManager::GetInstance()->ArePreloadsReady() || !myEngine::TextureManager::GetInstance()->ArePreloadsReady()) {
        return false;
    }
    if (!demo_) {
        // 後ろは本番の場面（計画書 p11 の R1）：無限の場を、戦車が自動で戦う。
        demo_ = std::make_unique<GameScene>(expeditionDemo_ ? gameplay::RunMode::Expedition : gameplay::RunMode::Survivor);
        demo_->EnableTitleDemo();
        myEngine::StartupTrace::Mark("demo.initialize_begin");
        myEngine::StartupTrace::Flush();
    }
    if (demo_->InitializeStep()) {
        demoReady_ = true;
        stageSamples_[0].build = demo_->GetTitleDemoBuild().dump();
        // タイトルは既に出ている。デモは暗幕を薄くして後ろから見せる（DrawAfterPostEffect3D）。
        demoReveal_ = 0;
        blinkTimer_ = 0;
        myEngine::StartupTrace::Mark("title.demo_ready");
        myEngine::StartupTrace::Flush();
    }
    return true;
}

void TitleScene::ShowTitle()
{
    if (!titleTextNeonEffect_) {
        NeonTextEffectStyle neon{};
        neon.enabled = true;
        neon.glowColor = {0.18f, 1, 0.56f, 1};
        neon.sourceBrightness = 1.55f;
        neon.threshold = 0;
        neon.innerIntensity = 0.48f;
        neon.outerIntensity = 0.22f;
        titleTextNeonEffect_ = std::make_unique<NeonTextEffect>();
        titleTextNeonEffect_->Initialize(myEngine::Object3dCommon::GetInstance()->GetDxCommon(),
                                         myEngine::Object3dCommon::GetInstance()->GetSrvManager());
        titleTextNeonEffect_->SetStyle(neon);
    }
    titleShown_ = true;
    // 文字を表示した最初のフレームから短くフェードインする。フェード中はデモを組み立てず、毎フレーム進める。
    phase_ = Phase::kFadeIn;
    blinkTimer_ = 0;
    fade_->Start(Fade::Status::FadeIn, 0.3f);
    myEngine::StartupTrace::Mark("title.shown");
    myEngine::StartupTrace::Flush();
}

void TitleScene::PrepareForTransition()
{
    // 次のワールドを初期化する前に、シミュレーションのコールバックとカメラを切り離す。
    // 画面は既に黒くフェードしているので黒いまま保ち、小さな静止した読み込み表示だけを出して、
    // デモなしでタイトルが再び表示されることがないようにする。
    demo_.reset();
    demoReady_ = false;
    loadingGame_ = true;
    myEngine::Object3dCommon::GetInstance()->SetDefaultCamera(nullptr);
    myEngine::Object3dCommon::GetInstance()->SetDebugDefaultCamera(nullptr);
    demoCaption_->SetText("準備しています…");
    demoCaption_->SetAnchorPoint({1.0f, 1.0f});
    demoCaption_->SetPosition(
        {static_cast<float>(myEngine::WinApp::kClientWidth) - 28, static_cast<float>(myEngine::WinApp::kClientHeight) - 24});
}

void TitleScene::Update()
{
    constexpr float dt = myEngine::kFixedStepSeconds;
    blinkTimer_ += dt;
    if (asyncStartup_ && titleFrames_++ > 0) {
        myEngine::TextureManager::GetInstance()->PumpPreloads();
    }
    if (loadingGame_) {
        PrepareLabels({demoCaption_.get()});
        return;
    }
    if (!titleShown_) {
        // 文字の発光とポスト処理に使うパイプラインがそろうまでは、黒い簡易描画のまま待つ。
        if (!engineReady_) {
            return;
        }
        ShowTitle();
    }
    if (!demoReady_) {
        // タイトルを表示したまま、裏でデモを組み立てる。1ステップが重いこともあるので、
        // 1フレームあたり約50msまでまとめて進める。フェード中とゲームへ進むフェード中は組み立てない。
        if (phase_ == Phase::kMain) {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(50);
            while (!demoReady_ && std::chrono::steady_clock::now() < deadline) {
                if (!InitializeDemoStep()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            }
        }
    } else {
        demo_->FlushTitleDemoCapture();
    }
    // 決定入力はバックグラウンドのシミュレーションより前に判定する。そのため
    // 最初の入力でデモ内の射撃・移動・報酬の選択が起こることはない。
    if (phase_ != Phase::kFadeOut) {
        UpdateMenu(dt);
        if (autoTest_ && demoReady_ && capturedStages_ == 15 && demo_->GetTitleDemoStatus().totalSeconds >= 81.0f) {
            StartTransitionIfAvailable("TANK_EXPEDITION", 0.65f);
        }
        if (startupAutoTest_ && (startupAutoTestEarly_ ? phase_ == Phase::kMain : demoReady_ && blinkTimer_ >= 1.0f)) {
            StartTransitionIfAvailable("TANK_EXPEDITION", 0.65f);
        }
        if (tanksubmission::Enabled()) {
            if (demoReady_ && !submissionCaptured_ && blinkTimer_ >= 0.8f) {
                demo_->RequestTitleDemoCapture("submission_title_" + std::to_string(tanksubmission::state.titles));
                submissionCaptured_ = true;
            }
            if (demoReady_ && blinkTimer_ >= 1.5f) {
                StartTransitionIfAvailable("TANK_EXPEDITION", 0.65f);
            }
        }
    }
    if (demoReady_) {
        demoReveal_ = (std::min)(1.0f, demoReveal_ + dt / 0.8f);
        const auto before = demo_->GetTitleDemoStatus();
        // ゲームが次の固定シーンを復元する前に、一時的なエフェクトをキャプチャする。
        // 6秒時点の静止画1枚だけでは、Overdriveの発動を証明できない。
        if (autoTest_) {
            const auto combat = demo_->GetTitleDemoBuild();
            maxObservedBurstAge_ = (std::max)(maxObservedBurstAge_, combat.value("oldestBurstAge", 0.0f));
            auto& observed = stageSamples_[before.stage];
            observed.maxHomingTurnRate = (std::max)(observed.maxHomingTurnRate, combat.value("homingTurnRate", 0.0f));
            observed.maxDashExplosionsEmitted = (std::max)(observed.maxDashExplosionsEmitted, combat.value("dashExplosionsEmitted", 0u));
            observed.wallBouncesObserved = (std::max)(observed.wallBouncesObserved, combat.value("wallBouncesObserved", uint64_t{0}));
            observed.actorPiercesObserved = (std::max)(observed.actorPiercesObserved, combat.value("actorPiercesObserved", uint64_t{0}));
            observed.splitChildrenObserved = (std::max)(observed.splitChildrenObserved, combat.value("splitChildrenObserved", uint64_t{0}));
        }
        if (!demoFrozen_) {
            demo_->Update();
        }
        const auto& status = demo_->GetTitleDemoStatus();
        if (autoTest_ && status.stage == 0 && status.stageSeconds > 19.85f && !capturedSceneFadeOut_) {
            demo_->RequestTitleDemoCapture("scene_fade_out");
            capturedSceneFadeOut_ = true;
        }
        if (autoTest_ && status.stage == 1 && status.stageSeconds < 0.10f && !capturedSceneFadeIn_) {
            demo_->RequestTitleDemoCapture("scene_fade_in");
            capturedSceneFadeIn_ = true;
        }
        auto& sample = stageSamples_[before.stage];
        sample.shots += (std::max)(0, status.shots - before.shots);
        sample.kills += (std::max)(0, status.kills - before.kills);
        sample.dashes += (std::max)(0, status.dashes - before.dashes);
        if (stageSamples_[status.stage].build.empty()) {
            stageSamples_[status.stage].build = demo_->GetTitleDemoBuild().dump();
        }
        if (autoTest_ && status.stageSeconds >= 6 && !(capturedStages_ & (1u << status.stage))) {
            demo_->RequestTitleDemoCapture("stage_" + std::to_string(status.stage));
            capturedStages_ |= 1u << status.stage;
            WriteDemoValidation(false);
        }
    }
    QueueMenu();
    if (demoReady_) {
        std::string shot;
        if (menuflow::TakeShot(shot)) {
            demo_->RequestTitleDemoCapture(shot);
        }
    }
    if (phase_ == Phase::kFadeIn || phase_ == Phase::kFadeOut) {
        fade_->Update();
        if (fade_->IsFinished()) {
            if (phase_ == Phase::kFadeIn) {
                phase_ = Phase::kMain;
            } else {
                finished_ = true;
                if (autoTest_ && demoReady_) {
                    WriteDemoValidation(true);
                }
            }
        }
    }
    PrepareLabels({title_.get(), demoCaption_.get()});
}

void TitleScene::Draw()
{
    if (demoReady_) {
        demo_->Draw();
    }
}

void TitleScene::DrawShadow()
{
    if (demoReady_) {
        demo_->DrawShadow();
    }
}

void TitleScene::DrawPostEffect3D()
{
    if (demoReady_) {
        demo_->DrawPostEffect3D();
    }
}

void TitleScene::DrawAfterPostEffect3D()
{
    // 暗くするのはゲームの背景だけ。文字の発光と鮮明な元の字形の両方がこの幕に従うため、
    // 動く壁や一斉射撃でメニューのラベルが白飛びすることはない。
    myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::kNormal);
    // デモの準備ができるまでは不透明。できたら demoReveal_ に合わせて通常の濃さまで薄くする。
    const float demoVeil = !demoReady_ ? 1.0f : expeditionDemo_ ? 0.42f + 0.58f * demo_->GetTitleDemoFade() : 0.0f;
    backgroundVeil_->SetColor({0.004f, 0.009f, 0.016f, 1.0f + (demoVeil - 1.0f) * demoReveal_});
    backgroundVeil_->Update();
    backgroundVeil_->Draw();
    titleShade_->Draw();
    if (titleTextNeonEffect_ && !loadingGame_ && !settings_.IsOpen()) {
        titleTextNeonEffect_->DrawBloom({title_.get()});
    }
}

void TitleScene::DrawSprite()
{
    // タイトルの表示を始めたフレームは、まだ簡易経路（発光・ポスト処理なし）で記録される。
    // 最初に見える文字から最終的な見た目になるよう、そのフレームは黒のままにする。
    if (!title_ || !revealed_) {
        revealed_ = titleShown_ || loadingGame_;
        return;
    }
    if (loadingGame_) {
        demoCaption_->Draw();
        return;
    }
    if (!settings_.IsOpen()) {
        title_->Draw();
    }
    menuKit_.Draw();
    demoCaption_->Draw();
    if (titleShown_ || phase_ == Phase::kFadeOut) {
        fade_->Draw();
    }
}

void TitleScene::RecordDeveloperFrame(myEngine::DirectXCommon&)
{
    if (demoReady_) {
        demo_->CopyTitleDemoCapture(); // CRT合成後の最終バックバッファ。
    }
}

IScene::ArenaLookSettings TitleScene::GetArenaLookSettings() const
{
    // 本番と同じ見た目（走査線・残像・にじみの設定）にする。
    if (demoReady_ && !expeditionDemo_) {
        return demo_->GetArenaLookSettings();
    }
    ArenaLookSettings look = arenalook::Get();
    usersettings::ApplyLook(look);
    return look;
}

IScene::ScreenEffectState TitleScene::GetScreenEffectState() const
{
    if (demoReady_ && !expeditionDemo_) {
        ScreenEffectState live = demo_->GetScreenEffectState();
        live.suppressPostEffectDebugUi = true;
        return live;
    }
    ScreenEffectState state{};
    state.active = true;
    state.suppressOutlines = true;
    state.suppressPostEffectDebugUi = true;
    state.param.gaussianIntensity = 0.88f;
    state.param.isGrayscale = 0.28f;
    state.param.exposure = -0.22f;
    state.param.vignetteIntensity = 0.30f;
    state.param.vignetteScale = 1.2f;
    return state;
}

void TitleScene::OpenTutorialChoice()
{
    choosingTutorial_ = true;
    menuActions_ = {MenuAction::TutorialYes, MenuAction::TutorialNo};
    menu_.Open({{"チュートリアルをする", ""}, {"チュートリアルをしない", ""}}, 294.4f, 76.8f, usersettings::Get().tutorialDone ? 1 : 0);
}

void TitleScene::OpenMenu()
{
    choosingTutorial_ = false;
    std::vector<gameplay::NeonMenu::Item> items{{"はじめる", ""}};
    menuActions_ = {MenuAction::Start};
    if (ExpeditionEntryVisible() && IsSceneAvailable("TANK_EXPEDITION")) {
        items.push_back({"遠征", ""});
        menuActions_.push_back(MenuAction::Expedition);
    }
    items.push_back({"設定", ""});
    menuActions_.push_back(MenuAction::Settings);
    items.push_back({"おわる", "もう一度きめると、おわる"});
    menuActions_.push_back(MenuAction::Quit);
    menu_.Open(std::move(items), 294.4f);
}

void TitleScene::UpdateMenu(float dt)
{
    const gameplay::MenuInput in = gameplay::ReadMenuInput(*input_, menuMouse_);
    padPrompt_ = in.pad;
    if (!titleShown_) {
        return;
    }
    if (settings_.IsOpen()) {
        if (settings_.Update(dt, in) == gameplay::SettingsScreen::Result::ReplayTutorial) {
            GameStartSession::RequestTutorial();
            StartTransitionIfAvailable("TANK_SURVIVOR", 0.65f);
        }
        menuflow::SetScreen("settings", settings_.Describe());
        return;
    }
    if (in.back) {
        menu_.Disarm();
        // 2択の画面では、もどるで最初の項目へ戻る。
        if (choosingTutorial_) {
            OpenMenu();
            return;
        }
    }
    const int picked = menu_.Update(dt, in);
    menuflow::SetScreen(choosingTutorial_ ? "start" : "title",
                        std::to_string(menu_.GetSelected()) + (menu_.IsArmed() ? "!" : "") + (in.pad ? "p" : "k") + (demoReady_ ? "r" : ""));
    if (picked < 0) {
        return;
    }
    switch (menuActions_[static_cast<size_t>(picked)]) {
    case MenuAction::Start:
        OpenTutorialChoice();
        break;
    case MenuAction::TutorialYes:
        GameStartSession::RequestTutorial();
        StartTransitionIfAvailable("TANK_SURVIVOR", 0.65f);
        break;
    case MenuAction::TutorialNo:
        StartTransitionIfAvailable("TANK_SURVIVOR", 0.65f);
        break;
    case MenuAction::Settings:
        settings_.Open(in, false);
        break;
    case MenuAction::Expedition:
        StartTransitionIfAvailable("TANK_EXPEDITION", 0.65f);
        break;
    case MenuAction::Quit:
        menuflow::SetScreen("quit");
        PostQuitMessage(0);
        break;
    }
}

void TitleScene::QueueMenu()
{
    menuKit_.Begin();
    if (settings_.IsOpen()) {
        settings_.Queue(menuKit_);
        menuKit_.End();
        return;
    }
    menu_.Queue(menuKit_);
    if (choosingTutorial_) {
        menuKit_.Hints({{{"W", "S"}, "L", "えらぶ"}, {{"Enter"}, "A", "きめる"}, {{"Esc"}, "B", "もどる"}}, padPrompt_);
    } else {
        menuKit_.Hints({{{"W", "S"}, "L", "えらぶ"}, {{"Enter"}, "A", "きめる"}}, padPrompt_);
    }
    menuKit_.End();
}

bool TitleScene::IsSceneAvailable(std::string_view name) const
{
    return SceneManager::GetInstance()->ContainsScene(name);
}

bool TitleScene::StartTransitionIfAvailable(std::string_view name, float duration)
{
    if (!IsSceneAvailable(name) || phase_ == Phase::kFadeOut) {
        return false;
    }
    myEngine::StartupTrace::Mark("transition.request." + std::string(name));
    demoFrozen_ = true;
    frozenAt_ = demoReady_ ? demo_->GetTitleDemoStatus().totalSeconds : 0;
    nextSceneName_ = name;
    if (name == "TANK_EXPEDITION") {
        GameStartSession::SetMode(GameStartMode::Normal);
    }
    fade_->Start(Fade::Status::FadeOut, duration);
    phase_ = Phase::kFadeOut;
    return true;
}

void TitleScene::WriteDemoValidation(bool fadeComplete)
{
    const auto& s = demo_->GetTitleDemoStatus();
    std::ofstream report("generated/title_demo/validation.json");
    report << "{\"completed\":false,\"testMode\":true,\"fixedSeed\":20260925,\"stagesVisited\":" << s.stagesVisitedMask
           << ",\"sceneFadeCaptured\":" << (capturedSceneFadeOut_ && capturedSceneFadeIn_ ? "true" : "false")
           << ",\"maxBurstAge\":" << maxObservedBurstAge_ << ",\"capturedStages\":" << capturedStages_ << ",\"seconds\":" << s.totalSeconds
           << ",\"projectileEmissionSamples\":" << s.shots << ",\"dashes\":" << s.dashes << ",\"kills\":" << s.kills
           << ",\"rewards\":" << s.rewards << ",\"routes\":" << s.routes << ",\"maxPlayerBullets\":" << s.maxPlayerBullets
           << ",\"fadeComplete\":" << (fadeComplete ? "true" : "false")
           << ",\"demoFrozenDuringFade\":" << (demoFrozen_ && s.totalSeconds == frozenAt_ ? "true" : "false")
           << ",\"transitionRequested\":\"" << nextSceneName_ << "\",\"stageSamples\":[";
    for (size_t i = 0; i < stageSamples_.size(); ++i) {
        const auto& sample = stageSamples_[i];
        report << (i ? "," : "") << "{\"build\":" << (sample.build.empty() ? "{}" : sample.build)
               << ",\"projectileEmissionSamples\":" << sample.shots << ",\"kills\":" << sample.kills << ",\"dashes\":" << sample.dashes
               << ",\"maxHomingTurnRate\":" << sample.maxHomingTurnRate
               << ",\"maxDashExplosionsEmitted\":" << sample.maxDashExplosionsEmitted
               << ",\"wallBouncesObserved\":" << sample.wallBouncesObserved << ",\"actorPiercesObserved\":" << sample.actorPiercesObserved
               << ",\"splitChildrenObserved\":" << sample.splitChildrenObserved << "}";
    }
    report << "]}\n";
}
