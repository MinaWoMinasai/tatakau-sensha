#pragma once
#include "InitializationTask.h"
#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/autotest/SurvivorAutoTest.h"
#include "game/run/autotest/SurvivorMenuFlowReporter.h"
#include "game/run/autotest/SurvivorSpeedTest.h"
#include "game/run/autotest/SurvivorTitleDemo.h"
#include "game/run/session/EnemySeparation.h"
#include "game/run/session/SurvivorAudio.h"
#include "game/run/session/SurvivorCinematic.h"
#include "game/run/session/SurvivorHealPickups.h"
#include "game/run/session/SurvivorHero.h"
#include "game/run/session/SurvivorHeroRoster.h"
#include "game/run/session/SurvivorHeroSelect.h"
#include "game/run/session/SurvivorHitRewards.h"
#include "game/run/session/SurvivorInventory.h"
#include "game/run/session/SurvivorItemPages.h"
#include "game/run/session/SurvivorLevelUp.h"
#include "game/run/session/SurvivorNeonLook.h"
#include "game/run/session/SurvivorPauseMenu.h"
#include "game/run/session/SurvivorPickups.h"
#include "game/run/session/SurvivorPractice.h"
#include "game/run/session/SurvivorResultScreen.h"
#include "game/run/session/SurvivorResultText.h"
#include "game/run/session/SurvivorRival.h"
#include "game/run/session/SurvivorRunHud.h"
#include "game/run/session/SurvivorRunParts.h"
#include "game/run/session/SurvivorRunRecorder.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorKillFeel.h"
#include "game/run/session/SurvivorSoundCues.h"
#include "game/run/session/SurvivorSpawnWarnings.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/run/session/SurvivorStageFlow.h"
#include "game/run/session/SurvivorTestOptions.h"
#include "game/run/session/SurvivorTuning.h"
#include "game/run/session/SurvivorTutorial.h"
#include "game/run/session/SurvivorTutorialActions.h"
#include "game/run/session/SurvivorUpgradeCards.h"
#include "game/run/session/SurvivorUpgradeScreen.h"
#include "game/run/session/SurvivorWaveShop.h"
#include "game/session/GameWorld.h"
#include "game/ui/session/NeonMenuKit.h"
#include "game/ui/session/SurvivorHintBanner.h"
#include <memory>
#include <optional>
#include <random>

namespace gameplay {
/// @brief 無限の場（TANK_SURVIVOR）の進行：部品を組み立ててつなぎ、毎フレーム決まった順に動かす。
/// @note ここは順番とつなぎだけ。湧き方・機体・強化・画面・記録などの中身と変数は、それぞれのクラスが持つ。
/// 新しい役割は、ここに足さずにクラスを作ってつなぐ。
class SurvivorRunController {
public:
    explicit SurvivorRunController(GameWorld& world);

    /// @brief 部屋・設定・画面を用意し、出撃を始める。
    /// @note タイトルを止めずに後ろで組み立てられるように、途中で区切って進める。
    myEngine::InitializationTask BuildInitialization();
    /// @brief 出撃を進める。
    /// @param dt 基準時間（秒）。演出の減速を含まない。
    void Update(float dt);
    /// @brief 自機が敵を倒したときに呼ばれる。
    void OnEnemyDefeated(const myEngine::Vector3& position);
    /// @brief 宿敵が倒れたときに CombatFlow から1回呼ばれる。結果画面へは移らず、撃破の演出を始める。
    void OnRivalDefeated()
    {
        rival_.Defeat();
    }

    /// @brief ネオンの格子のパスに、欠片・スパナ・副武器・知らせの線などを積む。
    void QueueWorldVisuals();
    /// @brief 機体の斬撃などを、敵の線の上・自機の下に描く。
    void DrawHeroFrontVisuals(const myEngine::Vector3& cameraForward, const myEngine::Matrix4x4& viewProjection, bool noDepth);
    /// @brief HUD か、開いている画面を描く。
    void DrawUi();

    /// @brief 結果の画面を、管の線の形で出すか。入力もこの画面が受ける。
    bool UsesResultScreen() const;
    /// @brief 結果画面の文字を作り直す。CombatFlow::UpdateResultText から呼ぶ。
    /// @param selection 0 なら「もう1回」、1 なら「タイトルへ」を選んでいる。
    void RefreshResult(int selection);

    /// @brief 宿敵を履帯戦車で描くか。BuildInitialization で設定を読んだ後に使える。
    bool BossTankLook() const
    {
        return SurvivorNeonLook::BossTank(config_);
    }
    /// @brief 戦闘の時間に掛ける倍率（撃破の演出とレベルアップの瞬間はスロー）。
    /// @note CombatFramePipeline が、演出の減速を掛けた後の時間にさらに掛ける。
    float GetTimeScale() const;
    /// @brief ゲームを止めているか。画面を開いている間・調整パネルで止めている間・宿敵の登場の間は真。
    /// @note 止めている間も、スロー演出ではないので画面の色は残す（GameplayQueries・CombatFramePipeline）。
    bool IsPaused() const;
    /// @brief 宿敵と自機の撃破の演出。描画が進み具合を、CombatFramePipeline がカメラを使う。
    SurvivorCinematic& Cinematic()
    {
        return cinematic_;
    }
    /// @brief 宿敵が戦っているか。
    bool IsRivalActive() const
    {
        return rival_.IsActive();
    }

private:
    using Hint = SurvivorHintBanner::Hint;

    // BuildInitialization の段（並びの順に呼ぶ）。
    /// @brief 湧き方の設定と敵戦車の性能を読む。読めなければ既定値で続ける。
    void ReadSettings();
    /// @brief 無限の場の部屋に差し替え、自機とカメラを中央に置く。
    myEngine::InitializationTask PrepareArena();
    myEngine::InitializationTask CreateUi();
    /// @brief 環境変数を読み、選ばれた自動確認を作る。乱数の種もここで決める。
    void PrepareAutoTest();
    /// @brief 出撃する機体を決めて、主武器を構える。
    void SelectStartHero();
    /// @brief 設定の heroes の index 番目の機体で、出撃の準備をし直す（強化・パークは0からになる）。
    void StartHero(size_t index);
    /// @brief 初めての人か、設定で「説明をもう一度」を選んだときに、はじめての説明を始める。
    void StartTutorialIfNeeded();

    // Update の段（並びの順に呼ぶ）。
    /// @brief 開発用の窓（調整・試す場）を描く。
    void UpdatePanels();
    /// @brief 演出を進め、見せ終えたら宿敵の撃破を片付ける。dt は基準時間。
    void UpdateCinematic(float dt);
    /// @brief 開いている画面と、開いていないときの機体の入力を進める。
    void UpdateScreens(float dt);
    /// @brief 戦っている間の、開いている画面・持ち物を開くキー・機体の入力を進める。
    void UpdatePlayScreens(float dt);
    /// @brief 撃つボタンと Q を読む。
    void UpdateHeroInput();
    /// @brief 戦っている間の区画を進める。gameDt は、止めたり遅くしたりした後の時間。
    void UpdatePlay(float dt, float gameDt);
    void UpdateSpawns(float gameDt);
    /// @brief 欠片と回復を動かす。guiding（説明と試す場）の間は、欠片を寄せない。
    void UpdatePickups(float gameDt, bool guiding);
    /// @brief 数字・文字を減らした HUD・説明など、戦場の上に重ねる物を進める。
    void UpdateOverlays(float dt);
    /// @brief 結果の画面。もう1回を選んで作り直すなら真（この更新の残りをしない）。
    bool UpdateResult(float dt);
    void UpdateAudio(float dt);
    void UpdateAutoTest(float dt);

    /// @brief 線と爆発の見た目を、設定と今の敵の数から決める。dt は混み具合をならす時間。
    void UpdateNeonLook(float dt);
    /// @brief 自機と宿敵の戦車の絵を、動きに合わせて進める。
    void UpdateTankLook(float dt);
    /// @brief 欠片の引き寄せを、設定から渡し直す。
    void ConfigurePickups();
    /// @brief 弾の軌跡のにじみと尾・針の弾の見た目を、設定から渡し直す。
    void ConfigureTrails();
    /// @brief 調整パネルで変えた設定を、機体・欠片・HUD に渡し直す。
    void ApplyChangedConfig();
    /// @brief 案内を出す順番に並べる。1台だけの版では何もしない（はじめての説明で伝える）。
    void QueueHint(Hint hint);
    /// @brief 今、止める画面を開けるか（戦っている間で、ほかの画面を開いていない）。
    bool CanOpenPause() const;
    /// @brief 遊んでいる途中か（結果・撃破の演出・波の間でない）。
    bool IsPlaying() const;
    bool IsTitleDemo() const;
    /// @brief 遊んだ記録を1行残す（はじめての説明の間は残さない）。
    void AppendPlayLog(const char* outcome);
    /// @brief 次の場面へ移る（0 もう1回、1 タイトル）。
    void LeaveRun(int selection);

    GameWorld& world_;
    survivor::SpawnConfig config_;
    SurvivorRunState state_;
    std::mt19937 random_{1};
    SurvivorTestOptions options_;

    // 戦場：宿敵・機体・湧き方・床の物・見た目。
    SurvivorCinematic cinematic_;
    SurvivorRival rival_;
    SurvivorHero hero_;
    SurvivorHeroRoster roster_;
    SurvivorSpawner spawner_;
    SurvivorSpawnWarnings warnings_;
    SurvivorPickups pickups_;
    SurvivorHealPickups heals_;
    EnemySeparation separation_;
    SurvivorNeonLook look_;

    // 画面と音。
    SurvivorHintBanner hints_;
    SurvivorAudio audio_;
    NeonMenuKit menuKit_;
    SurvivorItemPages pages_;
    SurvivorUpgradeScreen upgradeScreen_;
    SurvivorUpgradeCards cards_;
    SurvivorLevelUp levelUp_;
    SurvivorInventory inventory_;
    SurvivorWaveShop shop_;
    SurvivorHeroSelect heroSelect_;
    SurvivorRunRecorder recorder_;
    SurvivorTutorialActions tutorialActions_;
    SurvivorTutorial tutorial_;
    SurvivorRunHud hud_;
    SurvivorPauseMenu pause_;
    SurvivorResultScreen result_;
    SurvivorResultText resultText_;
    SurvivorSoundCues sounds_;
    SurvivorKillFeel killFeel_;

    // 出撃の流れと、当てた・倒したときに起きること。
    SurvivorStageFlow stages_;
    SurvivorHitRewards rewards_;

    // 開発用：調整の窓・試す場・自動確認。
    SurvivorTuning tuning_;
    SurvivorPractice practice_;
    SurvivorRunParts parts_;
    SurvivorMenuFlowReporter menuFlow_;
    std::unique_ptr<SurvivorAutoTest> autoTest_;
    std::unique_ptr<SurvivorSpeedTest> speedTest_;
    /// @brief タイトルの後ろの見本のときだけある。
    std::unique_ptr<SurvivorTitleDemo> titleDemo_;

    /// @brief 画面の文字と板を作り終えたか（組み立ての途中で描かない）。
    bool uiReady_ = false;
    /// @brief 出撃する機体を環境変数で決めたか。
    bool heroFromEnvironment_ = false;
    bool resultSeen_ = false;
};
} // namespace gameplay
