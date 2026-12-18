#include "game/weapon/CombatTypes.h"
#include "FixedTimestep.h"
#include "TitleScene.h"
#include "game/ui/SolidSprite.h"
#include "game/render/settings/ArenaLookConfig.h"
#include "GameScene.h"
#include "GameStartMode.h"
#include "StartupTrace.h"
#include "SkinCluster.h"
#include "TextRenderer.h"
#include "game/debug/MenuFlow.h"
#include "game/run/SurvivorHeroSave.h"
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/settings/UserSettings.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <fstream>
#include <thread>

namespace {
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
    menuMouse_ = input_->GetMousePosition();
    wchar_t test[8]{};
    // 1: デモの準備ができてから1秒後にゲームへ進む。2: タイトルを表示したらすぐ進む（デモ準備中の開始の確認用）。
    startupAutoTest_ = GetEnvironmentVariableW(L"MYENGINE_STARTUP_AUTOTEST", test, 8) > 0 && (test[0] == L'1' || test[0] == L'2');
    startupAutoTestEarly_ = startupAutoTest_ && test[0] == L'2';
    char asyncFlag[8]{};
    asyncStartup_ = !(GetEnvironmentVariableA("MYENGINE_ASYNC_STARTUP", asyncFlag, sizeof(asyncFlag)) == 1 && asyncFlag[0] == '0');
    engineReady_ = myEngine::SpriteCommon::GetInstance()->GetDxCommon()->ArePipelinesReady();
    fade_ = std::make_unique<Fade>();
    fade_->Initialize();
    fade_->Start(Fade::Status::FadeIn, 0.65f);
    const float w = static_cast<float>(myEngine::WinApp::kClientWidth);
    const float h = static_cast<float>(myEngine::WinApp::kClientHeight);
    backgroundVeil_ = gameplay::MakeSolidSprite({0.0f, 0.0f}, {w, h}, {0.004f, 0.009f, 0.016f, 0.42f});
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
    // 機体を選ぶ画面は、機体1台の形に板を約80枚使う（15台まで入る数）。
    menuKit_.Initialize(3000);
    heroSelect_.Preload(menuKit_);
    OpenMenu();
    QueueMenu();
}

void TitleScene::StartAssetPreloads()
{
    // 何度呼んでも同じ結果になる。GameはDirectXの初期化前にこれを呼び、ファイルのデコードを
    // デバイスやパイプラインの作成と並行させる。タイトルに戻ったときは何もしない。
    auto* textures = myEngine::TextureManager::GetInstance();
    // ゲームが依存するものだけを調べる。動的な文字や無関係なプロジェクト素材は調べない。
    for (const auto* path : {"resources/white512x512.png", "resources/skybox.dds", "resources/circle.png", "resources/fade.png",
                             "resources/gradationLine.png", "resources/wasd.png", "resources/dashGide.png", "resources/toTitle.png",
                             "resources/ui/salvage_orb.png", "resources/ui/soft_glow.png"}) {
        textures->PreloadTexture(path);
    }
    auto* models = myEngine::ModelManager::GetInstance();
    for (const auto* path : {"enemy3D.obj", "plane.obj", "player3D.obj", "jewelry.obj", "cube.obj",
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
        demo_ = std::make_unique<GameScene>();
        demo_->EnableTitleDemo();
        myEngine::StartupTrace::Mark("demo.initialize_begin");
        myEngine::StartupTrace::Flush();
    }
    if (demo_->InitializeStep()) {
        demoReady_ = true;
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
    LoadMenuSounds();
    // 文字を表示した最初のフレームから短くフェードインする。フェード中はデモを組み立てず、毎フレーム進める。
    phase_ = Phase::kFadeIn;
    blinkTimer_ = 0;
    fade_->Start(Fade::Status::FadeIn, 0.6f);
    myEngine::StartupTrace::Mark("title.shown");
    myEngine::StartupTrace::Flush();
}

void TitleScene::LoadMenuSounds()
{
    survivor::SpawnConfig config;
    std::string error;
    if (!survivor::LoadSpawnConfig(gameplay::survivorrun::ConfigPath(), config, error)) {
        return;
    }
    menuAudio_.InitializeCues(config.audio, {"ui_move", "ui_click", "ui_drop", "game_start"}, "title");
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

namespace {
/// @brief 後ろのデモの組み立てに、1フレームで使う時間（ミリ秒）。
constexpr int kDemoBuildMsPerFrame = 8;
} // namespace

void TitleScene::Update()
{
    constexpr float kDt = myEngine::kFixedStepSeconds;
    blinkTimer_ += kDt;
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
        // タイトルを表示したまま、裏でデモを組み立てる。題字やメニューがなめらかに動き続けるように、
        // 1フレーム（約16.7ms）に収まる分だけ進める。フェード中とゲームへ進むフェード中は組み立てない。
        if (phase_ == Phase::kMain) {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kDemoBuildMsPerFrame);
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
        UpdateMenu(kDt);
        if (startupAutoTest_ && (startupAutoTestEarly_ ? phase_ == Phase::kMain : demoReady_ && blinkTimer_ >= 1.0f)) {
            StartTransitionIfAvailable("TANK_SURVIVOR", 0.65f);
        }
    }
    if (demoReady_) {
        demoReveal_ = (std::min)(1.0f, demoReveal_ + kDt / 0.8f);
        if (!demoFrozen_) {
            demo_->Update();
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
    myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::BlendMode::Normal);
    // デモの準備ができるまでは不透明。できたら demoReveal_ に合わせて通常の濃さまで薄くする。
    const float demoVeil = !demoReady_ ? 1.0f : 0.0f;
    backgroundVeil_->SetColor({0.004f, 0.009f, 0.016f, 1.0f + (demoVeil - 1.0f) * demoReveal_});
    backgroundVeil_->Update();
    backgroundVeil_->Draw();
    titleShade_->Draw();
    if (titleTextNeonEffect_ && !loadingGame_ && !settings_.IsOpen() && !heroSelect_.IsOpen()) {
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
    if (!settings_.IsOpen() && !heroSelect_.IsOpen()) {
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
    if (demoReady_) {
        return demo_->GetArenaLookSettings();
    }
    ArenaLookSettings look = arenalook::Get();
    usersettings::ApplyLook(look);
    return look;
}

IScene::ScreenEffectState TitleScene::GetScreenEffectState() const
{
    if (demoReady_) {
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

bool TitleScene::OpenHeroSelect()
{
    survivor::SpawnConfig config;
    std::string error;
    if (!survivor::LoadSpawnConfig(gameplay::survivorrun::ConfigPath(), config, error)) {
        return false;
    }
    if (!config.heroes.heroSelect) {
        return false;
    }
    survivor::HeroSave save;
    survivor::LoadHeroSave(gameplay::survivorrun::kHeroSavePath, save, error);
    std::vector<survivor::HeroDefinition> heroes = config.heroes.heroes;
    std::erase_if(heroes, [&save](const survivor::HeroDefinition& hero) { return !survivor::IsHeroUnlocked(save, hero); });
    if (heroes.size() < 2) {
        return false;
    }
    // いつもの機体（start）を先頭に置き、前に遊んだ機体に合わせておく。
    std::stable_partition(heroes.begin(), heroes.end(), [&config](const survivor::HeroDefinition& hero) { return hero.key == config.heroes.start; });
    const auto& tank = config.glow.tank;
    const std::string& last = GameStartSession::GetHeroKey().empty() ? save.selected : GameStartSession::GetHeroKey();
    heroSelect_.Open(std::move(heroes), last, {tank.color[0], tank.color[1], tank.color[2], 1.0f});
    return true;
}

void TitleScene::OpenMenu()
{
    choosingTutorial_ = false;
    std::vector<gameplay::NeonMenu::Item> items{{"はじめる", ""}};
    menuActions_ = {MenuAction::Start};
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
        const auto result = settings_.Update(dt, in);
        if (settings_.Moved()) {
            menuAudio_.Play("ui_move");
        }
        if (!settings_.IsOpen()) {
            menuAudio_.Play("ui_drop");
        }
        if (result == gameplay::SettingsScreen::Result::ReplayTutorial) {
            GameStartSession::RequestTutorial();
            StartTransitionIfAvailable("TANK_SURVIVOR", 0.65f);
        }
        menuflow::SetScreen("settings", settings_.Describe());
        return;
    }
    if (heroSelect_.IsOpen()) {
        const auto result = heroSelect_.Update(dt, in);
        menuflow::SetScreen("hero", heroSelect_.GetKey());
        if (result == gameplay::HeroSelectScreen::Result::Picked) {
            GameStartSession::SetHeroKey(heroSelect_.GetKey());
            StartTransitionIfAvailable("TANK_SURVIVOR", 0.65f);
        } else if (result == gameplay::HeroSelectScreen::Result::Back) {
            OpenTutorialChoice();
        }
        return;
    }
    if (in.back) {
        if (menu_.IsArmed() || choosingTutorial_) {
            menuAudio_.Play("ui_drop");
        }
        menu_.Disarm();
        // 2択の画面では、もどるで最初の項目へ戻る。
        if (choosingTutorial_) {
            OpenMenu();
            return;
        }
    }
    const int picked = menu_.Update(dt, in);
    if (menu_.Moved()) {
        menuAudio_.Play("ui_move");
    }
    if (picked >= 0) {
        menuAudio_.Play("ui_click");
    }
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
        GameStartSession::SetHeroKey({});
        StartTransitionIfAvailable("TANK_SURVIVOR", 0.65f);
        break;
    case MenuAction::TutorialNo:
        if (!OpenHeroSelect()) {
            StartTransitionIfAvailable("TANK_SURVIVOR", 0.65f);
        }
        break;
    case MenuAction::Settings:
        settings_.Open(in, false);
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
    if (heroSelect_.IsOpen()) {
        heroSelect_.Queue(menuKit_);
        menuKit_.Hints({{{"W", "A", "S", "D"}, "L", "えらぶ"}, {{"Enter"}, "A", "出撃"}, {{"Esc"}, "B", "もどる"}}, padPrompt_);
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

bool TitleScene::StartTransitionIfAvailable(std::string_view name, float duration)
{
    if (!IsSceneAvailable(name) || phase_ == Phase::kFadeOut) {
        return false;
    }
    myEngine::StartupTrace::Mark("transition.request." + std::string(name));
    demoFrozen_ = true;
    nextSceneName_ = name;
    menuAudio_.Play("game_start");
    fade_->Start(Fade::Status::FadeOut, duration);
    phase_ = Phase::kFadeOut;
    return true;
}
