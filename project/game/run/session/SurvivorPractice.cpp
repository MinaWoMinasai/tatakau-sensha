#include "game/run/session/SurvivorPractice.h"
#include "game/session/GameplaySystems.h"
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
constexpr std::array<const char*, 3> kPrefabs{"Square", "Triangle", "Pentagon"};
#if defined(USE_IMGUI)
constexpr std::array<const char*, 3> kPrefabNames{"四角", "三角", "五角"};
#endif
/// @brief 倒れない的の HP（毎フレーム満タンに戻す）。
constexpr int kImmortalHp = 1000000;
/// @brief 1秒あたりの威力を数える長さ（秒）。
constexpr float kMeterWindow = 5.0f;
} // namespace

void SurvivorPractice::SetOn(bool on, uint64_t damageDealt)
{
    if (on_ == on) {
        return;
    }
    on_ = on;
    // 今いる敵は報酬なしで消し、試す場の間は自機に当たらないようにする（出るときに戻す）。
    ClearEnemies();
    if (on) {
        noDamageBefore_ = world_.resources.player_->GetVitality().IsDebugNoDamage();
        world_.resources.player_->GetVitality().SetDebugNoDamage(true);
        PlaceTargets();
    } else {
        world_.resources.player_->GetVitality().SetDebugNoDamage(noDamageBefore_);
    }
    ResetMeter(damageDealt);
}

void SurvivorPractice::ClearEnemies()
{
    for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (enemy && !enemy->IsDead()) {
            enemy->DespawnWithoutReward();
        }
    }
}

void SurvivorPractice::PlaceTargets()
{
    const myEngine::Vector3 self = world_.resources.player_->GetWorldPosition();
    const int count = (std::max)(1, targets_);
    // 自機の上（画面の奥）に、扇に並べる。1つなら真上。
    for (int i = 0; i < count; ++i) {
        const float t = count == 1 ? 0.5f : static_cast<float>(i) / static_cast<float>(count - 1);
        const float angle = myEngine::kPi * 0.5f + (t - 0.5f) * spread_ * myEngine::kPi / 180.0f;
        PlaceEnemy(self + myEngine::Vector3{std::cos(angle) * distance_, std::sin(angle) * distance_, 0.0f});
    }
}

void SurvivorPractice::PlaceEnemy(const myEngine::Vector3& at)
{
    const size_t kind = static_cast<size_t>((std::clamp)(prefab_, 0, static_cast<int>(kPrefabs.size()) - 1));
    if (!spawn_(kPrefabs[kind], at, moving_)) {
        return;
    }
    ExpEnemy* enemy = world_.resources.enemyManager_->GetEnemyPtrs().back();
    if (!moving_) {
        enemy->GetChase().Set(0.0f, 0.0f);
    }
    enemy->SetHp(immortal_ ? kImmortalHp : hp_);
}

void SurvivorPractice::ResetMeter(uint64_t damageDealt)
{
    time_ = 0.0f;
    startDamage_ = damageDealt;
    samples_.clear();
}

void SurvivorPractice::Update(float dt, uint64_t damageDealt)
{
    if (!on_) {
        return;
    }
    // 倒れない的：毎フレーム満タンに戻す（威力の数字はそのまま出る）。
    if (immortal_) {
        for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (enemy && !enemy->IsDead()) {
                enemy->SetHp(kImmortalHp);
            }
        }
    }
    if (dt <= 0.0f) {
        return;
    }
    time_ += dt;
    samples_.push_back({time_, damageDealt});
    while (samples_.size() > 2 && samples_.front().first < time_ - kMeterWindow) {
        samples_.pop_front();
    }
}

#if defined(USE_IMGUI)
void SurvivorPractice::DrawPanel(bool keyEnabled, uint64_t damageDealt, const BuildPanelFunction& drawBuild)
{
    if (keyEnabled && world_.resources.input_->IsKeyTriggered(DIK_F4)) {
        open_ = !open_;
    }
    if (!open_ || !ImGui::GetCurrentContext()) {
        return;
    }
    ImGui::SetNextWindowPos({20, 90}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({420, 640}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("試す場 / F4", &open_)) {
        ImGui::End();
        return;
    }
    bool on = on_;
    if (ImGui::Checkbox("試す場にする（湧きと時計を止め、当たらない）", &on)) {
        SetOn(on, damageDealt);
    }
    DrawMeter(damageDealt);
    DrawTargets(damageDealt);
    if (drawBuild()) {
        ResetMeter(damageDealt);
    }
    ImGui::End();
}

void SurvivorPractice::DrawMeter(uint64_t damageDealt)
{
    ImGui::SeparatorText("1秒あたりの威力");
    float recent = 0.0f;
    if (samples_.size() >= 2) {
        const auto& first = samples_.front();
        const auto& last = samples_.back();
        const float span = last.first - first.first;
        recent = span > 0.01f ? static_cast<float>(last.second - first.second) / span : 0.0f;
    }
    const uint64_t total = damageDealt - startDamage_;
    ImGui::Text("直近 %.0f 秒：%.1f / 秒", kMeterWindow, recent);
    ImGui::Text("はじめから：%llu（%.1f 秒、平均 %.1f / 秒）", static_cast<unsigned long long>(total), time_,
                time_ > 0.01f ? static_cast<float>(total) / time_ : 0.0f);
    if (ImGui::Button("数え直す")) {
        ResetMeter(damageDealt);
    }
    ImGui::SameLine();
    ImGui::TextDisabled("自動で撃つは設定の画面で切り替え");
}

void SurvivorPractice::DrawTargets(uint64_t damageDealt)
{
    ImGui::SeparatorText("的・敵");
    ImGui::Combo("形", &prefab_, kPrefabNames.data(), static_cast<int>(kPrefabNames.size()));
    ImGui::Checkbox("寄ってくる", &moving_);
    ImGui::SameLine();
    ImGui::Checkbox("倒れない", &immortal_);
    if (!immortal_) {
        ImGui::DragInt("HP", &hp_, 5.0f, 1, kImmortalHp);
    }
    ImGui::SliderInt("数", &targets_, 1, 12);
    ImGui::SliderFloat("距離", &distance_, 2.0f, 20.0f, "%.1f");
    ImGui::SliderFloat("広がり（度）", &spread_, 0.0f, 360.0f, "%.0f");
    if (ImGui::Button("置き直す") && on_) {
        ClearEnemies();
        PlaceTargets();
        ResetMeter(damageDealt);
    }
    ImGui::SameLine();
    if (ImGui::Button("足す") && on_) {
        PlaceTargets();
    }
    ImGui::SameLine();
    if (ImGui::Button("全部消す") && on_) {
        ClearEnemies();
    }
}
#else
void SurvivorPractice::DrawPanel(bool, uint64_t, const BuildPanelFunction&) {}
#endif
} // namespace gameplay
