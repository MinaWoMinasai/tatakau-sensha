#include "game/run/session/SurvivorRunController.h"
#include "game/editor/SurvivorHeroTable.h"
#include "game/editor/SurvivorTuningPanel.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include "game/debug/MenuFlow.h"
#include "game/settings/UserSettings.h"
#include "game/player/TankRunModifiers.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include "RuntimeProfiler.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>

// 育つ戦車の試作の進行の中心（初期化・毎フレームの更新・調整パネル・画面の上の表示）。
// 湧き方は SurvivorRunSpawns.cpp、部品と3択は SurvivorRunLoadout.cpp、結果画面は SurvivorRunResult.cpp、
// 自動確認は SurvivorRunAutoTest.cpp に分けてある。

namespace gameplay {

using namespace survivorrun;

void SurvivorRunController::Initialize()
{
    // 遠征と同じ自機にする（遠征も ArenaRunController の初期化で改造の倍率を有効にしている）。
    TankRunModifiers modifiers{};
    modifiers.enabled = true;
    modifiers.survivor = true;
    world_.resources.player_->SetRunModifiers(modifiers);
    world_.presentation.showPostProfileOverlay_ = false;
    world_.presentation.showLevelEditorPreview_ = false;
    world_.presentation.showGameDebugConsole_ = false;
    world_.runVisualSettings->InitializeTankRunVisuals();

    // 湧き方の設定と、敵戦車の性能（遠征と同じ制作カタログ）を読む。読めなければ既定値で続ける。
    std::string error;
    if (!survivor::LoadSpawnConfig(ConfigPath(), config_, error)) {
        OutputDebugStringA(("[Survivor] " + error + "\n").c_str());
    }
    fileExitOpenSeconds_ = config_.exitOpenSeconds;
    fileRivalEnabled_ = config_.rival.enabled;
    fileHeroStart_ = config_.heroes.start;
    // MYENGINE_SURVIVOR_WEAPONS=0：武器の枠を使わず、これまでの育つ戦車の試作（3択・レベル・形態の進化）で遊ぶ。
    wchar_t weaponsSwitch[4]{};
    if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_WEAPONS", weaponsSwitch, 4) > 0) {
        config_.weaponsEnabled = weaponsSwitch[0] != L'0';
    }
    // MYENGINE_SURVIVOR_HEROES=0：機体を使わず、武器3つの枠の遊び方（計画書 p3）で遊ぶ。
    wchar_t heroesSwitch[4]{};
    if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_HEROES", heroesSwitch, 4) > 0) {
        config_.heroes.enabled = heroesSwitch[0] != L'0';
    }
    // MYENGINE_SURVIVOR_HERO=キー：出撃する機体を設定の start から替える（K6 で拠点の選ぶ画面にするまでの確認用）。
    wchar_t heroKey[32]{};
    if (const DWORD heroLength = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_HERO", heroKey, 32); heroLength > 0 && heroLength < 32) {
        config_.heroes.start.clear();
        for (DWORD i = 0; i < heroLength; ++i) {
            config_.heroes.start.push_back(static_cast<char>(heroKey[i]));
        }
        // 古い鍵も当面は受け付ける（CanonicalHeroKey）。
        config_.heroes.start = survivor::CanonicalHeroKey(config_.heroes.start);
        heroStartFromEnv_ = true;
    }
    world_.presentation.heroAbilityReady_.fill(-1.0f);
    world_.presentation.heroUltimateRatio_ = -1.0f;
    // 武器の枠を使う遊び方では、ステージ1の宿敵は出さず、exitOpenSeconds 耐えたら出口を開く（計画書 p3 の G3）。
    if (config_.weaponsEnabled) {
        config_.rival.enabled = false;
    }
    tankcontent::Catalog content = tankcontent::DefaultCatalog();
    if (tankcontent::LoadCatalog(kContentPath, content, error)) {
        world_.resources.enemyManager_->SetExpeditionContent(content);
    }

    // レベルデータが置いた敵と出現領域を片付け、宿敵も出さない。
    world_.resources.enemy_->SetRunEncounterEnabled(false);
    world_.resources.enemyManager_->ClearRunActors();
    world_.resources.bulletManager_->ClearAll();

    // 試作用の広い部屋に差し替え、自機とカメラを中央に置く。カメラは CombatFramePipeline が自機を追い、
    // 部屋の外枠（ArenaBounds）からはみ出さないように止める。
    if (!world_.resources.stage_->LoadRunMap(config_.arenaMap.c_str())) {
        OutputDebugStringA("[Survivor] arena map could not be loaded\n");
    }
    world_.presentation.stagePostCacheValid_ = false;
    world_.resources.player_->ResetRunRoomState(kPlayerStart);
    // 試作では熱とシールドを基本で持つ。シールドの上限は最大HPに合わせて変わる。
    Player::ShieldConfig shield{};
    // 武器の枠を使う遊び方では、全周のシールドの代わりにバリアとスタミナを使う（X3）。ダッシュもなくす（後でシールド枠の装備にする）。
    shield.enabled = !config_.weaponsEnabled;
    shield.maxHpRatio = config_.shieldMaxHpRatio;
    shield.regenDelay = config_.shieldRegenDelay;
    shield.regenPerSecond = config_.shieldRegenPerSecond;
    world_.resources.player_->ConfigureSurvivorResources(config_.heat, shield);
    world_.resources.player_->SetShiftDashEnabled(!config_.weaponsEnabled);
    world_.resources.player_->SetRightClickDashEnabled(!config_.weaponsEnabled);
    barrierStamina_ = config_.barrier.staminaMax;
    world_.presentation.playerStaminaRatio_ = config_.weaponsEnabled ? 1.0f : -1.0f;
    world_.presentation.playerStaminaExhausted_ = false;
    world_.resources.camera->SetTranslate({kPlayerStart.x, kPlayerStart.y, world_.resources.camera->GetTranslate().z});
    world_.resources.camera->Update();

    // 自機が倒した敵は、経験値を直接渡さずに欠片を落とす。コールバックは衝突処理の途中から呼ばれるので、欠片の列に足すだけにする。
    ConfigurePickups();
    // 大五角は宝箱：倒すと、まだ持っていないレリックの2択を1つ貯める（D4）。全部持っていれば、軽い部品の出ない3択を1つ貯める。
    ExpEnemy::SetPlayerExpDropCallback([this](const ExpEnemy& enemy, uint32_t value) {
        // チュートリアルの敵は何も落とさない（欠片の段は、決めた場所に置く。必殺技の段で拾えない欠片を残さない。計画書 p12 の U2）。
        if (tutorialStep_ >= 0) {
            return;
        }
        // 機体の遊び方では、欠片の量は倒した敵の種類ごとのレベルポイント（H2）。
        if (HeroMode()) {
            value = static_cast<uint32_t>((std::max)(0, WavePoints(enemy)));
            OnHeroKill();
            // パーク「連鎖の冷却」：倒すたびに、技の待ち時間を縮める。
            if (HasPerk(survivor::PerkId::KillCooldown)) {
                for (float& cooldown : abilityCooldown_) {
                    cooldown = (std::max)(0.0f, cooldown - PerkValue(survivor::PerkId::KillCooldown));
                }
            }
        }
        pickups_.Drop(enemy.GetWorldPosition(), value, random_);
        expDropped_ += static_cast<int>(value);
        // 途中の回復（計画書 p8 の F5）：まれにスパナ、中ボスは必ず。
        DropHealPickup(enemy);
        // 機体の遊び方では、お金（欠片）のほかは落とさない（計画書 p4 の H7）。
        if (WeaponMode() && !HeroMode()) {
            DropLoot(enemy);
        }
        if (!WeaponMode() && enemy.GetType() == ExpEnemyType::Pentagon && enemy.GetSizeScale() > 1.5f) {
            const int owned = static_cast<int>(std::count(relics_.begin(), relics_.end(), true));
            if (owned + pendingRelics_ < static_cast<int>(survivor::kRelicCount)) {
                ++pendingRelics_;
                return;
            }
            ++pendingChoices_;
            ++pendingPremium_;
            ++premiumTotal_;
            premiumGained_ = true;
            pendingSince_.push_back(elapsed_);
        }
    });

    nextSwarm_ = config_.swarm.from;
    ResetGrowth();
    growthSpawned_ = 0;
    growthAliveMax_ = 0;
    surgesStarted_ = 0;
    nextTank_ = config_.tanks.from;
    nextBigPentagon_ = config_.bigPentagon.from;
    timelineNext_ = 0;
    ringWarning_.at = -1.0f;
    midBosses_.clear();
    healPickups_.clear();
    hasLastPlayerPosition_ = false;
    playerVelocity_ = {};
    spawnSectors_ = {};
    separationDeepPairs_ = 0;
    separationDeepPairsMax_ = 0;

    myEngine::TextStyle style{};
    style.fontFamily = "Meiryo";
    style.fontSize = 22;
    style.color = {0.82f, 0.97f, 1.0f, 1.0f};
    style.outlineThickness = 0;
    style.padding = 4;
    hudText_ = std::make_unique<myEngine::TextLabel>();
    hudText_->Initialize(myEngine::SpriteCommon::GetInstance(), " ", style);
    hudText_->SetPosition({24.0f, 16.0f});
    auto bar = [](const myEngine::Vector2& position, const myEngine::Vector2& size, const myEngine::Vector4& color) {
        auto sprite = std::make_unique<myEngine::Sprite>();
        sprite->Initialize(myEngine::SpriteCommon::GetInstance(), "resources/white512x512.png");
        sprite->SetPosition(position);
        sprite->SetSize(size);
        sprite->SetColor(color);
        sprite->Update();
        return sprite;
    };
    // 画面の上端の経験値のゲージ。
    expTrack_ = bar({0.0f, 0.0f}, {static_cast<float>(myEngine::WinApp::kClientWidth), 8.0f}, {0.05f, 0.09f, 0.12f, 0.85f});
    expFill_ = bar({0.0f, 0.0f}, {0.0f, 8.0f}, {0.35f, 1.0f, 0.78f, 1.0f});
    style.fontSize = 26;
    style.color = {1.0f, 0.86f, 0.36f, 1.0f};
    exitText_ = std::make_unique<myEngine::TextLabel>();
    exitText_->Initialize(myEngine::SpriteCommon::GetInstance(), "出口が開いた  ─  光る輪に入ると区画クリア", style);
    exitText_->SetPosition({24.0f, 52.0f});
    // Q の部品の状態（画面の下の中ほど）。
    style.fontSize = 24;
    style.color = {1.0f, 0.62f, 0.30f, 1.0f};
    qText_ = std::make_unique<myEngine::TextLabel>();
    qText_->Initialize(myEngine::SpriteCommon::GetInstance(), " ", style);
    qText_->SetPosition({520.0f, 676.0f});
    // 持っているレリック（Q の表示の上）。宝箱で選んだとき（更新の中）だけ書き換える。
    style.color = {0.86f, 0.62f, 1.0f, 1.0f};
    relicText_ = std::make_unique<myEngine::TextLabel>();
    relicText_->Initialize(myEngine::SpriteCommon::GetInstance(), " ", style);
    relicText_->SetPosition({520.0f, 646.0f});
    // 出撃中の袋（左上の2行目）。武器の枠を使う遊び方だけで出す。
    style.fontSize = 20;
    style.color = {0.80f, 0.90f, 1.0f, 1.0f};
    lootText_ = std::make_unique<myEngine::TextLabel>();
    lootText_->Initialize(myEngine::SpriteCommon::GetInstance(), " ", style);
    lootText_->SetPosition({24.0f, 48.0f});
    style.fontSize = 24;
    style.color = {0.60f, 0.92f, 1.0f, 1.0f};
    evolveText_ = std::make_unique<myEngine::TextLabel>();
    evolveText_->Initialize(myEngine::SpriteCommon::GetInstance(), " ", style);
    evolveText_->SetPosition({520.0f, 616.0f});
    RefreshEvolveText();
    // 武器の輪と弾の数（右下）。
    weaponHud_.Initialize();
    itemScreen_.Initialize(ScreenIconPaths());
    world_.presentation.playerSwapDissolve_ = 0.0f;
    // 最小の案内。文字は案内ごとに作り、遊んでいる間は書き換えない（描画中の SetText は落ちる原因になるため）。
    hintPanel_ = bar({190.0f, 548.0f}, {900.0f, 46.0f}, {0.01f, 0.03f, 0.05f, 0.80f});
    style.fontSize = 21;
    style.color = {0.92f, 0.98f, 1.0f, 1.0f};
    // 選択の案内は、3択の間に止めるかスローにするか（choices.pause）で文を変える。2番目と3番目のどちらかを使う。
    static constexpr std::array<const char*, static_cast<size_t>(Hint::Count) + 2> kHintTexts{
        "WASD で移動　／　マウスで狙い、左クリックで撃つ　／　Shift でダッシュ",
        "レベルが上がると部品を選べる。Tab で開く（開いている間はスロー）。貯めておいてもよい",
        "レベルが上がると部品を選べる。Tab で開く（開いている間は止まる）。貯めておいてもよい",
        "部品には重さがある。左下の積載を超える部品は、何かを外してから積む",
        "撃ち続けると熱がたまる。上限を超えるとオーバーヒートで少しの間撃てない",
        "画面の端の「！」の方向から、三角の群れが来る",
        "赤い破線の円：まわりを三角に囲まれる。早めに円の外へ抜ける",
        "Q で Q の部品を使う（状態は画面の下に出る）",
        "宿敵を倒すと出口が開く",
        "弾倉が空になると自動でリロード（その間は撃てない）。R で早めにも入れ直せる",
        "WASD 移動 ／ 左クリック 撃つ ／ ホイール 武器 ／ 右クリック バリア ／ R リロード ／ E 持ち物"};
    for (size_t i = 0; i < hintTexts_.size(); ++i) {
        hintTexts_[i] = std::make_unique<myEngine::TextLabel>();
        const size_t text = i == 0 ? (WeaponMode() ? kHintTexts.size() - 1 : 0) : i == 1 ? (config_.choicePause ? 2 : 1) : i + 1;
        hintTexts_[i]->Initialize(myEngine::SpriteCommon::GetInstance(), kHintTexts[text], style);
        hintTexts_[i]->SetAnchorPoint({0.5f, 0.5f});
        hintTexts_[i]->SetPosition({640.0f, 571.0f});
    }
    // 演出の上下の黒い帯と題字。
    cineBarTop_ = bar({0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.92f});
    cineBarBottom_ = bar({0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.92f});
    style.fontSize = 40;
    style.color = {1.0f, 0.55f, 0.45f, 1.0f};
    // 題字は文字ごとに1つ作り、遊んでいる間は文字を変えない。
    auto title = [&](const char* text) {
        auto label = std::make_unique<myEngine::TextLabel>();
        label->Initialize(myEngine::SpriteCommon::GetInstance(), text, style);
        label->SetAnchorPoint({0.5f, 0.5f});
        label->SetPosition({static_cast<float>(myEngine::WinApp::kClientWidth) * 0.5f, static_cast<float>(myEngine::WinApp::kClientHeight) - 43.0f});
        return label;
    };
    cineTitleIntro_ = title("宿敵　出現");
    cineTitleDefeat_ = title("宿敵　撃破");
    for (size_t i = 0; i < survivor::kFormCount; ++i) {
        const auto& form = config_.forms[i];
        cineTitleForms_[i] = title((std::string(form.stage >= 2 ? "進化　" : "形態　") + form.name).c_str());
    }
    // 群れの予告の「！」。
    style.fontSize = 64;
    style.color = {1.0f, 0.25f, 0.25f, 1.0f};
    for (auto& warning : warningTexts_) {
        warning = std::make_unique<myEngine::TextLabel>();
        warning->Initialize(myEngine::SpriteCommon::GetInstance(), "！", style);
    }
    choiceHud_.Initialize();
    choiceHud_.SetPending(0, false);
    loadoutHud_.Initialize();
    loadoutHud_.SetLoadout(config_.parts, partLevels_, Capacity());

    // 結果画面：暗い板の上に、生き延びた時間・レベル・撃破数・形態・部品と、もう1回／タイトルへ。
    resultPanel_ = bar({240.0f, 205.0f}, {800.0f, 500.0f}, {0.01f, 0.03f, 0.05f, 0.82f});
    style.fontSize = 24;
    style.color = {0.86f, 0.97f, 1.0f, 1.0f};
    style.outlineThickness = 2;
    resultText_ = std::make_unique<myEngine::TextLabel>();
    resultText_->Initialize(myEngine::SpriteCommon::GetInstance(), " ", style);
    resultText_->SetPosition({290.0f, 225.0f});
    style.fontSize = 28;
    style.color = {0.48f, 1.0f, 0.66f, 1.0f};
    resultMenu_ = std::make_unique<myEngine::TextLabel>();
    resultMenu_->Initialize(myEngine::SpriteCommon::GetInstance(), " ", style);
    resultMenu_->SetPosition({290.0f, 612.0f});
    fpsClock_ = std::chrono::steady_clock::now();
    RefreshHud();
    QueueHint(Hint::Move);

    // ダメージの数字。命中の通知は衝突処理の途中から来るので、控えるだけにして、更新で位置を決める。
    damageNumbers_.Initialize();
    compactHud_.Initialize();
    playerNumbers_.Initialize();
    menuKit_.Initialize();
    focusLostSeen_ = world_.resources.input_->GetFocusLostCount();
    // 強化の画面（計画書 p9 の L1）は板が多いので、使う設定のときだけ作る。
    if (LevelUpScreenOn()) {
        levelUpScreen_.Initialize();
    }
    lastHpLost_ = world_.resources.player_->GetSurvivorHpLost();
    ApplyDamageNumberConfig();
    // 与えたダメージは、機体の Q のゲージにもなる（H5）。
    ExpEnemy::SetPlayerDamageCallback([this](const ExpEnemy& enemy, uint32_t amount) {
        damageNumbers_.Spawn(enemy.GetCollisionId(), enemy.GetWorldPosition(), amount,
                             world_.resources.player_->GetStats().bulletDamage * config_.damageNumbers.bigRatio, ExpEnemy::IsHitCritical());
        // 倒れた敵は、管の辺がそのまま割れて飛ぶ（計画書 p10 の20章）。
        if (enemy.GetHp() <= 0) {
            world_.combatEffects->SpawnBrokenTube(enemy);
        }
        AddUltimateCharge(static_cast<float>(amount));
        damageDealt_ += amount;
        // パーク「吸い取る装甲」：与えたダメージの一部で回復する（端数は貯める。衝突処理の途中なので HP を足すだけ）。
        if (HasPerk(survivor::PerkId::Lifesteal)) {
            lifestealRemainder_ += static_cast<float>(amount) * PerkValue(survivor::PerkId::Lifesteal);
            const int heal = static_cast<int>(lifestealRemainder_);
            if (heal > 0) {
                lifestealRemainder_ -= static_cast<float>(heal);
                world_.resources.player_->HealRunPlayer(heal);
            }
        }
    });
    Enemy::SetDamageCallback([this](const myEngine::Vector3& position, uint32_t amount) {
        damageNumbers_.Spawn(0, position, amount, world_.resources.player_->GetStats().bulletDamage * config_.damageNumbers.bigRatio);
        AddUltimateCharge(static_cast<float>(amount));
        damageDealt_ += amount;
    });

    wchar_t automatic[8]{};
    const DWORD length = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_AUTOTEST", automatic, 8);
    if (!world_.demo.titleDemo_ && length > 0) {
        const std::wstring mode(automatic);
        autoTest_ = mode == L"tour"   ? AutoTest::Tour
                    : mode == L"perf" ? AutoTest::Perf
                    : mode[0] == L'1' ? AutoTest::Sector
                                      : AutoTest::None;
    }
    // 速さの確認（MYENGINE_SURVIVOR_SPEED_TEST=1、auto なら20秒で書き出して終わる）。
    wchar_t speedTest[8]{};
    if (!world_.demo.titleDemo_ && GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_SPEED_TEST", speedTest, 8) > 0) {
        speedTest_ = true;
        speedTestAutoQuit_ = std::wstring(speedTest) == L"auto";
    }
    if (autoTest_ == AutoTest::Perf) {
        // 図形を200体に保ち、敵戦車8体と大五角3体を最初から出す。形態の2択と出口は出さない。
        config_.shapeTargetAlive = {{0.0f, 200.0f}};
        config_.shapeOvertimePerMinute = 0.0f;
        config_.maxSpawnsPerSecond = 100.0f;
        config_.swarmCount = 0;
        config_.tanks = {0.0f, 1.0f, 8};
        config_.bigPentagon = {0.0f, 4.0f, 3};
        config_.exitOpenSeconds = 9999.0f;
        config_.choiceAutoOpen = false;
        formStage_ = 2;
    }
    // 自動確認は決まった種で同じ出撃にする。MYENGINE_SURVIVOR_SEED=数 なら、その種にする（機体ごとに何回か通して比べる。K8）。
    uint32_t seed = autoTest_ != AutoTest::None ? 20261028u : static_cast<uint32_t>(GetTickCount64());
    wchar_t seedText[16]{};
    if (autoTest_ != AutoTest::None && GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_SEED", seedText, 16) > 0) {
        seed = static_cast<uint32_t>(_wtoi(seedText));
    }
    random_.seed(seed);
    if (autoTest_ != AutoTest::None) {
        world_.presentation.debugPlayerNoDamage_ = true;
        world_.resources.player_->SetDebugNoDamage(true);
        std::filesystem::create_directories(kAutoTestDirectory);
        sampleStart_ = std::chrono::steady_clock::now();
        StartMortalTest(seed);
        // MYENGINE_SURVIVOR_TRAIT=standard：特性の2択で標準を選ぶ（既定は冷却炉）。
        wchar_t traitName[24]{};
        if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_TRAIT", traitName, 24) > 0 && std::wstring(traitName) == L"standard") {
            autoTraitIndex_ = static_cast<size_t>(survivor::TraitId::Standard);
        }
        // MYENGINE_SURVIVOR_RELICS=fixedTurret,oneShot：指定したレリックを持った状態から始める（レリックごとの確認用）。
        wchar_t relicNames[64]{};
        if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_RELICS", relicNames, 64) > 0) {
            const std::wstring names(relicNames);
            relics_[static_cast<size_t>(survivor::RelicId::OneShot)] = names.find(L"oneShot") != std::wstring::npos;
            relics_[static_cast<size_t>(survivor::RelicId::FixedTurret)] = names.find(L"fixedTurret") != std::wstring::npos;
            relicText_->SetText("レリック：" + RelicNames());
            ApplyParts();
        }
        wchar_t formName[16]{};
        const DWORD formLength = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_FORM", formName, 16);
        if (formLength > 0 && std::wstring(formName) == L"twin") {
            autoFormIndex_ = static_cast<size_t>(survivor::FormId::Twin);
        }
        // MYENGINE_SURVIVOR_FORM2=triple など：進化（第2段）で選ぶ形態。形態の名前は英字だけなので、1文字ずつ char に移す。
        wchar_t form2Name[24]{};
        const DWORD form2Length = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_FORM2", form2Name, 24);
        for (DWORD c = 0; c < form2Length && c < 24; ++c) {
            autoForm2Key_.push_back(static_cast<char>(form2Name[c]));
        }
        // MYENGINE_SURVIVOR_SEPARATION=0：敵どうしの押し離しを止める（fps の比べ方の確認用）。
        wchar_t separation[4]{};
        if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_SEPARATION", separation, 4) > 0 && separation[0] == L'0') {
            separationEnabled_ = false;
        }
        // 四隅の確認では、指定があれば最初から形態に変えて、止まった自機の形を写す。
        autoTourForm_ = formLength > 0;
        // MYENGINE_SURVIVOR_LIGHT3=1：軽い部品をすべて3段から始め、3段の変化をまとめて確かめる。
        wchar_t light3[4]{};
        if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_LIGHT3", light3, 4) > 0 && light3[0] == L'1') {
            for (size_t i = 0; i < survivor::kPartCount; ++i) {
                if (config_.parts[i].light) {
                    partLevels_[i] = survivor::kLightChangeLevel;
                }
            }
            ApplyParts();
        }
        // MYENGINE_SURVIVOR_RIVAL_AT=秒：宿敵が現れる区画の時刻を早める（宿敵の演出の確認用）。
        wchar_t rivalAt[16]{};
        if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_RIVAL_AT", rivalAt, 16) > 0) {
            config_.exitOpenSeconds = (std::max)(1.0f, static_cast<float>(_wtof(rivalAt)));
        }
        // MYENGINE_SURVIVOR_START_PARTS=heatVent=1,pierce=3：指定した部品を、その Lv で積んだ状態から始める（部品ごとの確認用）。
        wchar_t startParts[256]{};
        const DWORD startLength = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_START_PARTS", startParts, 256);
        if (startLength > 0 && startLength < 256) {
            autoKeepParts_ = true;
            std::wstringstream list(startParts);
            std::wstring item;
            while (std::getline(list, item, L',')) {
                const size_t equal = item.find(L'=');
                // 部品の名前は英字だけなので、1文字ずつ char に移す。
                std::string key;
                for (size_t c = 0; c < (equal == std::wstring::npos ? item.size() : equal); ++c) {
                    key.push_back(static_cast<char>(item[c]));
                }
                const int level = equal == std::wstring::npos ? 1 : _wtoi(item.c_str() + equal + 1);
                for (size_t i = 0; i < survivor::kPartCount; ++i) {
                    if (key == config_.parts[i].key) {
                        partLevels_[i] = (std::clamp)(level, 0, config_.parts[i].maxLevel);
                    }
                }
            }
            ApplyParts();
        }
    }
    // 武器の枠を使う遊び方：武器3つを持って始め、1つ目の枠の武器を構える。形態の選択と特性の2択は出さない。
    if (WeaponMode()) {
        formStage_ = 2;
        // MYENGINE_SURVIVOR_START_WEAPONS=machineGun,grenade,cannon：自動確認で、枠に入れる武器を替える。
        wchar_t startWeapons[96]{};
        const DWORD startWeaponsLength = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_START_WEAPONS", startWeapons, 96);
        if (autoTest_ != AutoTest::None && startWeaponsLength > 0 && startWeaponsLength < 96) {
            std::wstringstream list(startWeapons);
            std::wstring item;
            for (size_t i = 0; i < config_.startWeapons.size() && std::getline(list, item, L','); ++i) {
                std::string key;
                for (wchar_t c : item) {
                    key.push_back(static_cast<char>(c));
                }
                config_.startWeapons[i] = key;
            }
        }
        // 拠点の持ち物を読み（無ければ新しく作り）、装備している武器3つを枠に入れる（W5）。
        LoadBase();
        // MYENGINE_SURVIVOR_FULL_RUN=1：自動確認で3ステージを通す（ステージ1・2は45秒で出口が開く）。
        wchar_t fullRun[4]{};
        if (autoTest_ == AutoTest::Sector && GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_FULL_RUN", fullRun, 4) > 0 && fullRun[0] == L'1') {
            autoFullRun_ = true;
            config_.stages.exitSeconds[0] = 45.0f;
            config_.stages.exitSeconds[1] = 45.0f;
        }
        // MYENGINE_SURVIVOR_LOOT_BOOST=20：自動確認で、チップ・武器・ボスの素材の落ちる確率を何倍かにする（全種類が落ちるかを短い時間で見る）。
        wchar_t lootBoost[16]{};
        const DWORD lootBoostLength = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_LOOT_BOOST", lootBoost, 16);
        if (autoTest_ != AutoTest::None && lootBoostLength > 0 && lootBoostLength < 16) {
            const float boost = (std::max)(1.0f, static_cast<float>(_wtof(lootBoost)));
            config_.loot.chipChance *= boost;
            config_.loot.weaponChance *= boost;
            config_.loot.bossMaterialChance = (std::min)(1.0f, config_.loot.bossMaterialChance * boost);
            lootField_.SetConfig(config_.loot);
        }
        baseBulletDamage_ = world_.resources.player_->GetStats().bulletDamage;
        ResetEliteTimers();
        // 音：タイトルの見本では鳴らさない。自動確認は音量0で鳴らして回数だけ数える。
        if (!world_.demo.titleDemo_) {
            audio_.Initialize(config_.audio, autoTest_ != AutoTest::None);
        }
        // 機体の遊び方（計画書 p4）なら、機体の主武器1つを枠に入れる。そうでなければ拠点の武器3つ。
        // 機体は、前に選んだ機体（環境変数で決めていなければ）。使えない機体なら StartHero が使える機体へ替える。
        LoadHeroSaveFile();
        if (!heroStartFromEnv_ && !heroSave_.selected.empty() && !config_.heroes.single) {
            config_.heroes.start = heroSave_.selected;
        }
        StartHero();
        if (HeroMode()) {
            hintTexts_[static_cast<size_t>(Hint::Move)]->SetText(HeroControlsText());
            // 技の状態の一行は、画面の左下から出す（右端からはみ出さないように）。
            qText_->SetPosition({24.0f, 676.0f});
        } else {
            StartLoadout();
        }
        ApplyStageSettings(0);
        // 出撃の前に、拠点の画面で持っていく武器を選ぶ。タイトルの見本と、四隅・fps の自動確認では出さない。
        // 機体の遊び方では、拠点で機体を選ぶ・解放する（K6）。
        if (!world_.demo.titleDemo_ && autoTest_ != AutoTest::Tour && autoTest_ != AutoTest::Perf) {
            OpenBaseScreen();
            StartTutorialIfNeeded();
        }
        // 出口の案内は、袋の一行の下へずらす。
        if (exitText_) {
            exitText_->SetPosition({24.0f, 80.0f});
        }
        return;
    }
    // 区画の始めに特性の2択を出す（D3）。タイトルの見本と、四隅・fps の自動確認では出さない（標準のまま）。
    if (!world_.demo.titleDemo_ && autoTest_ != AutoTest::Tour && autoTest_ != AutoTest::Perf) {
        OpenTraitChoice();
    }
}

void SurvivorRunController::Update(float dt)
{
    myEngine::RuntimeProfiler::CpuScope scope("Survivor Update");
    // 自動で撃つのは、戦っている間に機体の入力を読むとき（UpdateHeroInput）だけ入れる。ショップ・持ち物・ポーズでは撃たない。
    world_.resources.player_->SetAutoFire(false);
    if (world_.combat.phase_ != Phase::kMain) {
        // 始まりのフェードインの間も、今の見た目と自機の形にしておく（計画書 p11 の B3 の5。前は既定の見た目と前の自機が約1秒出ていた）。
        ApplyNeonLook(0.0f);
        UpdateTankPose(0.0f);
        UpdateBossTankPose(0.0f);
        return;
    }
    if (autoTest_ == AutoTest::Tour) {
        UpdateTourAutoTest(dt);
        return;
    }
    if (world_.demo.titleDemo_) {
        UpdateTitleDemoBot();
    } else {
        UpdateTuningPanel();
        DrawPracticePanel();
    }
    UpdateCinematic(dt);
    SampleFps();
    ReportMenuFlow();
    if (world_.demo.titleDemo_) {
        // タイトルの後ろでは、入力を読まない。
    } else if (pauseOpen_) {
        UpdatePause(dt);
    } else if (TryOpenPause()) {
        // 止めた更新では、ほかの操作を受けない。
    } else if (heroLevelUpOpen_ && LevelUpScreenOn()) {
        UpdateLevelUpScreen(dt);
    } else if (restRoomOpen_ || heroLevelUpOpen_) {
        UpdateScreenInput();
    } else if (traitChoiceOpen_) {
        UpdateTraitChoiceInput();
    } else if (relicChoiceOpen_) {
        UpdateRelicChoiceInput();
    } else if (formChoiceOpen_) {
        UpdateFormChoiceInput();
    } else if (world_.combat.combatFlow_.GetState() == GameFlowState::Playing && !cleared_) {
        if (WeaponMode()) {
            // 出撃前の拠点の画面。E（機体の遊び方では Tab。E は技）で持ち物の画面を開け閉めする。開いている間は、武器の操作を受け付けない。
            if (baseScreenOpen_) {
                UpdateScreenInput();
            } else if (autoTest_ == AutoTest::None && tutorialStep_ < 0 && world_.resources.input_->IsKeyTriggered(HeroMode() ? DIK_TAB : DIK_E)) {
                // 自動確認の間は、本物のキーボードで開かない（隠した窓でもキーを読むので、Tab を押すと止まっていた）。
                inventoryOpen_ ? CloseInventory() : OpenInventory();
            } else if (inventoryOpen_ && LevelUpScreenOn()) {
                UpdateLevelUpScreen(dt);
                // Esc（コントローラーは B）でも閉じる。
                if (autoTest_ == AutoTest::None && world_.resources.input_->IsKeyTriggered(DIK_ESCAPE)) {
                    CloseInventory();
                }
            } else if (inventoryOpen_) {
                UpdateScreenInput();
            } else if (HeroMode()) {
                UpdateHeroInput();
            } else {
                UpdateWeaponInput();
            }
        } else {
            UpdateChoiceInput();
        }
    } else if (choiceOpen_) {
        CloseChoices();
    }
    // 区画が終わったり倒れたりしたら、持ち物の画面は閉じる。
    if (inventoryOpen_ && (world_.combat.combatFlow_.GetState() != GameFlowState::Playing || cleared_)) {
        CloseInventory();
    }
    if (choiceOpen_) {
        choiceOpenSeconds_ += dt;
    }
    // 区画の時計・湧き方・欠片は、3択を止めずに開いている間のスローに合わせて遅くし、選ぶ画面の間と調整パネルで止めた間は止める。
    if (world_.combat.combatFlow_.GetState() == GameFlowState::Playing && !cleared_) {
        UpdateLevelUpMoment(dt);
    }
    const float gameDt = IsPaused() ? 0.0f : dt * GetTimeScale();
    if (world_.combat.combatFlow_.GetState() == GameFlowState::Playing && !cleared_) {
        // はじめての説明の間は、時間を進めず、敵も湧かせない。
        // 試す場（計画書 p13 の A3）も、時計と湧きと欠片を止める。
        const bool guiding = tutorialStep_ >= 0 || practiceOn_;
        elapsed_ += guiding ? 0.0f : gameDt;
        if (WeaponMode()) {
            UpdateWeaponTimers(gameDt);
        }
        if (HeroMode()) {
            UpdateHeroAbilities(gameDt);
            runSeconds_ += guiding ? 0.0f : gameDt;
        }
        if (tutorialStep_ >= 0 && gameDt > 0.0f) {
            UpdateTutorial(gameDt);
        }
        UpdatePractice(gameDt);
        const PlayerHeat& heat = world_.resources.player_->GetHeat();
        if (heat.GetHeat() >= heat.GetMaxHeat() * 0.7f) {
            heatHighSeconds_ += gameDt;
        }
        {
            myEngine::RuntimeProfiler::CpuScope spawnScope("Survivor Spawns");
            if (speedTest_) {
                UpdateSpeedTest(gameDt);
            } else if (!guiding) {
                UpdateSpawns(gameDt);
                if (!world_.demo.titleDemo_) {
                    UpdateTimeline();
                }
            }
        }
        myEngine::RuntimeProfiler::CpuScope shardScope("Survivor Shards / Q / Separation");
        if (!guiding) {
            AddExperience(pickups_.Update(gameDt, world_.resources.player_->GetWorldPosition(),
                                      survivor::CollectorMagnetScale(config_.parts, partLevels_) *
                                          (HasPerk(survivor::PerkId::Magnet) ? 1.0f + PerkValue(survivor::PerkId::Magnet) : 1.0f),
                                      survivor::HasChange(partLevels_, survivor::PartId::Collector)));
        }
        if (WeaponMode()) {
            UpdateLoot(gameDt);
        }
        if (HeroMode()) {
            UpdateHealPickups(gameDt);
        }
        if (gameDt > 0.0f && survivor::HasChange(partLevels_, survivor::PartId::Ram)) {
            UpdateSpikes();
        }
        // Q は3択を開いている間（スロー中）には使わない。機体の遊び方では、Q は機体のアルティメット（UpdateHeroInput）。
        if (gameDt > 0.0f && !choiceOpen_ && !HeroMode()) {
            UpdateQ(gameDt);
        }
        RefreshMorale(dt);
        // 合体の臨界点：オーバーヒートした瞬間に、周りへ大爆発。
        const int overheats = heat.GetOverheatCount();
        if (overheats > lastOverheats_ && survivor::LevelOf(partLevels_, survivor::PartId::CriticalPoint) > 0) {
            world_.resources.player_->TriggerSurvivorBlast(config_.fusions.criticalRadius, config_.fusions.criticalDamage);
            world_.presentation.cameraShakeDuration_ = 0.35f;
            world_.combatFlow->SetEventCallout("臨界点", 0.6f);
            ++criticalBlasts_;
        }
        lastOverheats_ = overheats;
        // 案内のきっかけ：選択が貯まった・熱が7割を超えた。
        if (pendingChoices_ > 0) {
            QueueHint(Hint::Choice);
        }
        if (heat.GetHeat() >= heat.GetMaxHeat() * 0.7f) {
            QueueHint(Hint::Heat);
        }
        UpdateHints(dt);
        if (gameDt > 0.0f) {
            UpdateMoveDirection(gameDt);
        }
        ApplyNeonLook(dt);
        if (world_.resources.bulletManager_) {
            world_.resources.bulletManager_->SetBlastShake(config_.hud.blastShake);
        }
        CountShake(dt);
        UpdateTankPose(gameDt);
        UpdateBossTankPose(gameDt);
        UpdateBossAttacks(gameDt);
        if (gameDt > 0.0f && separationEnabled_) {
            const auto separationStart = std::chrono::steady_clock::now();
            SeparateEnemies();
            separationSeconds_ += std::chrono::duration<double>(std::chrono::steady_clock::now() - separationStart).count();
            ++separationCalls_;
        }
        if (gameDt > 0.0f && !speedTest_) {
            UpdateElites(gameDt);
        }
        // 右クリックを押している間、バリアを張る（敵どうしの押し離しの後で押し返す）。
        if (gameDt > 0.0f && WeaponMode() && !world_.demo.titleDemo_) {
            const bool wanted = HeroMode()                    ? HeroBarrierWanted()
                                : autoTest_ != AutoTest::None ? autoBarrierWanted_
                                                              : world_.resources.input_->IsPress(world_.resources.input_->GetMouseState().rgbButtons[1]);
            UpdateBarrier(gameDt, wanted);
        }
        // 宝箱のレリックは、ほかの選択を開いていないときに2択を出す（3択を開いていれば、閉じるまで待つ）。
        if (pendingRelics_ > 0 && !relicChoiceOpen_ && !formChoiceOpen_ && !traitChoiceOpen_ && !choiceOpen_) {
            OpenRelicChoice();
        }
        if (premiumGained_) {
            premiumGained_ = false;
            world_.combatFlow->SetEventCallout("宝箱：質の高い選択 +1", 0.9f);
            choiceHud_.SetPending(pendingChoices_, choiceOpen_);
        }
        UpdateThreat();
        // exitOpenSeconds で宿敵が現れ、倒すと出口が開く（OnRivalDefeated）。宿敵を使わない設定なら、時間で出口を開く。
        if (!exitOpen_ && !rivalSpawned_ && elapsed_ >= config_.exitOpenSeconds) {
            if (config_.rival.enabled) {
                SpawnRival();
            } else if (HeroMode()) {
                // 機体の遊び方：波の時間が終わったら、出口を歩かずにそのまま波の間へ（H1）。
                FinishWave();
            } else {
                OpenExit();
            }
        }
        if (exitOpen_) {
            const myEngine::Vector3 offset = world_.resources.player_->GetWorldPosition() - exitPosition_;
            if (myEngine::Length(myEngine::Vector3{offset.x, offset.y, 0.0f}) <= config_.exitRadius) {
                // 更新の初めなので、衝突処理の途中ではない。敵と弾を片付けてから結果画面へ移る。
                cleared_ = true;
                world_.presentation.playerSwapDissolve_ = 0.0f;
                CloseChoices();
                pickups_.Clear();
                healPickups_.clear();
                lootField_.Clear();
                damageNumbers_.Clear();
                world_.resources.enemyManager_->ClearRunActors();
                world_.resources.bulletManager_->ClearAll();
                // 武器の枠を使う遊び方では、結果画面の前に休憩部屋を開く（W6）。「帰る」で結果画面へ。
                if (WeaponMode() && !world_.demo.titleDemo_) {
                    OpenRestRoom();
                } else {
                    world_.combatFlow->EnterResultState(true);
                }
            }
        }
    }
    {
        myEngine::RuntimeProfiler::CpuScope numbersScope("Survivor Damage Numbers");
        if (WeaponMode()) {
            // 弾の数は自機が撃って減らすので、毎フレーム控えてから表示する。
            SyncAmmoFromPlayer();
            SurvivorWeaponHud::State state{};
            state.active = swapTarget_ >= 0 && !swapEquipped_ ? static_cast<size_t>(swapTarget_) : activeSlot_;
            // 切り替えの前半は、もう替える先の武器の弾の数を出す（弾の種類の名前と合わせる）。
            if (weaponSlots_[state.active] >= 0) {
                const survivor::WeaponDefinition& weapon = SlotWeapon(state.active);
                state.magazineMax = weapon.magazine;
                state.magazine = weapon.magazine > 0 ? magazines_[state.active] : 0;
                state.reserve = reserves_[static_cast<size_t>(weapon.ammo)];
            }
            state.reloadRatio = reloadTimer_ >= 0.0f ? 1.0f - reloadTimer_ / reloadDuration_ : -1.0f;
            state.swapRatio = swapTarget_ >= 0 ? swapTimer_ / swapDuration_ : -1.0f;
            const PlayerHeat& heat = world_.resources.player_->GetHeat();
            for (size_t i = 0; i < weaponSlots_.size(); ++i) {
                const PlayerHeat::Snapshot snapshot = i == activeSlot_ ? heat.Save() : weaponHeat_[i];
                state.heat[i] = snapshot.overheatTimer > 0.0f ? 1.0f : snapshot.heat / (std::max)(1.0f, heat.GetMaxHeat());
                state.overheated[i] = snapshot.overheatTimer > 0.0f;
            }
            weaponHud_.Update(dt, state);
        }
        damageNumbers_.Update(
            dt,
            [this](const myEngine::Vector3& world) {
                return world_.gameplayHud->WorldToScreen(world);
            },
            world_.resources.player_->GetWorldPosition());
        UpdateCompactHud(dt);
        if (tutorialGoalTimer_ > 0.0f) {
            tutorialGoalTimer_ = (std::max)(0.0f, tutorialGoalTimer_ - dt);
        }
        if (tutorialStep_ >= 0 || tutorialGoalTimer_ > 0.0f) {
            QueueTutorial();
            if (tutorialStep_ >= 0 && heroLevelUpOpen_) {
                tutorialTime_ += dt;
                QueueCardHints();
            }
        }
        if (inventoryOpen_ && LevelUpScreenOn()) {
            menuKit_.Begin();
            menuKit_.Hints({{{"Esc"}, "B", "もどる"}}, world_.resources.input_->IsGamepadActive(), 1118.0f);
            menuKit_.End();
        }
        UpdatePlayerNumbers(dt);
    }
    hudRefresh_ -= dt;
    if (hudRefresh_ <= 0.0f) {
        hudRefresh_ = 0.1f;
        myEngine::RuntimeProfiler::CpuScope hudScope("Survivor HUD");
        RefreshHud();
    }
    // 結果画面：出た最初の更新で遊んだ記録を書く。R キーで、その場からもう1回。
    if (IsResultVisible()) {
        if (!runLogWritten_) {
            runLogWritten_ = true;
            AppendPlayLog(cleared_ ? "clear" : "dead");
            AwardHeroPoints();
            CommitRunToBase();
            WriteRunLog();
            RefreshResult(world_.combat.resultSelection_);
        }
        if (UsesResultScreen()) {
            UpdateResultScreen(dt);
        } else if (autoTest_ == AutoTest::None && world_.resources.input_->IsKeyTriggered(DIK_R)) {
            world_.combat.resultSelection_ = 0;
            world_.combatFlow->ConfirmResultSelection();
            return;
        }
    }
    UpdateAudio(dt);
    myEngine::RuntimeProfiler::CpuScope autoTestScope("Survivor AutoTest");
    if (autoTest_ == AutoTest::Sector && autoMortal_) {
        UpdateMortalAutoTest(dt);
    } else if (autoTest_ == AutoTest::Sector) {
        UpdateSectorAutoTest(dt);
    } else if (autoTest_ == AutoTest::Perf) {
        UpdatePerfAutoTest(dt);
    }
}

void SurvivorRunController::ApplyNeonLook(float dt)
{
    auto& out = world_.presentation.runNeonLook_;
    const auto& look = config_.glow.neon;
    if (!look.enabled) {
        out = {};
    }
    out.smallEnemyHpBars = config_.damageNumbers.enemyHpBars;
    // 文字を減らした HUD（計画書 p9 の H4）：弧の代わりに自機の下のバー。開発用の小さな窓は、調整パネルを開いている間だけ出す。
    out.playerHpArc = !CompactHud();
    out.playerUltimateArc = !CompactHud();
    out.playerStaminaArcs = !(CompactHud() && config_.heroes.onlyUltimate);
    out.hideDevWindows = CompactHud() && !tuningOpen_ && !heroTableOpen_ && !practiceOpen_;
    out.hurtText = !HurtNumbers();
    out.hurtShake = HurtNumbers() ? config_.hud.hurtShake : 1.0f;
    out.playerTank = look.enabled && config_.glow.tank.enabled;
    // 爆発・破片・副武器（計画書 p10 の16章の M3）。粒子は、立体の粒ではなく線の粒で出す（白い玉は出さない）。
    const auto& effects = config_.glow.effects;
    out.tubeEffects = look.enabled && effects.enabled;
    out.effectLine = effects.line;
    out.effectBrightness = effects.brightness;
    // 敵が多いときだけ、破片と火花を減らす。
    const float thin = 1.0f + (effects.crowd - 1.0f) * neonCrowd_;
    out.effectDebris = effects.debris * thin;
    out.effectSparks = effects.sparks * thin;
    out.effectGlow = effects.glow;
    out.effectBirth = effects.birth;
    out.effectFlash = effects.flash;
    out.effectEdges = effects.edges;
    out.edgeSpeed = effects.edgeSpeed;
    out.edgeVary = effects.edgeVary;
    out.edgeHold = effects.edgeHold;
    out.edgeGap = effects.edgeGap;
    out.edgeShift = effects.edgeShift;
    out.edgeBright = effects.edgeBright;
    out.edgeDrag = effects.edgeDrag;
    out.edgeLong = effects.edgeLong;
    out.edgeBlink = effects.edgeBlink;
    out.calmBlink = effects.calmBlink || usersettings::Get().calm;
    out.effectSoft = effects.soft;
    out.effectSoftLife = effects.softLife;
    out.effectOverlap = effects.overlap;
    out.tankPlate = out.tubeEffects ? effects.plate : 1.0f;
    out.tankPlateFeather = out.tubeEffects ? effects.plateFeather : 0.0f;
    out.effectRing = effects.ring;
    out.effectClearRadius = out.tubeEffects ? effects.clearRadius : 0.0f;
    out.effectClearAlpha = effects.clearAlpha;
    out.effectClearCenter = world_.resources.player_->GetWorldPosition();
    out.tankTopMost = out.playerTank && out.tubeEffects && effects.topMost;
    myEngine::ParticleManager::GetInstance()->SetNeonTriangleEffectMode(
        out.tubeEffects ? myEngine::ParticleManager::NeonTriangleEffectMode::Outline
                        : static_cast<myEngine::ParticleManager::NeonTriangleEffectMode>(world_.presentation.neonTriangleEffectMode_));
    myEngine::Object3dCommon::GetInstance()->SetDebugUiEnabled(!out.hideDevWindows);
    if (!look.enabled) {
        return;
    }
    out.enemyCoreWhite = look.enemyCoreWhite;
    out.enemyCoreIntensity = look.enemyCoreIntensity;
    out.enemyHaloIntensity = look.enemyHaloIntensity;
    out.enemyHaloWidth = look.enemyHaloWidth;
    out.enemyColor = look.enemyColor;
    out.enemyFlatBody = look.flatBody;
    out.enemyLine = look.enemyLine;
    out.nebula = look.nebula;
    out.colorShift = look.colorShift;
    out.persistence = look.persistence;
    out.scanline = look.scanline;
    out.temporal = look.temporal;
    out.nearGlow = look.nearGlow;
    out.nearGlowRadius = look.nearGlowRadius;
    out.worldGrid = look.worldGrid;
    out.localGrid = look.localGrid;
    out.enemyGrid = look.enemyGrid;
    out.walls = look.walls;
    out.floorLight = look.floorLight;
    // 自動の露出合わせ：敵が多いほどブルームを弱める（0.5秒ほどでならす）。
    const float crowd = (std::clamp)(static_cast<float>(CountAlive().total) / (std::max)(1.0f, look.crowdCount), 0.0f, 1.0f);
    neonCrowd_ += (crowd - neonCrowd_) * (1.0f - std::exp(-(std::max)(0.0f, dt) * 2.0f));
    out.bloom = (std::max)(0.0f, look.bloom * (1.0f + (look.crowdBloom - 1.0f) * neonCrowd_));
}

bool SurvivorRunController::NeedleShots() const
{
    return config_.weaponsEnabled && config_.glow.neon.enabled && config_.glow.needle.enabled;
}

bool SurvivorRunController::BossTankLook() const
{
    return config_.glow.neon.enabled && config_.glow.tank.enabled && config_.glow.bossTank.enabled;
}

void SurvivorRunController::UpdateBossTankPose(float dt)
{
    auto& out = world_.presentation.runNeonLook_;
    out.bossTank = BossTankLook();
    if (!out.bossTank || !world_.resources.enemy_) {
        bossPoseReady_ = false;
        return;
    }
    const auto& look = config_.glow.bossTank;
    const auto& tank = config_.glow.tank;
    const myEngine::Vector3 position = world_.resources.enemy_->GetWorldPosition();
    if (dt > 0.0f) {
        const myEngine::Vector3 moved = position - bossLastPosition_;
        const float distance = std::sqrt(moved.x * moved.x + moved.y * moved.y);
        // 出た直後や瞬間移動は、動いたことにしない。車体は動いた向きへ回り、止まっている間は回らない。
        if (bossPoseReady_ && distance < 2.0f) {
            constexpr float kPi = 3.14159265f;
            constexpr float kTreadSide = 0.78f;
            const float speed = distance / dt;
            bossSpeed_ += (speed - bossSpeed_) * (1.0f - std::exp(-dt * 14.0f));
            float turned = 0.0f;
            if (speed > 0.3f) {
                const float difference = std::remainder(std::atan2(moved.y, moved.x) - bossHullAngle_, 2.0f * kPi);
                turned = difference * (1.0f - std::exp(-dt * tank.turn * 0.5f));
                bossHullAngle_ = std::remainder(bossHullAngle_ + turned, 2.0f * kPi);
            }
            const float forward = moved.x * std::cos(bossHullAngle_) + moved.y * std::sin(bossHullAngle_);
            bossTreadLeft_ = std::fmod(bossTreadLeft_ + (forward - turned * kTreadSide) * tank.flow, 1900.0f);
            bossTreadRight_ = std::fmod(bossTreadRight_ + (forward + turned * kTreadSide) * tank.flow, 1900.0f);
        }
        bossLastPosition_ = position;
        bossPoseReady_ = true;
    }
    out.bossTankScale = look.scale;
    out.bossTankBrightness = look.brightness;
    out.bossTankColor = {look.color[0], look.color[1], look.color[2], 1.0f};
    out.bossHullAngle = bossHullAngle_;
    out.bossTreadLeft = bossTreadLeft_;
    out.bossTreadRight = bossTreadRight_;
    out.bossSpeed = bossSpeed_;
    world_.resources.enemy_->SetRivalBulletSpeedScale(look.bulletSpeed);
    // 弾の当たりを、針の先の長さに合わせる（計画書 p12 の E3。針は中心から front × 大きさだけ前に出る）。
    world_.resources.enemy_->SetRivalBulletRadius((std::clamp)(config_.glow.needle.front * look.bulletScale, 0.2f, 0.8f));
}

void SurvivorRunController::UpdateBossAttacks(float dt)
{
    Enemy* boss = world_.resources.enemy_.get();
    if (!boss) {
        return;
    }
    const auto& rival = config_.rival;
    RivalBossCombat::Tuning tuning{};
    tuning.homingCount = rival.homingCount;
    tuning.homingSpeed = rival.homingSpeed;
    tuning.homingTurn = rival.homingTurn;
    tuning.homingSeconds = rival.homingSeconds;
    tuning.dashWarningSeconds = rival.dashWarning;
    boss->SetRivalTuning(tuning);
    if (dt <= 0.0f || !IsRivalActive()) {
        return;
    }
    const auto status = boss->GetRivalCombatStatus();
    if (!status.enabled || status.phase != RivalBossCombat::Phase::Dash || status.dashDistance <= 0.05f) {
        return;
    }
    // 突進している間：カメラを弱くゆらし続ける（ユーザー設定のゆれの倍率は、カメラの側で掛かる）。
    auto& presentation = world_.presentation;
    if (rival.dashShake > 0.0f) {
        presentation.cameraShakeTimer_ = presentation.cameraShakeDuration_;
        presentation.cameraShakePower_ = (std::max)(presentation.cameraShakePower_, rival.dashShake);
    }
    // ボスの後ろに火花を出す。
    const myEngine::Vector3 back = boss->GetWorldPosition() - status.dashDirection * boss->GetRadius();
    myEngine::ParticleManager::GetInstance()->EmitNeonImpactEffect(back, status.dashDirection * -1.0f, {2.4f, 0.5f, 0.2f, 1.0f}, 3);
}

void SurvivorRunController::QueueBossDashWarning(myEngine::NeonGridRenderer& renderer) const
{
    const Enemy* boss = world_.resources.enemy_.get();
    if (!boss || config_.rival.dashWarning <= 0.0f || !IsRivalActive()) {
        return;
    }
    const auto status = boss->GetRivalCombatStatus();
    if (!status.enabled || status.phase != RivalBossCombat::Phase::DashWarning || status.dashDistance <= 0.05f) {
        return;
    }
    // 突進の道筋：ボスの幅の両側の線と、止まる所の横の線。点滅し、突進が近いほど速く明るくする。
    const myEngine::Vector3 direction = status.dashDirection;
    const myEngine::Vector3 side = myEngine::Vector3{-direction.y, direction.x, 0.0f} * boss->GetRadius();
    myEngine::Vector3 origin = boss->GetWorldPosition();
    origin.z = -0.3f;
    const myEngine::Vector3 end = origin + direction * (status.dashDistance + boss->GetRadius());
    const float blink = 0.5f + 0.5f * std::sin(elapsed_ * (12.0f + 18.0f * status.progress));
    const myEngine::Vector4 color{2.2f, 0.18f, 0.16f, 0.4f + 0.6f * blink};
    const float width = config_.rival.dashLine;
    renderer.QueueLine(origin + side, end + side, width, color);
    renderer.QueueLine(origin - side, end - side, width, color);
    renderer.QueueLine(end - side, end + side, width * 1.4f, color);
    renderer.QueueLine(origin, end, width * 0.6f, {color.x, color.y, color.z, color.w * 0.5f});
}

void SurvivorRunController::ApplyNeedleLook()
{
    if (!world_.resources.neonProjectileRenderer_) {
        return;
    }
    NeonProjectileParams params = world_.resources.neonProjectileRenderer_->GetParams();
    params.needle = {};
    if (NeedleShots()) {
        const auto& neon = config_.glow.neon;
        const auto& look = config_.glow.needle;
        auto& out = params.needle;
        out.enabled = true;
        out.width = world_.presentation.expEnemyNeonLineWidth_ * neon.enemyLine * look.line;
        out.back = look.back;
        out.front = look.front;
        out.tail = look.tail;
        out.tailAlpha = look.tailAlpha;
        out.brightness = look.brightness;
        out.nearGlow = neon.nearGlow * look.nearGlow;
        out.nearGlowRadius = neon.nearGlowRadius;
        out.style = myEngine::ActorNeonContourStyle();
        out.style.coreWhiteMix = neon.enemyCoreWhite;
        out.style.coreIntensity = neon.enemyCoreIntensity;
        out.style.haloIntensity = neon.enemyHaloIntensity;
        out.style.haloWidthScale = neon.enemyHaloWidth;
    }
    params.bossNeedle = {};
    if (NeedleShots() && BossTankLook()) {
        const auto& boss = config_.glow.bossTank;
        params.bossNeedle.enabled = true;
        params.bossNeedle.scale = boss.bulletScale;
        params.bossNeedle.color = {boss.bulletColor[0], boss.bulletColor[1], boss.bulletColor[2]};
    }
    world_.resources.neonProjectileRenderer_->SetParams(params);
}

void SurvivorRunController::UpdateTankPose(float dt)
{
    auto& out = world_.presentation.runNeonLook_;
    if (!out.playerTank) {
        tankPoseReady_ = false;
        return;
    }
    const auto& look = config_.glow.tank;
    const myEngine::Vector3 position = world_.resources.player_->GetWorldPosition();
    if (dt > 0.0f) {
        const myEngine::Vector3 moved = position - tankLastPosition_;
        const float distance = std::sqrt(moved.x * moved.x + moved.y * moved.y);
        // 場に入った直後や瞬間移動（1回で2以上）は、動いたことにしない。
        if (tankPoseReady_ && distance < 2.0f) {
            constexpr float kPi = 3.14159265f;
            constexpr float kTreadSide = 0.78f;
            // 車体は入力の向きへ回す（敵や反動で押された向きには回らない）。入力が無いときは回さず、履帯も流さない。
            const bool driving = world_.resources.player_->HasMovementInput();
            const float speed = driving ? distance / dt : 0.0f;
            tankSpeed_ += (speed - tankSpeed_) * (1.0f - std::exp(-dt * 14.0f));
            float turned = 0.0f;
            if (driving) {
                const myEngine::Vector3& input = world_.resources.player_->GetMovementInput();
                const float difference = std::remainder(std::atan2(input.y, input.x) - tankHullAngle_, 2.0f * kPi);
                turned = difference * (1.0f - std::exp(-dt * look.turn));
                tankHullAngle_ = std::remainder(tankHullAngle_ + turned, 2.0f * kPi);
            }
            // 前へ進んだ分と、その場で回った分（左右の履帯が逆に流れる）。
            const float forward = driving ? moved.x * std::cos(tankHullAngle_) + moved.y * std::sin(tankHullAngle_) : 0.0f;
            tankTreadLeft_ = std::fmod(tankTreadLeft_ + (forward - turned * kTreadSide) * look.flow, 1900.0f);
            tankTreadRight_ = std::fmod(tankTreadRight_ + (forward + turned * kTreadSide) * look.flow, 1900.0f);
        }
        tankLastPosition_ = position;
        tankPoseReady_ = true;
    }
    out.tankLine = look.line;
    out.tankBrightness = look.brightness;
    out.tankNearGlow = look.nearGlow;
    out.tankScale = look.scale;
    out.tankColor = {look.color[0], look.color[1], look.color[2], 1.0f};
    out.tankHullAngle = tankHullAngle_;
    out.tankTreadLeft = tankTreadLeft_;
    out.tankTreadRight = tankTreadRight_;
    out.tankSpeed = tankSpeed_;
}

void SurvivorRunController::UpdateCompactHud(float dt)
{
    if (!CompactHud()) {
        return;
    }
    const auto& player = *world_.resources.player_;
    const float maxHp = static_cast<float>((std::max)(1, player.GetMaxHp()));
    SurvivorCompactHud::State state;
    state.anchor = world_.gameplayHud->WorldToScreen(player.GetWorldPosition());
    state.hpRatio = (std::clamp)(static_cast<float>(player.GetHp()) / maxHp, 0.0f, 1.0f);
    state.woundRatio = (std::clamp)(static_cast<float>(player.GetSurvivorWound()) / maxHp, 0.0f, 1.0f);
    state.level = level_;
    state.expRatio = level_ >= config_.maxLevel
                         ? 1.0f
                         : static_cast<float>(exp_) / static_cast<float>((std::max)(1, config_.ExpToNextLevel(level_)));
    state.ultimateRatio = world_.presentation.heroUltimateRatio_;
    state.highlightUltimate = tutorialStep_ == 4 && tutorialStage_ == 0;
    if (IsRivalActive()) {
        const auto& rival = *world_.resources.enemy_;
        state.bossRatio = (std::clamp)(static_cast<float>(rival.GetHp()) / static_cast<float>((std::max)(1, rival.GetMaxHp())), 0.0f, 1.0f);
    } else if (!exitOpen_ && tutorialStep_ < 0) {
        state.secondsLeft = (std::max)(0.0f, config_.exitOpenSeconds - elapsed_);
    }
    state.scale = config_.hud.scale;
    state.offset = config_.hud.offset;
    compactHud_.Update(dt, state);
}

void SurvivorRunController::UpdatePlayerNumbers(float dt)
{
    const auto& player = *world_.resources.player_;
    const uint64_t lost = player.GetSurvivorHpLost();
    if (HurtNumbers() && lost > lastHpLost_) {
        const int amount = static_cast<int>(lost - lastHpLost_);
        playerNumbers_.Spawn(SurvivorPlayerNumbers::Kind::Hurt, amount,
                             static_cast<float>(amount) / static_cast<float>((std::max)(1, player.GetMaxHp())));
    }
    lastHpLost_ = lost;
    playerNumbers_.SetConfig({config_.hud.hurtScale, config_.hud.hurtEdge});
    playerNumbers_.Update(dt, world_.gameplayHud->WorldToScreen(player.GetWorldPosition()));
}

void SurvivorRunController::ShowHeal(int amount, const std::string& text)
{
    if (!HurtNumbers()) {
        world_.combatFlow->SetEventCallout(text, 0.7f);
        return;
    }
    playerNumbers_.Spawn(SurvivorPlayerNumbers::Kind::Heal, amount,
                         static_cast<float>(amount) / static_cast<float>((std::max)(1, world_.resources.player_->GetMaxHp())));
}

void SurvivorRunController::ShowHeroRevived()
{
    if (!HurtNumbers()) {
        HeroAbilityCore::ShowHeroRevived();
        return;
    }
    const auto& player = *world_.resources.player_;
    playerNumbers_.Spawn(SurvivorPlayerNumbers::Kind::Revive, player.GetHp(),
                         static_cast<float>(player.GetHp()) / static_cast<float>((std::max)(1, player.GetMaxHp())));
}

void SurvivorRunController::ApplyDamageNumberConfig()
{
    SurvivorDamageNumbers::Config numbers;
    numbers.enabled = config_.damageNumbers.enabled;
    numbers.maxActive = config_.damageNumbers.maxActive;
    numbers.lifeSeconds = config_.damageNumbers.lifeSeconds;
    numbers.scale = config_.damageNumbers.scale;
    numbers.bigRatio = config_.damageNumbers.bigRatio;
    numbers.mergeSeconds = config_.damageNumbers.mergeSeconds;
    numbers.critScale = config_.damageNumbers.critScale;
    numbers.alpha = config_.damageNumbers.alpha;
    numbers.bigScale = config_.damageNumbers.bigScale;
    numbers.nearRadius = config_.damageNumbers.nearRadius;
    numbers.nearAlpha = config_.damageNumbers.nearAlpha;
    damageNumbers_.SetConfig(numbers);
}

void SurvivorRunController::ConfigurePickups()
{
    SurvivorPickups::Config pickupConfig;
    pickupConfig.magnetRadius = config_.magnetRadius;
    pickupConfig.collectRadius = config_.collectRadius;
    pickupConfig.valuePerShard = config_.valuePerShard;
    pickupConfig.maxShards = static_cast<size_t>((std::max)(1, config_.maxShards));
    pickups_.SetConfig(pickupConfig);
    lootField_.SetConfig(config_.loot);
    lootField_.SetGlow(config_.glow);
    // 弾の軌跡のにじみ：武器の枠を使う遊び方だけ、遠征の締めた値から強める（始めと、調整パネルで変えたとき）。
    if (config_.weaponsEnabled && world_.resources.bulletTrailPostEffect_) {
        myEngine::BloomParam& trail = world_.resources.bulletTrailPostEffect_->GetParam();
        // 針の弾は線そのもので光るので、軌跡のにじみを弱める。
        const float needle = NeedleShots() ? config_.glow.needle.bloom : 1.0f;
        trail.intensity = config_.glow.trailBloomIntensity * needle;
        trail.bloomGain = config_.glow.trailBloomGain * needle;
        trail.bloomScatter = (std::clamp)(config_.glow.trailBloomScatter, 0.0f, 0.9f);
        trail.bloomRadius = (std::clamp)(config_.glow.trailBloomRadius, 0.25f, 2.0f);
    }
    // 弾の軌跡の尾：先端と同じ色合いのまま細くなり、最後で消える（にじみは太さに合わせて弱まる）。
    if (config_.weaponsEnabled && world_.resources.bulletManager_) {
        BulletTrailSettings trail = world_.resources.bulletManager_->GetTrailSettings();
        trail.trailTailIntensity = trail.trailHeadIntensity * (std::max)(0.0f, config_.glow.trailTailBrightness);
        trail.colorCurvePower = config_.glow.trailFadeCurve;
        trail.tailWidthScale = trail.headWidthScale * (std::max)(0.0f, config_.glow.trailTailWidth);
        trail.lifetime = config_.glow.trailSeconds;
        trail.playerTrails = !NeedleShots();
        world_.resources.bulletManager_->SetTrailSettings(trail);
    }
    ApplyNeedleLook();
}

void SurvivorRunController::UpdateTuningPanel()
{
#if defined(USE_IMGUI)
    if (autoTest_ == AutoTest::None && world_.resources.input_->IsKeyTriggered(DIK_F2)) {
        tuningOpen_ = !tuningOpen_;
        tuningStatus_.clear();
    }
    // 機体の表（計画書 p13 の A2）。保存・再読込は F2 と同じ。
    if (autoTest_ == AutoTest::None && world_.resources.input_->IsKeyTriggered(DIK_F3)) {
        heroTableOpen_ = !heroTableOpen_;
        tuningStatus_.clear();
    }
    if (heroTableOpen_) {
        ApplyTuningResult(survivor::DrawHeroTable(config_, heroTableOpen_, tuningStatus_));
    }
    if (!tuningOpen_) {
        return;
    }
    const PlayerHeat& heat = world_.resources.player_->GetHeat();
    survivor::TuningSnapshot snapshot;
    snapshot.elapsed = elapsed_;
    snapshot.level = level_;
    snapshot.exp = exp_;
    snapshot.alive = CountAlive().total;
    snapshot.fps = fpsSamples_.empty() ? 0.0f : fpsSamples_.back();
    snapshot.heat = heat.GetHeat();
    snapshot.heatMax = heat.GetMaxHeat();
    snapshot.overheats = heat.GetOverheatCount();
    if (config_.growth.enabled) {
        const auto growth = CurrentGrowth();
        snapshot.growthInterval = growth.interval;
        snapshot.growthCount = growth.count;
        snapshot.growthMaxAlive = growth.maxAlive;
    }
    snapshot.enemyHpScale = EnemyHpScale();
    snapshot.enemySpeedScale = EnemySpeedScale();
    snapshot.configPath = ConfigPath();
    snapshot.levelUps = static_cast<int>(heroLevelUpLog_.size());
    snapshot.pendingLevelUps = heroPendingLevelUps_;
    snapshot.moveSpeed = myEngine::Length(playerVelocity_);
    snapshot.spawnSectors = spawnSectors_;
    ApplyTuningResult(survivor::DrawTuningPanel(config_, tuningOpen_, tuningPause_, tuningStatus_, snapshot));
#endif
}

void SurvivorRunController::ApplyTuningResult(const survivor::TuningPanelResult& result)
{
#if defined(USE_IMGUI)
    if (result.reloadRequested) {
        survivor::SpawnConfig loaded;
        std::string error;
        if (survivor::LoadSpawnConfig(ConfigPath(), loaded, error)) {
            // 武器の枠を使うかは起動の設定（環境変数）のままにする。
            loaded.weaponsEnabled = config_.weaponsEnabled;
            config_ = loaded;
            fileExitOpenSeconds_ = config_.exitOpenSeconds;
            fileRivalEnabled_ = config_.rival.enabled;
            fileHeroStart_ = config_.heroes.start;
            if (WeaponMode()) {
                ApplyStageSettings(stage_);
            }
            tuningStatus_ = "再読込しました";
        } else {
            tuningStatus_ = error;
        }
    }
    if (result.timelineChanged || result.reloadRequested) {
        // 時間割を並べ直し、今の時刻より前の出来事は済んだことにする（計画書 p8 の G2）。
        std::stable_sort(config_.timeline.begin(), config_.timeline.end(),
                         [](const survivor::SpawnConfig::TimelineEvent& a, const survivor::SpawnConfig::TimelineEvent& b) { return a.at < b.at; });
        timelineNext_ = static_cast<size_t>(std::count_if(config_.timeline.begin(), config_.timeline.end(),
                                                          [this](const survivor::SpawnConfig::TimelineEvent& event) { return event.at <= elapsed_; }));
    }
    if (result.changed || result.reloadRequested) {
        // 機体の値（技・最大HP・ショップの強化）を、今の設定から作り直す（K8）。
        if (HeroMode()) {
            RebuildHero(false);
        }
        // 部品の倍率・熱・シールド・欠片を、今の値で作り直す。形態の数値は次に選んだときから効く。
        ConfigurePickups();
        ApplyDamageNumberConfig();
        ApplyParts();
        // 武器の値：構えている武器へ入れ直す（今の熱は控えて戻す）。出口の秒もステージの値を入れる。
        if (WeaponMode() && weaponEquipped_) {
            weaponHeat_[activeSlot_] = world_.resources.player_->GetHeat().Save();
            RefreshSlotsAfterChange(survivor::kWeaponSlots);
            ApplyStageSettings(stage_);
        }
        if (result.changed) {
            tuningStatus_ = "変更あり（未保存）";
        }
    }
    if (result.saveRequested) {
        std::string error;
        tuningStatus_ = survivor::SaveSpawnConfig(ConfigPath(), ConfigForSaving(), error) ? std::string("保存しました") : error;
    }
#else
    (void)result;
#endif
}

void SurvivorRunController::OnEnemyDefeated(const myEngine::Vector3& position)
{
    world_.combat.screenEffectDirector_.TriggerEnemyDefeat(world_.gameplayQueries->WorldToScreenUv(position), 1.0f);
    // 戦意：積んでいる間に倒した数を数える（倍率への反映は RefreshMorale がまとめて行う）。
    if (survivor::LevelOf(survivor::EffectiveLevels(config_.parts, partLevels_), survivor::PartId::Morale) > 0) {
        ++moraleKills_;
    }
}

void SurvivorRunController::QueueWorldVisuals()
{
    if (cleared_ || !world_.resources.neonGridRenderer_) {
        return;
    }
    // 欠片：カメラを向いた小さな菱形。画面の近くのものだけを積む。
    const myEngine::Matrix4x4 cameraWorld = myEngine::Inverse(world_.resources.camera->GetViewMatrix());
    const myEngine::Vector3 cameraRight = myEngine::Normalize({cameraWorld.m[0][0], cameraWorld.m[0][1], cameraWorld.m[0][2]});
    const myEngine::Vector3 cameraUp = myEngine::Normalize({cameraWorld.m[1][0], cameraWorld.m[1][1], cameraWorld.m[1][2]});
    pickups_.Queue(*world_.resources.neonGridRenderer_, cameraRight, cameraUp, world_.resources.camera->GetTranslate(),
                   arenacamera::HalfViewHeight() * arenacamera::kAspect + 2.0f, arenacamera::HalfViewHeight() + 2.0f);
    lootField_.Queue(*world_.resources.neonGridRenderer_, cameraRight, cameraUp, world_.resources.camera->GetTranslate(),
                     arenacamera::HalfViewHeight() * arenacamera::kAspect + 2.0f, arenacamera::HalfViewHeight() + 2.0f);
    QueueBarrier(*world_.resources.neonGridRenderer_, myEngine::Cross(cameraRight, cameraUp));
    QueueEliteRings(*world_.resources.neonGridRenderer_, myEngine::Cross(cameraRight, cameraUp));
    QueueHeroVisuals(*world_.resources.neonGridRenderer_, myEngine::Cross(cameraRight, cameraUp));
    QueueHealPickups(*world_.resources.neonGridRenderer_);
    QueueLevelUpBurst(*world_.resources.neonGridRenderer_);
    QueueRingWarning(*world_.resources.neonGridRenderer_);
    QueueBossDashWarning(*world_.resources.neonGridRenderer_);
    // 予告：輪は自機のまわりに、群れは湧く場所に、赤い破線の円を描く。湧く時刻が近いほど速く点滅する。
    for (const PendingWave& wave : pendingWaves_) {
        const float left = (std::max)(0.0f, wave.at - elapsed_);
        const float blink = 0.5f + 0.5f * std::sin(elapsed_ * (10.0f + 14.0f * (1.0f - left / (std::max)(0.1f, config_.telegraph.lead))));
        const myEngine::Vector3 center = wave.ring ? world_.resources.player_->GetWorldPosition() : wave.center;
        const float radius = wave.ring ? config_.threat.ringRadius : config_.swarmSpread + 1.5f;
        const myEngine::Vector4 color{1.8f, 0.18f, 0.22f, 0.45f + 0.55f * blink};
        constexpr int kDashes = 48;
        for (int n = 0; n < kDashes; n += 2) {
            const float a = 6.2831853f * static_cast<float>(n) / kDashes, b = 6.2831853f * static_cast<float>(n + 1) / kDashes;
            world_.resources.neonGridRenderer_->QueueLine(center + myEngine::Vector3{std::cos(a) * radius, std::sin(a) * radius, -0.3f},
                                                          center + myEngine::Vector3{std::cos(b) * radius, std::sin(b) * radius, -0.3f},
                                                          0.16f, color);
        }
    }
    // 進化の演出：自機から広がる2重の光の輪（形態の色）。
    if (cineMode_ == CineMode::Evolve && formId_ != survivor::FormId::Count) {
        myEngine::Vector4 color = config_.forms[static_cast<size_t>(formId_)].color;
        if (color.w <= 0.0f) {
            color = {0.5f, 1.4f, 1.8f, 1.0f};
        }
        const myEngine::Vector3 center = world_.resources.player_->GetWorldPosition();
        for (int ring = 0; ring < 2; ++ring) {
            const float t = cineTime_ - 0.35f - 0.18f * static_cast<float>(ring);
            if (t < 0.0f) {
                continue;
            }
            const float radius = 0.8f + t * 10.0f;
            const myEngine::Vector4 fade{color.x, color.y, color.z, (std::max)(0.0f, 1.0f - t / 1.2f)};
            constexpr int kSides = 48;
            for (int n = 0; n < kSides; ++n) {
                const float a = 6.2831853f * static_cast<float>(n) / kSides, b = 6.2831853f * static_cast<float>(n + 1) / kSides;
                world_.resources.neonGridRenderer_->QueueLine(center + myEngine::Vector3{std::cos(a) * radius, std::sin(a) * radius, -0.3f},
                                                              center + myEngine::Vector3{std::cos(b) * radius, std::sin(b) * radius, -0.3f},
                                                              0.2f, fade);
            }
        }
    }
    if (!exitOpen_) {
        return;
    }
    // 出口：脈打つ2重の輪。輪の中に入ると区画クリア。
    const float pulse = 0.5f + 0.5f * std::sin(elapsed_ * 5.0f);
    auto circle = [&](float radius, float width, const myEngine::Vector4& color) {
        constexpr int kSides = 40;
        for (int n = 0; n < kSides; ++n) {
            const float a = 6.2831853f * static_cast<float>(n) / kSides, b = 6.2831853f * static_cast<float>(n + 1) / kSides;
            world_.resources.neonGridRenderer_->QueueLine(
                exitPosition_ + myEngine::Vector3{std::cos(a) * radius, std::sin(a) * radius, -0.3f},
                exitPosition_ + myEngine::Vector3{std::cos(b) * radius, std::sin(b) * radius, -0.3f}, width, color);
        }
    };
    circle(config_.exitRadius, 0.22f, {1.6f, 1.25f, 0.35f, 1.0f});
    circle(config_.exitRadius * (0.55f + 0.25f * pulse), 0.14f, {1.2f, 0.95f, 0.25f, 0.8f});
}

void SurvivorRunController::RefreshHud()
{
    if (!hudText_) {
        return;
    }
    const AliveCounts alive = CountAlive();
    std::ostringstream text;
    if (!WeaponMode()) {
        text << "Lv " << level_ << "   ";
    } else {
        // 3ステージの流れ（W8）：今のステージと難しさの段。機体の遊び方では波の数（H1）。
        if (HeroMode()) {
            // 波が無い（1つのステージ。E6）ときは「ステージ」と出す。
            text << (config_.waves.count == 0 ? std::string("ステージ")
                     : IsBossStage()          ? std::string("ボスの波")
                                              : "波 " + std::to_string(stage_ + 1) + "/" + std::to_string(config_.waves.count))
                 << "   ";
        } else {
            text << "ステージ " << stage_ + 1 << "/" << StageCount() << "（" << (IsBossStage() ? "ボス・" : "") << "段" << config_.stages.tier
                 << "）   ";
        }
    }
    // 機体の遊び方では、区画の時計・脅威・敵の数は出さない（波の残りとボスだけ）。
    // 文字が変わるたびに文字の画像が1枚増えて解放されないので、細かく変わる数字を減らして長い出撃でも上限に届かないようにする。
    if (!HeroMode()) {
        text << "区画  " << Clock(elapsed_) << "   脅威 Lv" << threatStage_;
    }
    if (IsRivalActive()) {
        const auto& rival = *world_.resources.enemy_;
        text << (WeaponMode() ? "   ボス " : "   宿敵 ") << (std::max)(0, rival.GetHp() * 100 / (std::max)(1, rival.GetMaxHp())) << "%";
    } else if (!exitOpen_) {
        text << (config_.rival.enabled ? (WeaponMode() ? "   ボスまで " : "   宿敵まで ") : HeroMode() ? "   波の終わりまで " : "   出口まで ")
             << Clock(config_.exitOpenSeconds - elapsed_);
    }
    if (!HeroMode()) {
        text << "   敵 " << alive.total;
    }
    hudText_->SetText(text.str());
    if (qText_) {
        const std::string q = HeroMode() ? DescribeHeroAbilities() : DescribeQ();
        qText_->SetText(q.empty() ? std::string(" ") : q);
    }
    if (expFill_) {
        const float ratio = level_ >= config_.maxLevel
                                ? 1.0f
                                : (std::clamp)(static_cast<float>(exp_) / static_cast<float>(config_.ExpToNextLevel(level_)), 0.0f, 1.0f);
        expFill_->SetSize({static_cast<float>(myEngine::WinApp::kClientWidth) * ratio, 8.0f});
        expFill_->Update();
    }
}

void SurvivorRunController::DrawUi()
{
    ++drawnFrames_;
    if (IsResultVisible() && resultPanel_ && resultText_ && resultMenu_) {
        if (UsesResultScreen()) {
            menuKit_.Draw();
            return;
        }
        myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::kNormal);
        resultPanel_->Draw();
        resultText_->Draw();
        resultMenu_->Draw();
        return;
    }
    if (world_.combat.combatFlow_.GetState() != GameFlowState::Playing || !hudText_) {
        // 自機が倒れた演出の間も、上下の黒い帯は描く。
        DrawCinematic();
        return;
    }
    myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::kNormal);
    if (pauseOpen_) {
        menuKit_.Draw();
        return;
    }
    // 持ち物の画面と拠点の画面を開いている間は、ほかの HUD を描かずにその画面だけを出す（暗幕から透けて読みにくくならないように）。
    if (LevelUpScreenShown()) {
        levelUpScreen_.Draw();
        if ((tutorialStep_ >= 0 && heroLevelUpOpen_ && !levelUpScreen_.IsClosing()) || (inventoryOpen_ && !heroLevelUpOpen_)) {
            menuKit_.Draw();
        }
        DrawCinematic();
        return;
    }
    if (inventoryOpen_ || baseScreenOpen_ || restRoomOpen_ || heroLevelUpOpen_) {
        itemScreen_.Draw();
        DrawCinematic();
        return;
    }
    // ダメージの数字は、HUD の文字より下に描く。
    damageNumbers_.Draw();
    if (expTrack_ && expFill_ && !WeaponMode()) {
        expTrack_->Draw();
        expFill_->Draw();
    }
    // 文字を減らした HUD（計画書 p9 の H4）では、左上の文字と、Q だけの機体の左下の文字を出さない。
    const bool compact = CompactHud();
    if (compact) {
        compactHud_.Draw();
        if (tutorialStep_ >= 0 || tutorialGoalTimer_ > 0.0f) {
            guideKit_.Draw();
        }
    } else {
        hudText_->Draw();
    }
    if (HurtNumbers()) {
        playerNumbers_.Draw();
    }
    if (WeaponMode() && !compact) {
        if (lootText_) {
            lootText_->Draw();
        }
    }
    if (exitOpen_ && exitText_) {
        exitText_->Draw();
    }
    if (qText_ && !(compact && config_.heroes.onlyUltimate) && (HeroMode() || survivor::OwnedQSkill(config_.parts, partLevels_) != survivor::PartId::Count)) {
        qText_->Draw();
    }
    // レリックは Q の部品が無くても出す。
    if (relicText_) {
        relicText_->Draw();
    }
    if (evolveText_) {
        evolveText_->Draw();
    }
    // 予告の「！」：湧く群れの方向へ、画面の端（画面の中なら、その場所）に出す。
    size_t warning = 0;
    for (const PendingWave& wave : pendingWaves_) {
        if (wave.ring || warning >= warningTexts_.size() || !warningTexts_[warning]) {
            continue;
        }
        const myEngine::Vector2 screen = world_.gameplayHud->WorldToScreen(wave.center);
        const float x = (std::clamp)(screen.x, 96.0f, static_cast<float>(myEngine::WinApp::kClientWidth) - 96.0f);
        const float y = (std::clamp)(screen.y, 120.0f, static_cast<float>(myEngine::WinApp::kClientHeight) - 110.0f);
        const float blink = 0.5f + 0.5f * std::sin(elapsed_ * 16.0f);
        warningTexts_[warning]->SetPosition({x - 20.0f, y - 34.0f});
        warningTexts_[warning]->SetAlpha(0.55f + 0.45f * blink);
        warningTexts_[warning]->Draw();
        ++warning;
    }
    // 外す画面は持っている部品を並べるので、左下の積載の表示は出さない。
    if (removalOpen_ && choiceOpen_) {
        loadoutHud_.DrawRemoval();
        return;
    }
    // 武器の枠を使う遊び方では、積載と3択の代わりに武器の枠を出す（機体の遊び方は枠が1つなので出さない。技は自機のまわりと画面の下）。
    if (WeaponMode()) {
        if (!HeroMode()) {
            weaponHud_.Draw();
        }
    } else {
        loadoutHud_.DrawLoadout();
    }
    const bool cardChoice = formChoiceOpen_ || traitChoiceOpen_ || relicChoiceOpen_;
    choiceHud_.Draw(choiceOpen_ || cardChoice, cardChoice ? 0 : pendingChoices_);
    // 案内（3択を開いている間も、暗幕の上に出す）。
    if (hintShowing_ >= 0 && hintPanel_) {
        const float fade = (std::clamp)((std::min)(hintTimer_, kHintSeconds - hintTimer_) / 0.3f, 0.0f, 1.0f);
        myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::kNormal);
        hintPanel_->SetColor({0.01f, 0.03f, 0.05f, 0.80f * fade});
        hintPanel_->Update();
        hintPanel_->Draw();
        hintTexts_[static_cast<size_t>(hintShowing_)]->SetAlpha(fade);
        hintTexts_[static_cast<size_t>(hintShowing_)]->Draw();
    }
    DrawCinematic();
}

void SurvivorRunController::QueueHint(Hint hint)
{
    const size_t index = static_cast<size_t>(hint);
    // 1台だけの版では、文の案内は出さない（はじめての説明で伝える。計画書 p11 の R3）。
    if (hintQueued_[index] || config_.heroes.single) {
        return;
    }
    hintQueued_[index] = true;
    hintQueue_.push_back(hint);
}

void SurvivorRunController::UpdateHints(float dt)
{
    // 特性を選んでいる間は、案内を始めない（最初の移動の案内を、選んだ後に出す）。
    if (traitChoiceOpen_) {
        return;
    }
    if (hintShowing_ >= 0) {
        hintTimer_ += dt;
        if (hintTimer_ < kHintSeconds) {
            return;
        }
        hintShowing_ = -1;
    }
    if (!hintQueue_.empty()) {
        hintShowing_ = static_cast<int>(hintQueue_.front());
        hintQueue_.erase(hintQueue_.begin());
        hintTimer_ = 0.0f;
    }
}

} // namespace gameplay
