#include "game/run/session/SurvivorRunController.h"
#include "GameStartMode.h"
#include "RuntimeProfiler.h"
#include "game/player/TankRunModifiers.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include "game/run/session/SurvivorPracticeBuild.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include "game/settings/UserSettings.h"
#include <algorithm>

namespace gameplay {

using namespace survivorrun;

namespace {
/// @brief 主砲の熱がこの割合を超えたら、案内を出す。
constexpr float kHotRatio = 0.7f;
constexpr float kRivalDefeatTimeScale = 0.3f;
constexpr float kLevelUpTimeScale = 0.2f;
/// @brief 持ち物の画面の、操作の案内の右端。
constexpr float kInventoryHintRight = 1118.0f;
/// @brief 欠片を積む、画面の外の余り。
constexpr float kShardViewMargin = 2.0f;

/// @brief 小分けの組み立てを次の区切りまで進める。まだ続きがあれば真。
bool StepBuild(myEngine::InitializationTask& task)
{
    return !task.Advance();
}
} // namespace

SurvivorRunController::SurvivorRunController(GameWorld& world)
    : world_(world), cinematic_(world_), rival_(world_, config_, state_, cinematic_), hero_(world_, config_, state_, rival_),
      roster_(world_, config_), spawner_(world_, config_, state_, rival_, random_,
                                         {[this](Hint hint) {
                                              QueueHint(hint);
                                          },
                                          [this](int rewards) {
                                              if (config_.heroes.levelUps && rewards > 0) {
                                                  levelUp_.Add(rewards);
                                              }
                                          }}),
      warnings_(world_, config_, state_, spawner_), heals_(world_, config_, random_), look_(world_), pages_(world_, audio_, options_),
      upgradeScreen_(world_, audio_, options_), cards_(config_, hero_),
      levelUp_(world_, config_, state_, hero_, audio_, upgradeScreen_, pages_, random_),
      inventory_(world_, config_, state_, hero_, upgradeScreen_, pages_), shop_(world_, config_, state_, hero_, pages_, random_,
                                                                                {[this] {
                                                                                     stages_.Leave();
                                                                                 },
                                                                                 [this] {
                                                                                     stages_.StartNext();
                                                                                 }}),
      heroSelect_(config_, hero_, roster_, pages_,
                  [this](size_t index) {
                      StartHero(index);
                  }),
      recorder_(world_, config_, state_, options_, hero_, rival_, spawner_, shop_),
      tutorialActions_({world_, config_, state_, hero_, spawner_, pickups_, heals_, levelUp_, audio_, recorder_, random_}),
      tutorial_(world_, tutorialActions_), hud_(world_, config_, state_, hero_, rival_, tutorial_), pause_(world_, menuKit_, audio_, cards_,
                                                                                                           [this](int selection) {
                                                                                                               LeaveRun(selection);
                                                                                                           }),
      result_(world_, config_, state_, menuKit_, audio_, cards_,
              [this](int selection) {
                  LeaveRun(selection);
              }),
      resultText_(world_, config_, state_, hero_, roster_, shop_), sounds_(world_, state_, hero_, rival_, spawner_, hud_, pickups_, audio_),
      killFeel_(world_, config_),
      stages_({world_, config_, state_, hero_, rival_, spawner_, pickups_, heals_, levelUp_, shop_, hud_, random_}),
      rewards_({world_, config_, state_, hero_, spawner_, pickups_, heals_, hud_, tutorial_, random_}),
      tuning_(world_, config_, state_, spawner_, levelUp_, recorder_,
              [this] {
                  ApplyChangedConfig();
              }),
      practice_(world_,
                [this](const char* prefab, const myEngine::Vector3& position, bool chase) {
                    return spawner_.SpawnShape(prefab, position, chase);
                }),
      parts_{world_,
             config_,
             state_,
             random_,
             options_,
             hero_,
             roster_,
             rival_,
             spawner_,
             pickups_,
             heals_,
             separation_,
             look_,
             cinematic_,
             hints_,
             hud_,
             audio_,
             recorder_,
             pages_,
             upgradeScreen_,
             levelUp_,
             inventory_,
             shop_,
             heroSelect_,
             tutorial_,
             tuning_,
             pause_,
             result_,
             [this] {
                 return IsPaused();
             },
             [this] {
                 stages_.FinishWave();
             }},
      menuFlow_(parts_)
{
}

bool SurvivorRunController::IsTitleDemo() const
{
    return world_.titleDemoController->IsTitleDemo();
}

bool SurvivorRunController::IsPlaying() const
{
    return world_.combatFlow->GetState() == GameFlowState::Playing && !state_.cleared;
}

myEngine::InitializationTask SurvivorRunController::BuildInitialization()
{
    // 自機の効果を有効にする（形態・武器の効果は、機体が主武器を構えるときに入れる）。
    TankRunModifiers modifiers{};
    modifiers.enabled = true;
    world_.resources.player_->SetRunModifiers(modifiers);
    world_.developerView.Edit().showPostProfileOverlay = false;
    world_.developerView.Edit().showLevelEditorPreview = false;
    world_.developerView.Edit().showGameDebugConsole = false;
    world_.runVisualSettings->InitializeTankRunVisuals();

    ReadSettings();
    co_await std::suspend_always{};
    for (auto arena = PrepareArena(); StepBuild(arena);) {
        co_await std::suspend_always{};
    }
    ConfigurePickups();
    ConfigureTrails();
    rewards_.ConnectKills();
    spawner_.StartStage();
    for (auto ui = CreateUi(); StepBuild(ui);) {
        co_await std::suspend_always{};
    }
    rewards_.ConnectHits();
    hero_.SetRevivedNotice([this] { return hud_.ShowRevived(); });
    PrepareAutoTest();
    // 音：タイトルの見本では鳴らさない。自動確認は音量0で鳴らして回数だけ数える。
    if (!IsTitleDemo()) {
        audio_.Initialize(config_.audio, options_.IsAutomatic());
    }
    SelectStartHero();
    hints_.SetText(Hint::Move, hero_.ControlsText());
    stages_.ApplySettings(0);
    if (!IsTitleDemo() && (!autoTest_ || autoTest_->StartsAtBase())) {
        heroSelect_.Open();
        StartTutorialIfNeeded();
    }
}

void SurvivorRunController::ReadSettings()
{
    std::string error;
    if (!survivor::LoadSpawnConfig(ConfigPath(), config_, error)) {
        OutputDebugStringA(("[Survivor] " + error + "\n").c_str());
    }
    if (IsTitleDemo()) {
        titleDemo_ = std::make_unique<SurvivorTitleDemo>(world_, config_, state_, spawner_, hero_, rival_, pickups_, heals_, options_);
        titleDemo_->ApplyConfig();
    }
    tuning_.RememberFileValues();
    // MYENGINE_SURVIVOR_HERO=キー：出撃する機体を設定の start から替える（確認用）。
    char heroKey[32]{};
    if (const DWORD length = GetEnvironmentVariableA("MYENGINE_SURVIVOR_HERO", heroKey, sizeof(heroKey)); length > 0 && length < sizeof(heroKey)) {
        config_.heroes.start = heroKey;
        heroFromEnvironment_ = true;
    }
    world_.actorNeonRenderer->SetUltimateGauge(-1.0f, 1.0f);
    tankcontent::Catalog content = tankcontent::DefaultCatalog();
    if (tankcontent::LoadCatalog(kContentPath, content, error)) {
        world_.resources.enemyManager_->SetEnemyCatalog(content);
    }
}

myEngine::InitializationTask SurvivorRunController::PrepareArena()
{
    // レベルデータが置いた敵と出現領域を片付け、宿敵も出さない。
    world_.resources.enemy_->SetRunEncounterEnabled(false);
    world_.resources.enemyManager_->ClearRunActors();
    world_.resources.bulletManager_->ClearAll();

    // カメラは CombatFramePipeline が自機を追い、部屋の外枠（ArenaBounds）からはみ出さないように止める。
    auto& stage = *world_.resources.stage_;
    if (!stage.LoadRunMap(config_.arenaMap)) {
        OutputDebugStringA("[Survivor] arena map could not be loaded\n");
        stage.ClearBlocksForPreview();
    }
    // 壁はここで初めて作る（読めなければ、先に読んである既定のマップで作る）。
    for (auto blocks = stage.BuildBlocks(); StepBuild(blocks);) {
        co_await std::suspend_always{};
    }
    auto& player = *world_.resources.player_;
    player.ResetRunRoomState(kPlayerStart);
    // 熱は基本で持つ。全周のシールドとダッシュは使わない。
    player.GetWeapons().ConfigureHeat(config_.heat);
    player.GetVitality().ConfigureShield({});
    player.GetControls().SetDashButtons(false, false);
    world_.resources.camera->SetTranslate({kPlayerStart.x, kPlayerStart.y, world_.resources.camera->GetTranslate().z});
    world_.resources.camera->Update();
}

myEngine::InitializationTask SurvivorRunController::CreateUi()
{
    hud_.CreateLabels();
    co_await std::suspend_always{};
    // タイトルの見本では画面を開かないので、作らない。
    if (!IsTitleDemo()) {
        pages_.Initialize();
    }
    co_await std::suspend_always{};
    hints_.Initialize();
    co_await std::suspend_always{};
    cinematic_.CreateUi();
    co_await std::suspend_always{};
    warnings_.CreateUi();
    resultText_.CreateUi();
    uiReady_ = true;
    co_await std::suspend_always{};
    recorder_.Start();
    hud_.RefreshLabels();
    QueueHint(Hint::Move);
    for (auto hud = hud_.BuildInitialization(); StepBuild(hud);) {
        co_await std::suspend_always{};
    }
    menuKit_.Initialize();
    co_await std::suspend_always{};
    pause_.Initialize();
    // 強化の画面は板が多いので、使う設定のときだけ作る。
    if (config_.hud.levelUpScreen && !IsTitleDemo()) {
        upgradeScreen_.Initialize();
    }
}

void SurvivorRunController::PrepareAutoTest()
{
    if (!IsTitleDemo()) {
        options_.Read();
    }
    random_.seed(options_.ChooseSeed());
    autoTest_ = MakeSurvivorAutoTest(parts_);
    if (options_.speedTest) {
        speedTest_ = std::make_unique<SurvivorSpeedTest>(parts_);
    }
}

void SurvivorRunController::SelectStartHero()
{
    roster_.Load(options_.IsAutomatic());
    if (!heroFromEnvironment_) {
        // 1台だけの版は、タイトルで選んだ機体。はじめての説明は、説明の文が合う start の機体で行う。そうでない版は、前に選んだ機体。
        const bool chosen = !IsTitleDemo() && !GameStartSession::IsTutorialRequested();
        const std::string key = !config_.heroes.single ? roster_.GetSave().selected : chosen ? GameStartSession::GetHeroKey() : std::string();
        if (!key.empty()) {
            config_.heroes.start = key;
        }
    }
    StartHero(roster_.FindUsable(config_.heroes.start, practice_.IsOn()));
}

void SurvivorRunController::StartHero(size_t index)
{
    if (config_.heroes.heroes.empty() || !hero_.Select(index)) {
        return;
    }
    state_.expRemainder = 0.0f;
    state_.expBonus = 0;
    heals_.ResetStats();
    recorder_.ResetShake();
    options_.ApplyStartBuild(hero_);
    hero_.Deploy();
}

void SurvivorRunController::StartTutorialIfNeeded()
{
    const bool requested = GameStartSession::ConsumeTutorialRequest();
    if (requested && config_.heroes.single && config_.hud.levelUpScreen && !options_.IsAutomatic() && !options_.speedTest && !IsTitleDemo()) {
        tutorial_.Start();
    }
}

void SurvivorRunController::Update(float dt)
{
    myEngine::RuntimeProfiler::CpuScope scope("Survivor Update");
    // 自動で撃つのは、戦っている間に機体の入力を読むとき（UpdateHeroInput）だけ入れる。画面を開いている間は撃たない。
    world_.resources.player_->GetControls().SetAutoFire(false);
    if (world_.combatFlow->GetPhase() != Phase::kMain) {
        // 始まりのフェードインの間も、今の見た目と自機の形にしておく。
        UpdateNeonLook(0.0f);
        UpdateTankLook(0.0f);
        return;
    }
    if (options_.IsAutomatic() && autoTest_ && autoTest_->ReplacesRun()) {
        autoTest_->Update(dt);
        return;
    }
    if (titleDemo_) {
        titleDemo_->Update(dt);
    } else {
        UpdatePanels();
    }
    UpdateCinematic(dt);
    recorder_.SampleFps();
    menuFlow_.Update();
    UpdateScreens(dt);
    if (IsPlaying()) {
        levelUp_.UpdateMoment(dt, IsPaused());
    }
    // 区画の時計・湧き方・欠片は、スローに合わせて遅くし、画面を開いている間は止める。
    const float gameDt = IsPaused() ? 0.0f : dt * GetTimeScale();
    if (IsPlaying()) {
        UpdatePlay(dt, gameDt);
    }
    UpdateOverlays(dt);
    if (world_.combatFlow->IsResultShown() && UpdateResult(dt)) {
        return;
    }
    UpdateAudio(dt);
    UpdateAutoTest(dt);
}

void SurvivorRunController::UpdatePanels()
{
    const bool keys = !options_.IsAutomatic();
    tuning_.Update(keys);
    practice_.DrawPanel(keys, state_.damageDealt, [this] { return DrawPracticeBuild(config_, hero_, [this](size_t index) { StartHero(index); }); });
}

void SurvivorRunController::UpdateCinematic(float dt)
{
    const SurvivorCinematic::Frame frame{world_.combatFlow->IsResultShown(), rival_.IsActive(), config_.hud.cinematicTilt};
    switch (cinematic_.Update(dt, frame, random_)) {
    case SurvivorCinematic::Event::FightStarted:
        QueueHint(Hint::Rival);
        break;
    case SurvivorCinematic::Event::DefeatFinished:
        stages_.DropRivalExperience(cinematic_.GetAnchor());
        if (!autoTest_ || !autoTest_->FinishAtRivalDefeat()) {
            stages_.FinishRival();
        }
        break;
    case SurvivorCinematic::Event::None:
        break;
    }
}

void SurvivorRunController::UpdateScreens(float dt)
{
    if (IsTitleDemo()) {
        // タイトルの後ろでは、入力を読まない。
    } else if (pause_.IsOpen()) {
        pause_.Update(dt);
    } else if (pause_.TryOpen(CanOpenPause(), !tutorial_.IsActive())) {
        // 止めた更新では、ほかの操作を受けない。
    } else if (levelUp_.IsOpen()) {
        levelUp_.Update(dt);
    } else if (shop_.IsOpen()) {
        pages_.ReadInput();
    } else if (IsPlaying()) {
        UpdatePlayScreens(dt);
    }
    // 区画が終わったり倒れたりしたら、持ち物の画面は閉じる。
    if (inventory_.IsOpen() && !IsPlaying()) {
        inventory_.Close();
    }
}

void SurvivorRunController::UpdatePlayScreens(float dt)
{
    // 自動確認の間は、本物のキーボードで開け閉めしない（隠した窓でもキーを読むので）。
    const auto triggered = [this](uint8_t key) {
        return !options_.IsAutomatic() && world_.resources.input_->IsKeyTriggered(key);
    };
    if (heroSelect_.IsOpen()) {
        pages_.ReadInput();
    } else if (!tutorial_.IsActive() && triggered(DIK_TAB)) {
        inventory_.IsOpen() ? inventory_.Close() : inventory_.Open();
    } else if (inventory_.IsOpen()) {
        inventory_.Update(dt);
        if (config_.hud.levelUpScreen && triggered(DIK_ESCAPE)) {
            inventory_.Close();
        }
    } else {
        UpdateHeroInput();
    }
}

void SurvivorRunController::UpdateHeroInput()
{
    auto& input = *world_.resources.input_;
    const bool bot = options_.IsAutomatic();
    // 自動で撃つ：押さなくても、向いている方へ撃ち続ける。説明の動く段と、速さの確認では撃たない。
    const bool autoFire = !bot && !options_.speedTest && config_.heroes.autoFire && usersettings::Get().autoFire && tutorial_.AllowsFiring();
    world_.resources.player_->GetControls().SetAutoFire(autoFire);
    // 速さの確認では、ボットは撃たない（走らせている図形を押さないように）。
    hero_.SetPrimaryHeld(bot ? !options_.speedTest : autoFire || input.IsPress(input.GetMouseState().rgbButtons[0]));
    if (bot ? options_.ultimatePress : input.IsKeyTriggered(DIK_Q) || input.IsGamepadButtonTrigger(XINPUT_GAMEPAD_B)) {
        hero_.UseUltimate();
    }
    options_.ultimatePress = false;
}

void SurvivorRunController::UpdatePlay(float dt, float gameDt)
{
    // はじめての説明の間と試す場では、時計・湧き・欠片を止める。
    const bool guiding = tutorial_.IsActive() || practice_.IsOn();
    state_.elapsed += guiding ? 0.0f : gameDt;
    // 主武器が技の部品の機体は、主武器の武器の弾を撃たない（技が撃つ）。
    world_.resources.player_->GetWeapons().SetFireLocked(hero_.HeroPrimaryLocked());
    hero_.UpdateHeroAbilities(gameDt);
    state_.runSeconds += guiding ? 0.0f : gameDt;
    if (tutorial_.IsActive() && gameDt > 0.0f) {
        tutorial_.Update(gameDt);
    }
    practice_.Update(gameDt, state_.damageDealt);
    recorder_.CountHeat(gameDt);
    if (speedTest_) {
        speedTest_->Update(gameDt);
    } else if (!guiding) {
        UpdateSpawns(gameDt);
    }
    UpdatePickups(gameDt, guiding);
    const PlayerHeat& heat = world_.resources.player_->GetWeapons().GetHeat();
    if (heat.GetHeat() >= heat.GetMaxHeat() * kHotRatio) {
        QueueHint(Hint::Heat);
    }
    hints_.Update(dt);
    if (gameDt > 0.0f) {
        spawner_.UpdateMoveDirection(gameDt);
    }
    UpdateNeonLook(dt);
    world_.resources.bulletManager_->SetBlastShake(config_.hud.blastShake);
    recorder_.CountShake(dt);
    UpdateTankLook(gameDt);
    rival_.UpdateAttacks(gameDt);
    if (gameDt > 0.0f) {
        separation_.Apply(*world_.resources.enemyManager_, *world_.resources.stage_, config_.separation);
        if (!speedTest_) {
            spawner_.UpdateElites(gameDt);
        }
    }
    spawner_.UpdateThreat();
    // 終わる時刻が来たら、ボスの波では宿敵が現れ、ほかの波では波を終える。
    if (!rival_.IsSpawned() && state_.elapsed >= config_.exitOpenSeconds) {
        config_.rival.enabled ? rival_.Spawn() : stages_.FinishWave();
    }
}

void SurvivorRunController::UpdateSpawns(float gameDt)
{
    myEngine::RuntimeProfiler::CpuScope scope("Survivor Spawns");
    spawner_.Update(gameDt);
    if (!IsTitleDemo()) {
        spawner_.UpdateTimeline();
    }
}

void SurvivorRunController::UpdatePickups(float gameDt, bool guiding)
{
    myEngine::RuntimeProfiler::CpuScope scope("Survivor Shards");
    const float magnet = hero_.PerkScale(survivor::PerkStat::Magnet);
    if (!guiding) {
        stages_.AddExperience(pickups_.Update(gameDt, world_.resources.player_->GetWorldPosition(), magnet, false, hero_.Companions(),
                                              hero_.Trait().GatherRadius(hero_.Hero().trait)));
    }
    heals_.Update(gameDt, magnet, [this](int healed, int amount) {
        // 数字では、実際に戻った HP を出す（満タンなら +0）。
        hud_.ShowHeal(healed, "修理 +" + std::to_string(amount));
    });
}

void SurvivorRunController::UpdateOverlays(float dt)
{
    myEngine::RuntimeProfiler::CpuScope scope("Survivor HUD");
    hud_.Update(dt);
    tutorial_.UpdateGoal(dt);
    if (tutorial_.IsGuideVisible()) {
        tutorial_.QueueGuide();
        if (tutorial_.IsActive() && levelUp_.IsOpen()) {
            tutorial_.QueueCardHints(menuKit_, dt);
        }
    }
    if (inventory_.IsOpen() && config_.hud.levelUpScreen) {
        menuKit_.Begin();
        menuKit_.Hints({{{"Esc"}, "B", "もどる"}}, world_.resources.input_->IsGamepadActive(), kInventoryHintRight);
        menuKit_.End();
    }
    hud_.UpdateLabels(dt);
}

bool SurvivorRunController::UpdateResult(float dt)
{
    // 出た最初の更新で、遊んだ記録を書き、解放ポイントを足す。
    if (!resultSeen_) {
        resultSeen_ = true;
        const SurvivorScore score = ComputeScore(config_, state_, rival_.IsDefeated());
        AppendPlayLog(state_.cleared ? "clear" : "dead");
        roster_.Award(hero_.Hero().key, score.total, score.boss);
        recorder_.WriteRunLog(score);
        RefreshResult(world_.combatFlow->GetResultSelection());
    }
    if (UsesResultScreen()) {
        result_.Update(dt);
    } else if (!options_.IsAutomatic() && world_.resources.input_->IsKeyTriggered(DIK_R)) {
        world_.combatFlow->SelectResult(0);
        world_.combatFlow->ConfirmResultSelection();
        return true;
    }
    return false;
}

void SurvivorRunController::UpdateAudio(float dt)
{
    if (IsTitleDemo()) {
        return;
    }
    sounds_.Update(dt);
    killFeel_.Update(dt);
    const char* track = state_.stage == 0 ? "stage1" : "stage2";
    if (heroSelect_.IsOpen()) {
        track = "base";
    } else if (shop_.IsOpen() || world_.combatFlow->IsResultShown()) {
        track = "rest";
    } else if (IsBossStage(config_, state_)) {
        track = "boss";
    }
    audio_.SetMusic(track);
    // 持ち物の画面と調整パネルで止めている間は、音を下げる。
    audio_.Update(dt, inventory_.IsOpen() || tuning_.IsPausing());
}

void SurvivorRunController::UpdateAutoTest(float dt)
{
    myEngine::RuntimeProfiler::CpuScope scope("Survivor AutoTest");
    if (!autoTest_ || !options_.IsAutomatic()) {
        return;
    }
    if (speedTest_ && !heroSelect_.IsOpen()) {
        speedTest_->DrivePlayer();
    } else {
        autoTest_->Update(dt);
    }
}

void SurvivorRunController::UpdateNeonLook(float dt)
{
    look_.Update(dt, config_, tuning_.IsOpen() || practice_.IsOpen(), spawner_.CountAlive().total);
}

void SurvivorRunController::UpdateTankLook(float dt)
{
    std::optional<SurvivorNeonLook::HeroPaint> paint;
    if (hero_.IsReady()) {
        paint = SurvivorNeonLook::HeroPaint{hero_.HeroColor(), hero_.Hero().look.shape};
    }
    look_.UpdatePlayerTank(dt, config_, paint);
    look_.UpdateBossTank(dt, config_);
}

void SurvivorRunController::ConfigurePickups()
{
    SurvivorPickups::Config pickups;
    pickups.magnetRadius = config_.magnetRadius;
    pickups.collectRadius = config_.collectRadius;
    pickups.valuePerShard = config_.valuePerShard;
    pickups.maxShards = static_cast<size_t>((std::max)(1, config_.maxShards));
    pickups.rules = config_.shards;
    pickups_.SetConfig(pickups);
}

void SurvivorRunController::ConfigureTrails()
{
    const auto& glow = config_.glow;
    const bool needle = SurvivorNeonLook::NeedleShots(config_);
    if (world_.resources.bulletTrailPostEffect_) {
        // 針の弾は線そのもので光るので、軌跡のにじみを弱める。
        const float scale = needle ? glow.needle.bloom : 1.0f;
        myEngine::BloomParam& bloom = world_.resources.bulletTrailPostEffect_->GetParam();
        bloom.intensity = glow.trailBloomIntensity * scale;
        bloom.bloomGain = glow.trailBloomGain * scale;
        bloom.bloomScatter = (std::clamp)(glow.trailBloomScatter, 0.0f, 0.9f);
        bloom.bloomRadius = (std::clamp)(glow.trailBloomRadius, 0.25f, 2.0f);
    }
    // 尾は、先端と同じ色合いのまま細くなり、最後で消える（にじみは太さに合わせて弱まる）。
    BulletTrailSettings trail = world_.resources.bulletManager_->GetTrailSettings();
    trail.trailTailIntensity = trail.trailHeadIntensity * (std::max)(0.0f, glow.trailTailBrightness);
    trail.colorCurvePower = glow.trailFadeCurve;
    trail.tailWidthScale = trail.headWidthScale * (std::max)(0.0f, glow.trailTailWidth);
    trail.lifetime = glow.trailSeconds;
    trail.playerTrails = !needle;
    world_.resources.bulletManager_->SetTrailSettings(trail);
    look_.ApplyNeedle(config_);
}

void SurvivorRunController::ApplyChangedConfig()
{
    hero_.Rebuild(false);
    ConfigurePickups();
    ConfigureTrails();
    hud_.ApplyConfig();
    hero_.ReloadNumbers();
    stages_.ApplySettings(state_.stage);
}

void SurvivorRunController::QueueHint(Hint hint)
{
    if (!config_.heroes.single) {
        hints_.Queue(hint);
    }
}

void SurvivorRunController::AppendPlayLog(const char* outcome)
{
    if (!tutorial_.IsActive()) {
        recorder_.AppendPlayLog(outcome);
    }
}

void SurvivorRunController::LeaveRun(int selection)
{
    // 途中でやめた回も、遊んだ記録に残す（結果の画面まで行った回は、もう書いてある）。
    AppendPlayLog("quit");
    audio_.Play("whoosh");
    world_.combatFlow->SelectResult(selection);
    world_.combatFlow->ConfirmResultSelection();
}

bool SurvivorRunController::CanOpenPause() const
{
    return !options_.IsAutomatic() && !options_.speedTest && !IsTitleDemo() && IsPlaying() && !IsPaused() && !world_.resources.player_->IsDead();
}

bool SurvivorRunController::IsPaused() const
{
    return pause_.IsOpen() || pages_.IsOpen() || levelUp_.IsOpen() || inventory_.IsOpen() || tuning_.IsPausing() ||
           cinematic_.GetMode() == SurvivorCinematic::Mode::RivalIntro;
}

float SurvivorRunController::GetTimeScale() const
{
    if (cinematic_.GetMode() == SurvivorCinematic::Mode::RivalDefeat) {
        return kRivalDefeatTimeScale;
    }
    return levelUp_.IsWaiting() ? kLevelUpTimeScale : 1.0f;
}

bool SurvivorRunController::UsesResultScreen() const
{
    return config_.heroes.single && !options_.IsAutomatic();
}

void SurvivorRunController::RefreshResult(int selection)
{
    if (uiReady_ && !UsesResultScreen()) {
        resultText_.Refresh(selection, ComputeScore(config_, state_, rival_.IsDefeated()));
    }
}

void SurvivorRunController::OnEnemyDefeated(const myEngine::Vector3& position)
{
    world_.screenEffects.TriggerEnemyDefeat(world_.gameplayQueries->WorldToScreenUv(position), 1.0f);
}

void SurvivorRunController::QueueWorldVisuals()
{
    if (state_.cleared || !world_.resources.neonGridRenderer_) {
        return;
    }
    auto& renderer = *world_.resources.neonGridRenderer_;
    const auto [cameraRight, cameraUp, cameraForward] = myEngine::GetCameraAxes(world_.resources.camera->GetViewMatrix());
    pickups_.Queue(renderer, cameraRight, cameraUp, world_.resources.camera->GetTranslate(),
                   arenacamera::HalfViewHeight() * arenacamera::kAspect + kShardViewMargin, arenacamera::HalfViewHeight() + kShardViewMargin);
    spawner_.Elites().Queue(config_.elites, state_.elapsed, renderer, cameraForward);
    hero_.QueueHeroVisuals(renderer, cameraForward);
    heals_.Queue(renderer);
    levelUp_.QueueBurst(renderer);
    rival_.QueueDashWarning(renderer);
    warnings_.Queue(renderer);
}

void SurvivorRunController::DrawHeroFrontVisuals(const myEngine::Vector3& cameraForward, const myEngine::Matrix4x4& viewProjection, bool noDepth)
{
    if (!state_.cleared) {
        hero_.DrawHeroFront(*world_.resources.neonGridRenderer_, cameraForward, viewProjection, noDepth);
    }
}

void SurvivorRunController::DrawUi()
{
    ++options_.drawnFrames;
    if (world_.combatFlow->IsResultShown() && uiReady_) {
        UsesResultScreen() ? menuKit_.Draw() : resultText_.Draw();
        return;
    }
    if (world_.combatFlow->GetState() != GameFlowState::Playing || !uiReady_) {
        // 自機が倒れた演出の間も、上下の黒い帯は描く。
        cinematic_.Draw();
        return;
    }
    myEngine::SpriteCommon::GetInstance()->PreDraw(myEngine::BlendMode::Normal);
    if (pause_.IsOpen()) {
        menuKit_.Draw();
        return;
    }
    // 画面を開いている間は、HUD を描かずに、その画面だけを出す（暗幕から透けて読みにくくならないように）。
    if (config_.hud.levelUpScreen && (levelUp_.IsOpen() || inventory_.IsOpen())) {
        upgradeScreen_.Draw();
        const bool cardHints = tutorial_.IsActive() && levelUp_.IsOpen() && !upgradeScreen_.IsClosing();
        if (cardHints || !levelUp_.IsOpen()) {
            menuKit_.Draw();
        }
        cinematic_.Draw();
        return;
    }
    if (pages_.IsOpen()) {
        pages_.Draw();
        cinematic_.Draw();
        return;
    }
    hud_.DrawStatus();
    if (config_.hud.compact && tutorial_.IsGuideVisible()) {
        tutorial_.DrawGuide();
    }
    hud_.DrawPlayerNumbers();
    warnings_.Draw();
    hints_.Draw();
    cinematic_.Draw();
}

} // namespace gameplay
