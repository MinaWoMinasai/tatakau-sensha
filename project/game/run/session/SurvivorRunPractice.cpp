#include "game/run/session/SurvivorRunController.h"
#include "game/run/session/SurvivorRunShared.h"
#if defined(USE_IMGUI)
#include "externals/imgui/imgui.h"
#endif
#include <algorithm>
#include <array>
#include <cmath>

// 試す場（計画書 p13 の A3）：湧きと時計を止め、動かない的を置いて、機体・副武器・パーク・技の強化を選んで撃ち比べる。
// 直近の数秒の「1秒あたりの威力」を出す（副武器の強さの差を数字で比べるため）。F4 で窓を開く。

namespace gameplay {
namespace {
/// @brief 置ける敵の形（レベルの敵の prefab 名）と、窓に出す名前。
constexpr std::array<const char*, 3> kPracticePrefabs{"Square", "Triangle", "Pentagon"};
constexpr std::array<const char*, 3> kPracticePrefabNames{"四角", "三角", "五角"};
constexpr float kPi = 3.14159265f;
/// @brief 倒れない的の HP（毎フレーム満タンに戻す）。
constexpr int kPracticeHp = 1000000;
/// @brief 1秒あたりの威力を数える長さ（秒）。
constexpr float kPracticeWindow = 5.0f;
} // namespace

void SurvivorRunController::SetPracticeOn(bool on)
{
    if (practiceOn_ == on) {
        return;
    }
    practiceOn_ = on;
    if (on) {
        // 今いる敵は報酬なしで消し、自機は当たらないようにする（出るときに戻す）。
        ClearPracticeEnemies();
        practiceNoDamageBefore_ = world_.presentation.debugPlayerNoDamage_;
        world_.presentation.debugPlayerNoDamage_ = true;
        PlacePracticeTargets();
    } else {
        ClearPracticeEnemies();
        world_.presentation.debugPlayerNoDamage_ = practiceNoDamageBefore_;
    }
    ResetPracticeMeter();
}

void SurvivorRunController::ClearPracticeEnemies()
{
    for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (enemy && !enemy->IsDead()) {
            enemy->DespawnWithoutReward();
        }
    }
}

void SurvivorRunController::PlacePracticeTargets()
{
    const myEngine::Vector3 self = world_.resources.player_->GetWorldPosition();
    const int count = (std::max)(1, practiceTargets_);
    // 自機の上（画面の奥）に、扇に並べる。1つなら真上。
    for (int i = 0; i < count; ++i) {
        const float t = count == 1 ? 0.5f : static_cast<float>(i) / static_cast<float>(count - 1);
        const float angle = kPi * 0.5f + (t - 0.5f) * practiceSpread_ * kPi / 180.0f;
        const myEngine::Vector3 at = self + myEngine::Vector3{std::cos(angle) * practiceDistance_, std::sin(angle) * practiceDistance_, 0.0f};
        PlacePracticeEnemy(at);
    }
}

void SurvivorRunController::PlacePracticeEnemy(const myEngine::Vector3& at)
{
    const size_t kind = static_cast<size_t>((std::clamp)(practicePrefab_, 0, static_cast<int>(kPracticePrefabs.size()) - 1));
    if (!SpawnShape(kPracticePrefabs[kind], at, practiceMoving_)) {
        return;
    }
    ExpEnemy* enemy = world_.resources.enemyManager_->GetEnemyPtrs().back();
    if (!practiceMoving_) {
        enemy->SetPlayerChase(0.0f, 0.0f);
    }
    enemy->SetHp(practiceImmortal_ ? kPracticeHp : practiceHp_);
}

void SurvivorRunController::ResetPracticeMeter()
{
    practiceTime_ = 0.0f;
    practiceStartDamage_ = damageDealt_;
    practiceSamples_.clear();
}

void SurvivorRunController::UpdatePractice(float dt)
{
    if (!practiceOn_) {
        return;
    }
    // 倒れない的：毎フレーム満タンに戻す（威力の数字はそのまま出る）。
    if (practiceImmortal_) {
        for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (enemy && !enemy->IsDead()) {
                enemy->SetHp(kPracticeHp);
            }
        }
    }
    if (dt <= 0.0f) {
        return;
    }
    practiceTime_ += dt;
    practiceSamples_.push_back({practiceTime_, damageDealt_});
    while (practiceSamples_.size() > 2 && practiceSamples_.front().first < practiceTime_ - kPracticeWindow) {
        practiceSamples_.pop_front();
    }
}

void SurvivorRunController::DrawPracticePanel()
{
#if defined(USE_IMGUI)
    if (test_.mode == AutoTest::None && world_.resources.input_->IsKeyTriggered(DIK_F4)) {
        practiceOpen_ = !practiceOpen_;
    }
    if (!practiceOpen_ || !ImGui::GetCurrentContext()) {
        return;
    }
    ImGui::SetNextWindowPos({20, 90}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({420, 640}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("試す場 / F4", &practiceOpen_)) {
        ImGui::End();
        return;
    }
    bool on = practiceOn_;
    if (ImGui::Checkbox("試す場にする（湧きと時計を止め、当たらない）", &on)) {
        SetPracticeOn(on);
    }

    // 1秒あたりの威力。
    ImGui::SeparatorText("1秒あたりの威力");
    float recent = 0.0f;
    if (practiceSamples_.size() >= 2) {
        const auto& first = practiceSamples_.front();
        const auto& last = practiceSamples_.back();
        const float span = last.first - first.first;
        recent = span > 0.01f ? static_cast<float>(last.second - first.second) / span : 0.0f;
    }
    const uint64_t total = damageDealt_ - practiceStartDamage_;
    ImGui::Text("直近 %.0f 秒：%.1f / 秒", kPracticeWindow, recent);
    ImGui::Text("はじめから：%llu（%.1f 秒、平均 %.1f / 秒）", static_cast<unsigned long long>(total), practiceTime_,
                practiceTime_ > 0.01f ? static_cast<float>(total) / practiceTime_ : 0.0f);
    if (ImGui::Button("数え直す")) {
        ResetPracticeMeter();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("自動で撃つは設定の画面で切り替え");

    // 的と敵。
    ImGui::SeparatorText("的・敵");
    ImGui::Combo("形", &practicePrefab_, kPracticePrefabNames.data(), static_cast<int>(kPracticePrefabNames.size()));
    ImGui::Checkbox("寄ってくる", &practiceMoving_);
    ImGui::SameLine();
    ImGui::Checkbox("倒れない", &practiceImmortal_);
    if (!practiceImmortal_) {
        ImGui::DragInt("HP", &practiceHp_, 5.0f, 1, kPracticeHp);
    }
    ImGui::SliderInt("数", &practiceTargets_, 1, 12);
    ImGui::SliderFloat("距離", &practiceDistance_, 2.0f, 20.0f, "%.1f");
    ImGui::SliderFloat("広がり（度）", &practiceSpread_, 0.0f, 360.0f, "%.0f");
    if (ImGui::Button("置き直す") && practiceOn_) {
        ClearPracticeEnemies();
        PlacePracticeTargets();
        ResetPracticeMeter();
    }
    ImGui::SameLine();
    if (ImGui::Button("足す") && practiceOn_) {
        PlacePracticeTargets();
    }
    ImGui::SameLine();
    if (ImGui::Button("全部消す") && practiceOn_) {
        ClearPracticeEnemies();
    }

    // 機体。
    ImGui::SeparatorText("機体");
    const auto& heroes = config_.heroes.heroes;
    for (size_t i = 0; i < heroes.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        if (ImGui::RadioButton(heroes[i].name.c_str(), hero_ == static_cast<int>(i)) && hero_ != static_cast<int>(i)) {
            // 機体を替えると、強化・副武器・パークは0からになる（StartHero）。試す場では、まだ解放していない機体も選べる。
            const std::string before = config_.heroes.start;
            config_.heroes.start = heroes[i].key;
            StartHero();
            config_.heroes.start = before;
            ResetPracticeMeter();
        }
    }
    bool rebuild = false;
    if (ImGui::TreeNode("技の強化")) {
        static constexpr std::array<const char*, survivor::kUpgradeTargets> kTargets{"主武器", "Q"};
        for (size_t i = 0; i < survivor::kUpgradeTargets; ++i) {
            const int max = survivor::MaxUpgradeTier(Hero(), static_cast<int>(i));
            if (max > 0) {
                rebuild |= ImGui::SliderInt(kTargets[i], &upgradeTiers_[i], 0, max);
            }
        }
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("副武器")) {
        for (size_t i = 0; i < survivor::kSubWeaponCount; ++i) {
            const auto& info = survivor::GetSubWeaponInfo(static_cast<survivor::SubWeapon>(i));
            ImGui::SliderInt(info.name, &subWeaponTiers_[i], 0, survivor::kMaxSubWeaponTier);
        }
        if (ImGui::Button("副武器を全部0にする")) {
            subWeaponTiers_.fill(0);
        }
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("パーク")) {
        for (size_t i = 0; i < Perks().size(); ++i) {
            const survivor::PerkDefinition& perk = Perks()[i];
            ImGui::PushID(perk.key.c_str());
            int tier = PerkTier(i);
            if (ImGui::SliderInt(perk.name.c_str(), &tier, 0, PerkMaxTierOf(i))) {
                SetPerkTier(i, tier);
                rebuild = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", perk.text.c_str());
            }
            ImGui::PopID();
        }
        if (ImGui::Button("パークを全部0にする")) {
            perkTiers_.clear();
            rebuild = true;
        }
        ImGui::TreePop();
    }
    if (rebuild) {
        RebuildHero(false);
    }
    ImGui::End();
#endif
}
} // namespace gameplay
