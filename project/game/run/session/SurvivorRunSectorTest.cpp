#include "game/run/session/SurvivorRunController.h"
#include "game/run/session/SurvivorRunShared.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>

// 区画の自動確認（MYENGINE_SURVIVOR_AUTOTEST=1）。ボットが区画を最後まで遊び、決まった時刻や初めての場面で画面を保存し、
// 測った値を autotest.json に書いて終了する。1回の更新の流れは UpdateSectorAutoTest にある。

namespace gameplay {

using namespace survivorrun;

namespace {
// 区画の自動確認で画面を保存する時刻（秒）。
constexpr std::array<float, 3> kSectorCaptureSeconds{30.0f, 125.0f, 183.0f};
// 区画の自動確認を打ち切る目安の時刻（秒）。
constexpr float kSectorAutoTestExitSeconds = 240.0f;

/// @brief 調整パネルの保存：設定を前のファイルの上へ書いて読み戻し、全部の値が同じになるか。
/// 値を切った物（前のファイルの値が残りやすい）と、ふだん使わない値を入れた物でも確かめる。
bool ConfigSurvivesSaving(const survivor::SpawnConfig& config)
{
    const std::string path = std::string(kAutoTestDirectory) + "/config_roundtrip.json";
    std::error_code ignored;
    std::filesystem::copy_file(ConfigPath(), path, std::filesystem::copy_options::overwrite_existing, ignored);
    const auto survives = [&path](const survivor::SpawnConfig& saved) {
        std::string error;
        survivor::SpawnConfig loaded;
        return survivor::SaveSpawnConfig(path, saved, error) && survivor::LoadSpawnConfig(path, loaded, error) &&
               survivor::SpawnConfigText(survivor::SpawnConfig{}) != survivor::SpawnConfigText(saved) && loaded.heroes.heroes.size() == saved.heroes.heroes.size() &&
               survivor::SpawnConfigText(loaded) == survivor::SpawnConfigText(saved);
    };
    survivor::SpawnConfig off = config;
    off.growth.enabled = off.glow.neon.enabled = off.hud.compact = off.hud.hurtNumbers = off.hud.levelUpScreen = off.hud.levelUpEffect = false;
    off.spawnForward = off.spawnSide = off.spawnBack = 0.0f;
    off.separation = {};
    off.heroes.healDropHeal = off.heroes.fillerHeal = off.heroes.fillerPower = 0.0f;
    off.heroes.fillerMaxHp = 0;
    off.timeline.clear();

    survivor::SpawnConfig more = config;
    for (survivor::HeroDefinition& hero : more.heroes.heroes) {
        hero.walkSpeed = 3.5f;
        hero.critChance = 0.2f;
        hero.innatePerk = "crit";
        hero.innatePerkTier = 2;
    }
    survivor::PerkDefinition all{"testAll", "全部入り", "確認用", 321, 2, {}};
    for (size_t i = 0; i < survivor::kPerkStatCount; ++i) {
        const auto stat = static_cast<survivor::PerkStat>(i);
        all.effects.push_back({stat, survivor::GetPerkStatInfo(stat).max});
    }
    more.shop.perks.insert(more.shop.perks.begin(), all);
    survivor::SubWeaponConfig::ForEach(more.subWeapons, [](survivor::SubWeapon, auto& numbers) {
        using Numbers = std::remove_reference_t<decltype(numbers)>;
        const auto toHigh = [](const char*, const char*, auto& value, auto, auto high) { value = high; };
        Numbers::Fields(numbers, toHigh);
        for (auto& tier : numbers.tiers) {
            Numbers::Tier::Fields(tier, toHigh);
        }
    });
    return survives(config) && survives(off) && survives(more);
}
} // namespace

void SurvivorRunController::UpdateSectorAutoTest(float dt)
{
    // 部屋の中央の周りを回りながら近い敵を撃ち続け、近くの欠片は拾いに行く。自機は無敵。
    auto& player = *world_.resources.player_;
    // 速さの確認では、出撃した後のボットは左右へ走るだけ。
    if (test_.speedTest && !baseScreenOpen_ && hero_ >= 0) {
        RunForSpeedTest();
        return;
    }
    if (heroLevelUpOpen_) {
        AnswerLevelUp();
        return;
    }
    if (CaptureFirstScenes()) {
        return;
    }
    // 拠点と休憩部屋の間は、区画の時間を進めない。
    if (baseScreenOpen_) {
        OperateBaseScreen();
        return;
    }
    if (restRoomOpen_) {
        OperateRestRoom();
        return;
    }
    test_.time += dt;
    const BotPlan plan = PlanBotMove();
    CountHomingTurns();
    CaptureTuningPanel();
    // 機体（計画書 p4 の K0）：Q はゲージが満タンになったら押す（次の更新で使う）。
    test_.ultimatePress = IsUltimateFull();
    CheckHealthRules();
    // 技の画面：必殺技を、効いている途中で1回保存する。
    if (CanCapture() && !test_.barrageCaptured && UltimateActive() && UltimateBehavior().SecondsLeft() < Ultimate().duration * 0.6f) {
        RequestCapture("hero_barrage");
        test_.barrageCaptured = true;
    }
    MeasureSpeeds(dt, plan.goalDistance);
    CaptureElites();
    player.SetDemoInput(true, plan.move, plan.aim, true, false);
    test_.maxHeat = (std::max)(test_.maxHeat, player.GetHeat().GetHeat());
    CheckInventoryScreen(dt);
    // 長砲身：5秒ごとに0.7秒、右クリックを押してため撃ちする。
    player.SetDemoSpecialHold(player.HasRailChargeForm() && std::fmod(test_.time, 5.0f) < 0.7f);
    CheckShield();
    KeepBulletStats();
    CaptureHintsAndCinematics();
    ApplyPlannedDamage();
    CaptureThreats();
    SampleSector();

    if (state_.cleared && !restRoomOpen_ && test_.clearedTime < 0.0f) {
        test_.clearedTime = test_.time;
    }
    // 機体の遊び方で波を全部通すときは、波の秒の合計とボスの分だけ長く待つ。
    const float fullRunSeconds =
        config_.waves.seconds * static_cast<float>(config_.waves.count) + config_.waves.bossDelay + 300.0f;
    const bool timedOut = test_.time > kSectorAutoTestExitSeconds + (test_.fullRun ? fullRunSeconds : 90.0f);
    if ((test_.clearedTime >= 0.0f && test_.time - test_.clearedTime > 1.5f) || timedOut) {
        if (!test_.captureQueued) {
            RequestCapture(state_.cleared ? "cleared" : "timeout");
            test_.captureQueued = true;
            return;
        }
        if (!CanCapture()) {
            return;
        }
        WriteSectorResult();
        test_.mode = AutoTest::None;
        PostQuitMessage(0);
    }
}

void SurvivorRunController::ClickScreen(const SurvivorItemScreen::Hit& hit)
{
    const myEngine::Vector2 at = itemScreen_.CenterOf(hit);
    DriveScreenPointer(at, false, false, 0);
    DriveScreenPointer(at, true, false, 0);
    DriveScreenPointer(at, false, false, 0);
}

void SurvivorRunController::RunForSpeedTest()
{
    auto& player = *world_.resources.player_;
    // 自機は右へ全力で走る（最高速度を測る）。右の端に近づいたら左へ戻る。
    const float x = player.GetWorldPosition().x;
    if (x > kSpawnMaxX - 8.0f) {
        test_.speedTestLeft = true;
    } else if (x < kSpawnMinX + 8.0f) {
        test_.speedTestLeft = false;
    }
    player.SetDemoInput(true, {test_.speedTestLeft ? -1.0f : 1.0f, 0.0f}, player.GetWorldPosition() + myEngine::Vector3{6.0f, 0.0f, 0.0f}, false, false);
}

void SurvivorRunController::AnswerLevelUp()
{
    // 最初の1回は画面を保存してから選ぶ。
    if (!CanCapture()) {
        return;
    }
    // 新しい強化の画面（計画書 p9 の L1）：入力を受けない間と、プレビューが動き出すまで少し待つ（最初の数回は長め）。
    if (LevelUpScreenOn() && !levelUpScreen_.IsClosing() && levelUpScreen_.GetAge() < (heroLevelUpLog_.size() < 3 ? 2.0f : 0.4f)) {
        return;
    }
    if (heroLevelUpLog_.empty() && !test_.levelUpCaptured) {
        test_.levelUpCaptured = true;
        RequestCapture("hero_levelup");
        return;
    }
    // 新しい強化の画面（計画書 p9 の L1）：始めの4回は、選ぶ札を替えて画面を保存する。
    // MYENGINE_SURVIVOR_PREVIEWS=1 なら、最初の画面で全部のプレビューを1つずつ保存する。
    if (LevelUpScreenOn() && !levelUpScreen_.IsClosing()) {
        if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_PREVIEWS", nullptr, 0) > 0 &&
            test_.previewNext < SurvivorLevelUpScreen::IconNames().size()) {
            const std::string& key = SurvivorLevelUpScreen::IconNames()[test_.previewNext++];
            levelUpScreen_.ShowPreview(key, 5, test_.previewNext % 2 == 0, 3.2f);
            RequestCapture("preview_" + key);
            return;
        }
        if (test_.levelUpShots <= heroLevelUpLog_.size() && heroLevelUpLog_.size() >= 1 && heroLevelUpLog_.size() <= 4) {
            test_.levelUpShots = heroLevelUpLog_.size() + 1;
            levelUpScreen_.Select(heroLevelUpLog_.size() % 3);
            levelUpScreen_.ShowPreview(OfferCard(heroLevelUpOffers_[levelUpScreen_.GetSelected()]).icon, 3, false, 2.0f);
            RequestCapture("hero_levelup_" + std::to_string(heroLevelUpLog_.size() + 1));
            return;
        }
    }
    // 主武器の強化（E5 の拡散連射は7段）、次に副武器（E4）を確かめるため、並んでいればその順に選ぶ。
    // MYENGINE_SURVIVOR_PICK=perk なら、パークを先に選ぶ（パークの段と埋め草を確かめる。計画書 p8 の F1）。
    wchar_t pickMode[8]{};
    const bool pickSet = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_PICK", pickMode, 8) > 0;
    const bool perkFirst = pickSet && std::wstring(pickMode) == L"perk";
    // MYENGINE_SURVIVOR_PICK=skill なら、専用スキルを先に選ぶ（計画書 p8 の F2）。
    const bool skillFirst = pickSet && std::wstring(pickMode) == L"skill";
    // MYENGINE_SURVIVOR_PICK=newsub なら、F3 で足した副武器（迫撃砲・随伴機・火炎放射・衝撃の輪）を先に選ぶ。
    const bool newSubFirst = pickSet && std::wstring(pickMode) == L"newsub";
    // MYENGINE_SURVIVOR_PICK=newperk なら、F4 で足したパーク（会心・大きさ・経験値・反応装甲・予備の動力）を先に選ぶ。
    const bool newPerkFirst = pickSet && std::wstring(pickMode) == L"newperk";
    size_t pick = 0;
    int best = 0;
    for (size_t i = 0; i < heroLevelUpOffers_.size(); ++i) {
        const ShopOffer& offer = heroLevelUpOffers_[i];
        const bool perk = !offer.upgrade && !offer.sub && !offer.skill && offer.filler == Filler::None;
        const bool newSub = offer.sub && offer.index >= static_cast<int>(survivor::SubWeapon::Mortar);
        const bool newPerk = perk && offer.index >= static_cast<int>(FirstNewPerk());
        const int score = (perkFirst && perk) || (skillFirst && offer.skill) || (newSubFirst && newSub) || (newPerkFirst && newPerk) ? 3
                          : offer.upgrade && offer.index == 0                                          ? 2
                          : offer.sub                                                                  ? 1
                                                                                                       : 0;
        if (score > best) {
            best = score;
            pick = i;
        }
    }
    // 新しい強化の画面では、決めてから閉じる演出（計画書 p9 の L2）を通す。途中の画面を1回保存する。
    if (LevelUpScreenOn()) {
        if (!levelUpScreen_.IsClosing()) {
            levelUpScreen_.Pick(pick);
        } else if (LevelUpEffectOn() && !test_.levelUpCloseCaptured && heroLevelUpLog_.size() >= 1 && levelUpScreen_.GetClosing() >= 0.12f) {
            test_.levelUpCloseCaptured = true;
            RequestCapture("hero_levelup_close");
        }
        return;
    }
    ChooseHeroLevelUp(pick);
    if (heroLevelUpOpen_) {
        RefreshHeroLevelUp();
    }
}

bool SurvivorRunController::CaptureFirstScenes()
{
    // レベルアップの瞬間の輪（計画書 p9 の L2）を1回保存する。
    if (levelUpDelay_ > 0.0f && levelUpBurstAge_ >= 0.12f && !test_.levelUpBurstCaptured && CanCapture()) {
        test_.levelUpBurstCaptured = true;
        RequestCapture("hero_levelup_burst");
    }
    // 時間割の出来事（E6）：起きた1.5秒後に画面を保存する（timeline_1.png から順に）。
    if (spawner_.GetStats().timelineEvents > test_.timelineSeen) {
        test_.timelineSeen = spawner_.GetStats().timelineEvents;
        test_.timelineCaptureAt = state_.elapsed + 1.5f;
    }
    if (test_.timelineCaptureAt >= 0.0f && state_.elapsed >= test_.timelineCaptureAt && CanCapture()) {
        test_.timelineCaptureAt = -1.0f;
        RequestCapture("timeline_" + std::to_string(test_.timelineSeen));
        return true;
    }
    // MYENGINE_SURVIVOR_HEALDEMO=1：出撃して5秒で、自機の左上に小さいスパナ、右上に中ボスのスパナを置く（まだ敵の少ない所で見た目を確かめる）。
    if (!test_.healDemoDone && !baseScreenOpen_ && state_.elapsed >= 5.0f) {
        test_.healDemoDone = true;
        if (GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_HEALDEMO", nullptr, 0) > 0) {
            const myEngine::Vector3 self = world_.resources.player_->GetWorldPosition();
            healPickups_.Place(self + myEngine::Vector3{-7.0f, 4.0f, 0.0f}, false);
            healPickups_.Place(self + myEngine::Vector3{7.0f, 4.0f, 0.0f}, true);
        }
    }
    // MYENGINE_SURVIVOR_LOOKDEMO=1：見た目を測るための写真（計画書 p10 の13章）。
    if (test_.lookDemoState < 22 && !baseScreenOpen_ && GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_LOOKDEMO", nullptr, 0) > 0 && UpdateLookDemo()) {
        return true;
    }
    // MYENGINE_SURVIVOR_ABILITYDEMO=1：出撃している機体の技の写真（計画書 p16）。
    if (!baseScreenOpen_ && GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_ABILITYDEMO", nullptr, 0) > 0 && UpdateAbilityDemo()) {
        return true;
    }
    // 自機の上の数字（計画書 p9 の H3）：被弾・回復・立ち直りが初めて出たら、少し後に一度ずつ画面を保存する。
    if (HurtNumbers() && CanCapture()) {
        auto shown = [&](SurvivorPlayerNumbers::Kind kind, bool& captured, const char* name) {
            const float age = playerNumbers_.GetNewestAge(kind);
            if (captured || age < 0.06f || age > 0.25f) {
                return false;
            }
            captured = true;
            RequestCapture(name);
            return true;
        };
        if (shown(SurvivorPlayerNumbers::Kind::Hurt, test_.hurtCaptured, "number_hurt") ||
            shown(SurvivorPlayerNumbers::Kind::Heal, test_.healNumberCaptured, "number_heal") ||
            shown(SurvivorPlayerNumbers::Kind::Revive, test_.reviveCaptured, "number_revive")) {
            return true;
        }
    }
    // スパナ（計画書 p8 の F5）が初めて落ちたら、少し後に一度だけ画面を保存する。
    if (!test_.healPickupCaptured && !healPickups_.GetPickups().empty() && healPickups_.GetPickups().front().age >= 0.6f && CanCapture()) {
        test_.healPickupCaptured = true;
        RequestCapture("heal_pickup");
        return true;
    }
    // 副武器が2つ以上動き出したら、一度だけ画面を保存する（出撃して15秒たってから。MYENGINE_SURVIVOR_SUBS で始めから持つときも、拠点の画面を撮らない）。
    if (!test_.subWeaponCaptured && !baseScreenOpen_ && state_.elapsed >= 15.0f && CanCapture() &&
        CountOwnedSubWeapons() >= 2) {
        test_.subWeaponCaptured = true;
        RequestCapture("hero_subweapons");
        return true;
    }
    return false;
}

void SurvivorRunController::OperateBaseScreen()
{
    if (!CanCapture()) {
        return;
    }
    // 機体の遊び方の拠点（K6）：画面を保存し、解放ポイントを足して最初の候補の機体を解放してみてから、
    // 決めた機体（設定の start か MYENGINE_SURVIVOR_HERO）を選び直して画面を保存し、出撃する。
    const std::string start = config_.heroes.start;
    if (test_.heroBaseState == 0) {
        RequestCapture("hero_select");
        test_.heroBaseState = 1;
    } else if (test_.heroBaseState == 1) {
        const std::vector<int> candidates = survivor::HeroUnlockCandidates(heroSave_, config_.heroes.heroes);
        if (!candidates.empty()) {
            const survivor::HeroDefinition& target = config_.heroes.heroes[static_cast<size_t>(candidates.front())];
            heroSave_.points = (std::max)(heroSave_.points, target.unlockCost);
            const std::vector<int> order = HeroCardOrder();
            const auto card = std::find(order.begin(), order.end(), candidates.front());
            if (card != order.end()) {
                ClickScreen({SurvivorItemScreen::Zone::Card, static_cast<int>(card - order.begin())});
                ClickScreen({SurvivorItemScreen::Zone::Button, 1});
            }
            test_.unlockOk = survivor::IsHeroUnlocked(heroSave_, target) && heroSave_.points == 0;
        }
        // 決めた機体を選び直す（解放で選び替わったので）。
        const std::vector<int> order = HeroCardOrder();
        const int wanted = survivor::FindHero(config_.heroes.heroes, start);
        const auto card = std::find(order.begin(), order.end(), wanted);
        if (card != order.end()) {
            ClickScreen({SurvivorItemScreen::Zone::Card, static_cast<int>(card - order.begin())});
        }
        RequestCapture("hero_select_after");
        test_.heroBaseState = 2;
    } else {
        ClickScreen({SurvivorItemScreen::Zone::Button, 0});
    }
}

void SurvivorRunController::OperateRestRoom()
{
    if (!CanCapture()) {
        return;
    }
    if (test_.restState == 0) {
        RequestCapture("wave_break");
        test_.restState = 1;
    } else if ((test_.restState == 1 || test_.restState == 4)) {
        // 機体の遊び方の波の間（ショップ）：修理を押せれば押し（体力の決まりの確認で傷が付いている）、
        // 買える物を安い順に買い、残りが多ければ3回まで引き直してまた買う。画面を保存する（波の間ごとに毎回）。
        ClickScreen({SurvivorItemScreen::Zone::Button, 2});
        auto buyAll = [&] {
            for (int guard = 0; guard < 12; ++guard) {
                int cheapest = -1;
                for (size_t i = 0; i < shopOffers_.size(); ++i) {
                    const int price = OfferPrice(shopOffers_[i]);
                    if (price <= state_.points && (cheapest < 0 || price < OfferPrice(shopOffers_[static_cast<size_t>(cheapest)]))) {
                        cheapest = static_cast<int>(i);
                    }
                }
                if (cheapest < 0) {
                    return;
                }
                ClickScreen({SurvivorItemScreen::Zone::Grid, cheapest});
            }
        };
        buyAll();
        for (int reroll = 0; reroll < 3 && state_.points >= RerollPrice() + 150; ++reroll) {
            ClickScreen({SurvivorItemScreen::Zone::Button, 3});
            buyAll();
        }
        RequestCapture("wave_break_after");
        test_.restState = 2;
    } else if (test_.restState == 2 || test_.restState == 4) {
        // 3ステージを通す確認では、ボスステージまで「次へ進む」、ボスを倒した後の休憩部屋で帰る。ボタンを押して進む。
        const bool next = test_.fullRun && !IsBossStage(config_, state_);
        test_.restState = next ? 4 : 3;
        ClickScreen({SurvivorItemScreen::Zone::Button, next ? 1 : 0});
    }
}

SurvivorRunController::BotPlan SurvivorRunController::PlanBotMove()
{
    const myEngine::Vector3 position = world_.resources.player_->GetWorldPosition();
    BotPlan plan;
    myEngine::Vector3& aim = plan.aim;
    aim = position + myEngine::Vector3{6.0f, 0.0f, 0.0f};
    if (const ExpEnemy* nearest = world_.resources.enemyManager_->FindNearestEnemy(position, 30.0f)) {
        aim = nearest->GetWorldPosition();
    }
    // 宿敵がいて近ければ、宿敵を撃つ。
    if (rival_.IsActive()) {
        const myEngine::Vector3 rival = world_.resources.enemy_->GetWorldPosition();
        if (myEngine::Length(myEngine::Vector3{rival.x - position.x, rival.y - position.y, 0.0f}) < 30.0f) {
            aim = rival;
        }
    }
    myEngine::Vector3 goal{};
    myEngine::Vector3 shard{};
    if (rival_.IsActive()) {
        // 宿敵がいる間は、宿敵から8ほど離れた位置へ寄る。
        const myEngine::Vector3 rival = world_.resources.enemy_->GetWorldPosition();
        myEngine::Vector3 away{position.x - rival.x, position.y - rival.y, 0.0f};
        const float distance = myEngine::Length(away);
        goal = distance > 0.1f ? rival + away * (8.0f / distance) : rival;
    } else if (healPickups_.FindNearest(position, 14.0f, shard)) {
        // スパナ（計画書 p8 の F5）は欠片より先に拾いに行く。
        goal = shard;
    } else if (pickups_.FindNearest(position, 12.0f, shard)) {
        goal = shard;
    } else {
        const float angle = test_.time * 0.35f;
        goal = {44.0f + std::cos(angle) * 18.0f, 28.0f + std::sin(angle) * 11.0f, 0.0f};
    }
    const myEngine::Vector3 toGoal{goal.x - position.x, goal.y - position.y, 0.0f};
    plan.goalDistance = myEngine::Length(toGoal);
    if (plan.goalDistance > 0.5f) {
        plan.move = {toGoal.x / plan.goalDistance, toGoal.y / plan.goalDistance};
    }
    return plan;
}

void SurvivorRunController::CountHomingTurns()
{
    // 誘導：誘導の武器を構えている間、自機の弾の向きが飛んでいる途中で変わった回数を数える。
    if (const survivor::WeaponDefinition* weapon = ActiveWeapon(); weapon && weapon->homingPower > 0.0f) {
        for (const Bullet* bullet : world_.resources.bulletManager_->GetBulletPtrs()) {
            if (!bullet || bullet->IsDead() || bullet->GetOwner() != kPlayer || myEngine::Length(bullet->GetMove()) < 0.001f) {
                continue;
            }
            const myEngine::Vector3 direction = myEngine::Normalize(bullet->GetMove());
            const auto [entry, added] = test_.homingDirections.try_emplace(bullet->GetCollisionId(), direction);
            if (!added && myEngine::Length(entry->second - direction) > 0.002f) {
                ++test_.homingTurns;
            }
            entry->second = direction;
        }
    } else {
        test_.homingDirections.clear();
    }
}

void SurvivorRunController::CaptureTuningPanel()
{
    // 調整パネル：ステージ1の8秒から1秒だけ開いて、画面を保存する（止めない）。
    if (state_.stage == 0) {
        const bool show = state_.elapsed >= 8.0f && state_.elapsed < 9.0f;
        tuningPause_ = false;
        tuningOpen_ = show;
        if (show && !test_.tuningCaptured && state_.elapsed >= 8.5f && CanCapture()) {
            RequestCapture("tuning");
            test_.tuningCaptured = true;
        }
    }
}

void SurvivorRunController::CheckHealthRules()
{
    auto& player = *world_.resources.player_;
    // 体力の決まり（H6・H7）：5秒で一度だけ無敵を外し、同じ相手から2回・別の相手から2回当てて、1回の上限・同じ相手の間隔・
    // 1秒の上限で削られるか、傷の分だけ HP が戻らないかを見る。
    if (!test_.healthChecked && test_.time >= 5.0f) {
        test_.healthChecked = true;
        ApplyHeroHealthRules();
        const int maxHp = player.GetMaxHp();
        player.HealRunPlayer(maxHp);
        player.SetDebugNoDamage(false);
        std::array<int, 4> taken{};
        const std::array<std::pair<uint64_t, uint32_t>, 4> hits{{{0xA1, 1000}, {0xA1, 5}, {0xA2, 1000}, {0xA3, 5}}};
        for (size_t i = 0; i < hits.size(); ++i) {
            const int before = player.GetHp();
            player.TakeSurvivorHit(hits[i].first, hits[i].second);
            taken[i] = before - player.GetHp();
        }
        player.SetDebugNoDamage(true);
        const int wound = player.GetSurvivorWound();
        player.HealRunPlayer(maxHp);
        test_.healthCheck << "{\"maxHp\":" << maxHp << ",\"taken\":[" << taken[0] << "," << taken[1] << "," << taken[2] << ","
                         << taken[3] << "],\"wound\":" << wound << ",\"hpAfterHeal\":" << player.GetHp() << "}";
    }
}

void SurvivorRunController::MeasureSpeeds(float dt, float goalDistance)
{
    const myEngine::Vector3 position = world_.resources.player_->GetWorldPosition();
    // 動こうとしている間（目標が遠い）だけ、動いた距離を足す。
    if (dt > 0.0f && test_.time > 1.0f && goalDistance > 2.0f) {
        const float distance = myEngine::Length(myEngine::Vector3{position.x - test_.lastPosition.x, position.y - test_.lastPosition.y, 0.0f});
        // 部屋を移ったときの飛びは数えない。
        if (distance < dt * 100.0f) {
            test_.moveDistance += distance;
            test_.moveSeconds += dt;
            if (test_.playerSpeeds.size() < 100000) {
                test_.playerSpeeds.push_back(distance / dt);
            }
        }
    }
    test_.lastPosition = position;
    // 図形の速さ（寄ってくる四角・三角・五角）。資源・大きな跳び（押し飛ばし）は除く。
    if (dt > 0.0f) {
        std::unordered_map<uint64_t, myEngine::Vector3> seen;
        for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead() || enemy->IsRunResource()) {
                continue;
            }
            const ExpEnemyType type = enemy->GetType();
            const int kind = type == ExpEnemyType::Square ? 0 : type == ExpEnemyType::Triangle ? 1 : type == ExpEnemyType::Pentagon ? 2 : -1;
            const myEngine::Vector3 p = enemy->GetWorldPosition();
            if (const auto last = test_.enemyLast.find(enemy->GetCollisionId()); kind >= 0 && last != test_.enemyLast.end()) {
                const float speed = myEngine::Length(myEngine::Vector3{p.x - last->second.x, p.y - last->second.y, 0.0f}) / dt;
                auto& list = test_.shapeSpeeds[static_cast<size_t>(kind)];
                if (speed < 60.0f && list.size() < 200000) {
                    list.push_back(speed);
                }
            }
            seen[enemy->GetCollisionId()] = p;
        }
        test_.enemyLast = std::move(seen);
    }
}

void SurvivorRunController::CaptureElites()
{
    const myEngine::Vector3 position = world_.resources.player_->GetWorldPosition();
    // 新しい敵：それぞれが自機の近くにいる画面を1回ずつ保存する（ワープする敵は消えている途中、ばらばらな三角は役割なしで見分ける）。
    if (spawner_.ElitesActive() && CanCapture()) {
        for (const ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead() || myEngine::Length(myEngine::Vector3{enemy->GetWorldPosition().x - position.x, enemy->GetWorldPosition().y - position.y, 0.0f}) > 13.0f) {
                continue;
            }
            const size_t role = static_cast<size_t>(enemy->GetSurvivorRole());
            const bool ready = role != static_cast<size_t>(ExpEnemy::SurvivorRole::Warper) || (enemy->GetWarpDissolve() > 0.3f && enemy->GetWarpDissolve() < 0.9f);
            if (role > 0 && !test_.eliteCaptured[role] && ready) {
                static constexpr std::array<const char*, 5> kNames{"", "elite_healer", "elite_warper", "elite_layer", "elite_mine"};
                RequestCapture(kNames[role]);
                test_.eliteCaptured[role] = true;
                if (role == static_cast<size_t>(ExpEnemy::SurvivorRole::Warper)) {
                    test_.warperOffset = {enemy->GetWorldPosition().x - position.x, enemy->GetWorldPosition().y - position.y, enemy->GetWarpDissolve()};
                }
                break;
            }
        }
    }
}

void SurvivorRunController::CheckInventoryScreen(float dt)
{
    // 持ち物の画面：2:30 に1回開き、画面を保存して1秒後に閉じる。開いている間に区画の時計が進まないかを見る。
    if (test_.inventoryState == 0 && state_.elapsed >= 150.0f) {
        OpenInventory();
        test_.inventoryElapsed = state_.elapsed;
        test_.inventoryTimer = 0.0f;
        test_.inventoryState = 1;
    }
    if (inventoryOpen_) {
        test_.inventoryTimer += dt;
        if (test_.inventoryState == 1 && test_.inventoryTimer >= 0.8f && CanCapture()) {
            RequestCapture("inventory");
            test_.inventoryState = 2;
        }
        if (test_.inventoryState == 2 && test_.inventoryTimer >= 1.6f) {
            test_.inventoryFrozen = state_.elapsed == test_.inventoryElapsed;
            CloseInventory();
            test_.inventoryState = 3;
        }
    }
}

void SurvivorRunController::CheckShield()
{
    auto& player = *world_.resources.player_;
    // シールド：8秒で一度だけ無敵を外して2回当て、先にシールドが減ること、3秒は戻らず、その後に満タンへ戻ることを見る。
    // 無敵の間の被弾は TakeDamage の入口で弾かれるので、回復の待ち時間は動かない。
    constexpr std::array<float, 4> kShieldCheckSeconds{8.0f, 10.5f, 12.0f, 16.0f};
    if (test_.shieldStep < static_cast<int>(kShieldCheckSeconds.size()) &&
        test_.time >= kShieldCheckSeconds[static_cast<size_t>(test_.shieldStep)]) {
        auto record = [&](const char* label) {
            test_.shieldLog << (test_.shieldLog.tellp() > 0 ? "," : "") << "{\"at\":\"" << label << "\",\"t\":" << test_.time
                           << ",\"shield\":" << player.GetShield() << ",\"shieldMax\":" << player.GetShieldMax()
                           << ",\"hp\":" << player.GetHp() << "}";
        };
        if (test_.shieldStep == 0) {
            record("before");
            player.SetDebugNoDamage(false);
            player.TakeDamage(10, 0.0f);
            record("hit10");
            player.TakeDamage(40, 0.0f);
            record("hit40");
            player.SetDebugNoDamage(true);
        } else {
            record(test_.shieldStep == 1 ? "wait2.5" : test_.shieldStep == 2 ? "wait4" : "wait8");
        }
        ++test_.shieldStep;
    }
}

void SurvivorRunController::KeepBulletStats()
{
    // 弾の集計は区画を出るときに消えるので、毎フレーム控える。再発動は、連鎖崩壊を積んでいる間の回数も分けて控える。
    const auto& stats = world_.resources.bulletManager_->GetShooterStats();
    test_.chainHits = (std::max)(test_.chainHits, stats.chainHits);
    test_.detonations = (std::max)(test_.detonations, stats.detonations);
    test_.wallBounces = (std::max)(test_.wallBounces, world_.resources.bulletManager_->GetGrowthStats().wallBounces);
    test_.pierces = (std::max)(test_.pierces, world_.resources.bulletManager_->GetGrowthStats().actorPierces);
    test_.burstStats = {(std::max)(test_.burstStats[0], stats.burstTriggers), (std::max)(test_.burstStats[1], stats.burstRepeats),
                       (std::max)(test_.burstStats[2], stats.burstChildren)};
}

void SurvivorRunController::CaptureHintsAndCinematics()
{
    // 案内：それぞれの案内が出て0.8秒の画面を保存する。
    const int hint = hints_.Showing();
    if (hint >= 0 && hints_.Age() >= 0.8f && !test_.hintCaptured[static_cast<size_t>(hint)] && CanCapture()) {
        RequestCapture("hint_" + std::to_string(hint));
        test_.hintCaptured[static_cast<size_t>(hint)] = true;
    }
    // 演出：宿敵の登場（1.6秒）・撃破（0.9秒）・自機が倒れた演出（1.0秒）の画面を保存する。
    if (CanCapture()) {
        using Mode = SurvivorCinematic::Mode;
        const Mode mode = cinematic_.GetMode();
        const float time = cinematic_.GetTime();
        if (mode == Mode::RivalIntro && !test_.introCaptured && time >= 1.6f) {
            RequestCapture("rival_intro");
            test_.introCaptured = true;
        } else if (mode == Mode::RivalDefeat && !test_.defeatCaptured && time >= 0.9f) {
            RequestCapture("rival_defeat");
            test_.defeatCaptured = true;
        } else if (mode == Mode::PlayerDown && !test_.downCaptured && time >= 1.0f) {
            RequestCapture("player_down");
            test_.downCaptured = true;
        }
    }
}

void SurvivorRunController::ApplyPlannedDamage()
{
    auto& player = *world_.resources.player_;
    // MYENGINE_SURVIVOR_DEATH=秒：その区画の時刻で無敵を外して倒れ、倒れた演出と結果画面を確かめる。
    if (test_.deathAt < 0.0f) {
        wchar_t death[16]{};
        test_.deathAt = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_DEATH", death, 16) > 0 ? static_cast<float>(_wtof(death)) : 1.0e9f;
    }
    if (!player.IsDead() && state_.elapsed >= test_.deathAt) {
        world_.resources.player_->SetDebugNoDamage(false);
        player.SetDebugNoDamage(false);
        // 機体の遊び方では1回の被弾に上限があるので、無敵を外して敵に倒されるのを待つ（死因も本物になる）。
    }
    // MYENGINE_SURVIVOR_DRAIN=秒：その時刻から、無敵を外して毎フレーム自機を削る（予備の動力と反応装甲の確認。計画書 p8 の F4）。
    if (test_.drainAt < 0.0f) {
        wchar_t drain[16]{};
        test_.drainAt = GetEnvironmentVariableW(L"MYENGINE_SURVIVOR_DRAIN", drain, 16) > 0 ? static_cast<float>(_wtof(drain)) : 1.0e9f;
    }
    if (!player.IsDead() && state_.elapsed >= test_.drainAt) {
        world_.resources.player_->SetDebugNoDamage(false);
        player.SetDebugNoDamage(false);
        player.TakeDamage(10, 0.0f);
    }
    if (player.IsDead() && IsResultVisible() && test_.clearedTime < 0.0f) {
        test_.clearedTime = test_.time;
    }
}

void SurvivorRunController::CaptureThreats()
{
    // 予告：群れと輪のそれぞれ最初の予告を、湧く0.5秒前に保存する。寄ってくる敵の数の最大も見る。
    for (const SurvivorSpawner::PendingWave& wave : spawner_.GetPendingWaves()) {
        bool& captured = wave.ring ? test_.ringWarningCaptured : test_.swarmWarningCaptured;
        if (!captured && state_.elapsed >= wave.at - 0.5f && CanCapture()) {
            RequestCapture(wave.ring ? "ring_warning" : "swarm_warning");
            captured = true;
        }
    }
    test_.maxChasers = (std::max)(test_.maxChasers, spawner_.CountChasers());
    // 包囲の輪は最初の輪の1秒後、宿敵は現れて10秒後の画面を保存する。
    if (spawner_.GetStats().rings == 1 && !test_.ringCaptured && state_.elapsed >= spawner_.GetNextRingAt() - config_.threat.ringInterval + 1.0f &&
        CanCapture()) {
        RequestCapture("ring");
        test_.ringCaptured = true;
    }
    if (rival_.IsActive() && !test_.rivalCaptured && state_.elapsed >= rival_.GetSpawnedAt() + 10.0f && CanCapture()) {
        RequestCapture("rival");
        test_.rivalCaptured = true;
    }
    // 宿敵の弾が3発以上飛んでいる画面も保存する（計画書 p12 の E1。弾の見た目の確認）。
    if (rival_.IsActive() && !test_.rivalShotsCaptured && CanCapture()) {
        int shots = 0;
        for (const Bullet* bullet : world_.resources.bulletManager_->GetBulletPtrs()) {
            shots += bullet && !bullet->IsDead() && bullet->IsBossBullet() ? 1 : 0;
        }
        if (shots >= 3) {
            RequestCapture("rival_shots");
            test_.rivalShotsCaptured = true;
        }
    }
    // 突進の予告の線（予告の半ば）と、撃って1.2秒たった誘導弾の画面も保存する（計画書 p12 の E3）。
    if (rival_.IsActive() && CanCapture() && world_.resources.enemy_) {
        const auto status = world_.resources.enemy_->GetRivalCombatStatus();
        if (!test_.rivalDashCaptured && status.enabled && status.phase == RivalBossCombat::Phase::DashWarning && status.progress >= 0.5f) {
            RequestCapture("rival_dash");
            test_.rivalDashCaptured = true;
        } else if (!test_.rivalHomingCaptured) {
            for (const Bullet* bullet : world_.resources.bulletManager_->GetBulletPtrs()) {
                if (bullet && !bullet->IsDead() && bullet->IsHoming() && bullet->GetVisualAge() >= 1.2f) {
                    RequestCapture("rival_homing");
                    test_.rivalHomingCaptured = true;
                    break;
                }
            }
        }
    }
    if (test_.nextCapture < static_cast<int>(kSectorCaptureSeconds.size()) &&
        state_.elapsed >= kSectorCaptureSeconds[static_cast<size_t>(test_.nextCapture)]) {
        RequestCapture("sector_" + std::to_string(static_cast<int>(kSectorCaptureSeconds[static_cast<size_t>(test_.nextCapture)])));
        ++test_.nextCapture;
    }
}

void SurvivorRunController::SampleSector()
{
    const auto& player = *world_.resources.player_;
    const SurvivorSpawner::AliveCounts alive = spawner_.CountAlive();
    if (state_.elapsed >= 120.0f) {
        test_.maxAliveAfterTwoMinutes = (std::max)(test_.maxAliveAfterTwoMinutes, alive.total);
    }
    if (test_.time >= test_.nextSample) {
        test_.nextSample += 10.0f;
        const auto now = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(now - test_.sampleStart).count();
        const double fps = seconds > 0.0 ? static_cast<double>(test_.drawnFrames - test_.sampleFrames) / seconds : 0.0;
        test_.sampleStart = now;
        test_.sampleFrames = test_.drawnFrames;
        if (test_.log.tellp() > 0) {
            test_.log << ",";
        }
        test_.log << "{\"t\":" << static_cast<int>(state_.elapsed) << ",\"shapes\":" << alive.shapes << ",\"tanks\":" << alive.tanks
                     << ",\"big\":" << alive.bigPentagons << ",\"total\":" << alive.total << ",\"fps\":" << std::fixed
                     << std::setprecision(1) << fps << std::defaultfloat << ",\"hp\":" << player.GetHp() << ",\"level\":" << state_.level
                     << ",\"collected\":" << state_.expCollected << ",\"dropped\":" << state_.expDropped << ",\"shards\":" << pickups_.GetCount()
                     << ",\"shots\":" << player.GetPrimaryAttackCount() - test_.sampleShots << ",\"heat\":" << player.GetHeat().GetHeat()
                     << ",\"burst\":" << test_.burstStats[0] << ",\"repeat\":" << test_.burstStats[1]
                     << ",\"overheats\":" << player.GetHeat().GetOverheatCount() << ",\"threat\":" << spawner_.GetThreatStage()
                     << ",\"rivalHp\":" << (rival_.IsActive() ? world_.resources.enemy_->GetHp() : -1) << "}";
        test_.sampleShots = player.GetPrimaryAttackCount();
    }
}

void SurvivorRunController::WriteSectorResult()
{
    const auto& player = *world_.resources.player_;
    const bool roundTrip = ConfigSurvivesSaving(ConfigForSaving());
    std::ofstream(std::string(kAutoTestDirectory) + "/autotest.json")
        << "{\"configRoundTrip\":" << (roundTrip ? "true" : "false") << ",\"warperOffset\":[" << test_.warperOffset.x << ","
        << test_.warperOffset.y << "," << test_.warperOffset.z << "]"
        << ",\"audio\":{\"loaded\":" << audio_.GetLoadedFiles() << ",\"missing\":" << audio_.GetMissingFiles() << ",\"plays\":{" <<
        [&] {
            std::ostringstream plays;
            bool first = true;
            for (const auto& [cue, count] : audio_.GetPlayCounts()) {
                plays << (first ? "" : ",") << "\"" << cue << "\":" << count;
                first = false;
            }
            return plays.str();
        }()
        << "}}"
        << ",\"homingTurns\":" << test_.homingTurns << ",\"elites\":{\"erratic\":" << spawner_.Elites().GetStats().erratic
        << ",\"healers\":" << spawner_.Elites().GetStats().spawned[0] << ",\"warpers\":" << spawner_.Elites().GetStats().spawned[1]
        << ",\"layers\":" << spawner_.Elites().GetStats().spawned[2] << ",\"heals\":" << spawner_.Elites().GetStats().heals
        << ",\"healedHp\":" << spawner_.Elites().GetStats().healedHp << ",\"warps\":" << spawner_.Elites().GetStats().warps
        << ",\"minesLaid\":" << spawner_.Elites().GetStats().minesLaid << ",\"mineExplosions\":" << spawner_.Elites().GetStats().mineExplosions
        << ",\"mineHits\":" << spawner_.Elites().GetStats().mineHits << "}"
        << ",\"defeated\":" << world_.combatFlow->GetDefeatedEnemies() << ",\"swarms\":" << spawner_.GetStats().swarms
        << ",\"fullRun\":" << (test_.fullRun ? "true" : "false") << ",\"stage\":" << state_.stage + 1
        << ",\"bossDefeated\":" << (IsBossStage(config_, state_) && rival_.IsDefeated() ? "true" : "false") << ",\"bossDefeatedAt\":" << rival_.GetDefeatedAt()
        << ",\"completed\":" << (state_.cleared ? "true" : "false") << ",\"cleared\":" << (state_.cleared ? "true" : "false")
        << ",\"sectorSeconds\":" << state_.elapsed << ",\"maxAliveAfterTwoMinutes\":" << test_.maxAliveAfterTwoMinutes
        << ",\"resultState\":" << static_cast<int>(world_.combatFlow->GetState()) << ",\"level\":" << state_.level
        << ",\"maxHp\":" << player.GetMaxHp() << ",\"expCollected\":" << state_.expCollected << ",\"expDropped\":" << state_.expDropped
        << ",\"maxHeat\":" << test_.maxHeat << ",\"overheats\":" << player.GetHeat().GetOverheatCount()
        << ",\"heatMax\":" << player.GetHeat().GetMaxHeat() << ",\"shake\":" << ShakeRecord().dump()
        << ",\"build\":" << BuildRecord().dump() << ",\"threatStage\":" << spawner_.GetThreatStage() << ",\"rings\":" << spawner_.GetStats().rings
        << ",\"rivalSpawnedAt\":" << rival_.GetSpawnedAt() << ",\"rivalDefeatedAt\":" << rival_.GetDefeatedAt() << ",\"wavesSkipped\":" << spawner_.GetStats().wavesSkipped
        << ",\"heavySquares\":" << spawner_.GetStats().heavySquares << ",\"lungePentagons\":" << spawner_.GetStats().lungePentagons << ",\"maxChasers\":" << test_.maxChasers
        << ",\"damageNumbers\":" << damageNumbers_.GetSpawnedCount() << ",\"chainHits\":" << test_.chainHits
        << ",\"hero\":{\"enabled\":" << ("true") << ",\"key\":\"" << (Hero().key) << "\",\"primary\":\"" << formKey_
        << "\",\"ultimateUses\":" << GetUltimateUses() << ",\"walkSpeed\":" << test_.moveDistance / (std::max)(0.001f, test_.moveSeconds)
        << ",\"speeds\":" <<
        [&] {
            // 速さの分布（真ん中・9割・一番速い）：自機と、四角・三角・五角。
            auto describe = [](std::vector<float> values) {
                std::ostringstream text;
                if (values.empty()) {
                    return std::string("null");
                }
                std::sort(values.begin(), values.end());
                text << "{\"median\":" << values[values.size() / 2] << ",\"p90\":" << values[values.size() * 9 / 10]
                     << ",\"max\":" << values.back() << ",\"samples\":" << values.size() << "}";
                return text.str();
            };
            return "{\"player\":" + describe(test_.playerSpeeds) + ",\"square\":" + describe(test_.shapeSpeeds[0]) +
                   ",\"triangle\":" + describe(test_.shapeSpeeds[1]) + ",\"pentagon\":" + describe(test_.shapeSpeeds[2]) + "}";
        }()
        << ",\"heroLevel\":" << state_.level << ",\"heroLevelUps\":" << heroLevelUpLog_.size() << ",\"skillTiers\":[" << heroSkillTiers_[0] << ","
        << heroSkillTiers_[1] << "," << heroSkillTiers_[2] << "]" << ",\"fillers\":" << fillersTaken_ << ",\"fillerMaxHp\":" << fillerMaxHp_
        << ",\"fillerPower\":" << fillerPower_ << ",\"crits\":" << player.GetSurvivorCrits()
        << ",\"critNumbers\":" << damageNumbers_.GetCriticalCount() << ",\"hurtNumbers\":["
        << playerNumbers_.GetSpawnedCount(SurvivorPlayerNumbers::Kind::Hurt) << ","
        << playerNumbers_.GetSpawnedCount(SurvivorPlayerNumbers::Kind::Heal) << ","
        << playerNumbers_.GetSpawnedCount(SurvivorPlayerNumbers::Kind::Revive) << "],\"hpLost\":" << player.GetSurvivorHpLost()
        << ",\"levelUpBursts\":" << levelUpBursts_ << ",\"levelUpPushed\":" << levelUpPushed_
        << ",\"guardBlocks\":" << player.GetSurvivorGuardBlocks() << ",\"revivesUsed\":" << player.GetSurvivorRevivesUsed()
        << ",\"expBonus\":" << state_.expBonus << ",\"growthSpawned\":" << spawner_.GetStats().growthSpawned << ",\"growthAliveMax\":" << spawner_.GetStats().growthAliveMax
        << ",\"surges\":" << spawner_.GetStats().surges << ",\"enemyHpScaleEnd\":" << spawner_.EnemyHpScale() << ",\"enemySpeedScaleEnd\":" << spawner_.EnemySpeedScale()
        << ",\"healsDropped\":" << healPickups_.GetStats().dropped << ",\"healsBigDropped\":" << healPickups_.GetStats().bigDropped << ",\"healsCollected\":" << healPickups_.GetStats().collected
        << ",\"healedByPickups\":" << healPickups_.GetStats().healed << ",\"areaScale\":" << HeroAreaScale() << ",\"levelUpLog\":[" <<
        [&] {
            std::ostringstream log;
            for (size_t i = 0; i < heroLevelUpLog_.size(); ++i) {
                log << (i ? "," : "") << "\"" << heroLevelUpLog_[i] << "\"";
            }
            return log.str();
        }()
        << "]"
        << ",\"subWeaponTiers\":[" <<
        [&] {
            std::ostringstream tiers;
            for (size_t i = 0; i < GetSubWeaponTiers().size(); ++i) {
                tiers << (i ? "," : "") << GetSubWeaponTiers()[i];
            }
            return tiers.str();
        }()
        << "]" <<
        [&] {
            std::ostringstream records;
            AppendAbilityRecords(records);
            AppendSubWeaponRecords(records);
            return records.str();
        }()
        << ",\"timelineEvents\":" << spawner_.GetStats().timelineEvents << ",\"spawnSectors\":[" << spawner_.GetStats().sectors[0] << "," << spawner_.GetStats().sectors[1] << ","
        << spawner_.GetStats().sectors[2] << "," << spawner_.GetStats().sectors[3] << "],\"separationDeepPairsAvg\":" << separation_.GetStats().AverageDeepPairs()
        << ",\"separationDeepPairsMax\":" << separation_.GetStats().deepPairsMax << ",\"midBossKills\":" << spawner_.GetStats().midBossKills
        << ",\"ultimateCharge\":" << GetUltimateCharge() << ",\"ultimateFullAt\":" << GetUltimateFullAt()
        << ",\"ultimateFills\":" << GetUltimateFills() << ",\"overheats\":" << player.GetHeat().GetOverheatCount()
        << ",\"roundsCounted\":" << (player.GetSurvivorRounds() >= 0 ? "true" : "false")
        << ",\"bulletDamage\":" << player.GetStats().bulletDamage << ",\"primaryShots\":" << player.GetPrimaryAttackCount() << "}"
        << ",\"waves\":{\"count\":" << config_.waves.count << ",\"seconds\":" << config_.waves.seconds << ",\"maxHp\":" << player.GetMaxHp()
        << ",\"damageTaken\":" << player.GetSurvivorDamageTaken() << ",\"damageCapped\":" << player.GetSurvivorDamageCapped()
        << ",\"hits\":" << player.GetSurvivorHits() << ",\"sameSourceBlocked\":" << player.GetSurvivorSameSourceBlocked()
        << ",\"invincibleBlocked\":" << player.GetSurvivorInvincibleBlocked() << ",\"repairs\":" << repairs_
        << ",\"repairSpent\":" << repairSpent_ << ",\"points\":" << state_.points
        << ",\"healthCheck\":" << (test_.healthCheck.tellp() > 0 ? test_.healthCheck.str() : std::string("null")) << ",\"records\":[" <<
        [&] {
            std::ostringstream records;
            for (size_t i = 0; i < state_.waveRecords.size(); ++i) {
                const SurvivorWaveRecord& r = state_.waveRecords[i];
                records << (i ? "," : "") << "{\"wave\":" << r.wave << ",\"points\":" << r.points << ",\"damage\":" << r.damage
                        << ",\"capped\":" << r.capped << ",\"wound\":" << r.wound << ",\"hp\":" << r.hp << ",\"maxHp\":" << r.maxHp
                        << ",\"seconds\":" << r.seconds << "}";
            }
            return records.str();
        }()
        << "]}"
        << ",\"shop\":{\"spent\":" << shopSpent_ << ",\"rerolls\":" << shopRerollsTotal_ << ",\"tiers\":[" << upgradeTiers_[0] << ","
        << upgradeTiers_[1] << "],\"perks\":\"" <<
        [&] {
            std::string names;
            for (size_t i = 0; i < Perks().size(); ++i) {
                if (PerkTier(i) > 0) {
                    names += (names.empty() ? "" : " ") + Perks()[i].key + (PerkTier(i) > 1 ? std::to_string(PerkTier(i)) : std::string());
                }
            }
            return names;
        }()
        << "\",\"bought\":[" <<
        [&] {
            std::ostringstream bought;
            for (size_t i = 0; i < shopLog_.size(); ++i) {
                bought << (i ? "," : "") << "\"" << shopLog_[i] << "\"";
            }
            return bought.str();
        }()
        << "],\"maxHp\":" << player.GetMaxHp() << "}"
        << ",\"result\":{\"lastHit\":\"" << player.GetSurvivorLastHit() << "\",\"dead\":" << (player.IsDead() ? "true" : "false")
        << ",\"pointsEarned\":" << state_.pointsEarned << ",\"score\":" << (ComputeHeroScore().total)
        << "}"
        // 機体のセーブ（K6）：書いて読み直し、同じになるか。解放の確認・結果画面で足した解放ポイント・次の機体まで。
        << ",\"heroSave\":{\"roundTrip\":" <<
        [&] {
            std::string error;
            survivor::HeroSave loaded;
            const bool same = survivor::SaveHeroSave(HeroSavePath(), heroSave_, error) &&
                              survivor::LoadHeroSave(HeroSavePath(), loaded, error) && loaded == heroSave_;
            return same ? "true" : "false";
        }()
        << ",\"unlockOk\":" << (test_.unlockOk ? "true" : "false") << ",\"points\":" << heroSave_.points
        << ",\"gained\":" << heroAwardGained_ << ",\"bonus\":" << heroAwardBonus_ << ",\"unlocked\":" << heroSave_.unlocked.size()
        << ",\"selected\":\"" << heroSave_.selected << "\",\"sorties\":" << heroSave_.sorties << ",\"next\":\"" << NextHeroText() << "\"}"
        << ",\"inventoryOpens\":" << inventoryOpens_ << ",\"inventoryFrozen\":" << (test_.inventoryFrozen ? "true" : "false")
        << ",\"money\":" << state_.points << ""
        << ",\"samples\":[" << test_.log.str() << "]}\n";
}

} // namespace gameplay
