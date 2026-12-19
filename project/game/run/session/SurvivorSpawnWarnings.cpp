#include "game/run/session/SurvivorSpawnWarnings.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/render/settings/ArenaCameraProfile.h"
#include "game/run/session/SurvivorRunState.h"
#include "game/run/session/SurvivorSpawner.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

// 湧く前の知らせの絵：群れ・輪の赤い破線の円と「！」、切れ目のある輪の点の輪。

namespace gameplay {

namespace {
// 切れ目のある輪の予告。
constexpr int kWarningDots = 44;
constexpr float kWarningEdgeMargin = 3.6f;
constexpr float kWarningHeight = -0.3f;
// 群れ・輪の破線の円の、線と間を合わせた数。
constexpr int kDashes = 48;
} // namespace

void SurvivorSpawnWarnings::CreateUi()
{
    myEngine::TextStyle style{};
    style.fontFamily = "Meiryo";
    style.fontSize = 64;
    style.color = {1.0f, 0.25f, 0.25f, 1.0f};
    style.outlineThickness = 0;
    style.padding = 4;
    for (auto& mark : marks_) {
        mark = std::make_unique<myEngine::TextLabel>();
        mark->Initialize(myEngine::SpriteCommon::GetInstance(), "！", style);
    }
}

void SurvivorSpawnWarnings::Queue(myEngine::NeonGridRenderer& renderer) const
{
    QueueGapRing(renderer);
    QueueWaves(renderer);
}

void SurvivorSpawnWarnings::QueueGapRing(myEngine::NeonGridRenderer& renderer) const
{
    const SurvivorSpawner::RingWarning& warning = spawner_.GetRingWarning();
    if (warning.at < 0.0f) {
        return;
    }
    // 自機のまわりの赤い点の輪。切れ目には点が無く、両端に外へ開く短い線を置く。輪は画面に入る大きさにする（湧く輪は画面の外まである）。
    const myEngine::Vector3 center = world_.resources.player_->GetWorldPosition();
    const float radius = (std::min)(warning.radius, arenacamera::HalfViewHeight() - kWarningEdgeMargin);
    const float left = (std::clamp)((warning.at - state_.elapsed) / (std::max)(0.1f, warning.lead), 0.0f, 1.0f);
    const float blink = 0.5f + 0.5f * std::sin(state_.elapsed * (10.0f + 14.0f * (1.0f - left)));
    const myEngine::Vector4 color{1.8f, 0.18f, 0.22f, 0.45f + 0.55f * blink};
    const float half = myEngine::ToRadians(warning.gap * 0.5f);
    auto at = [&](float angle, float r) {
        return center + myEngine::Vector3{std::cos(angle) * r, std::sin(angle) * r, kWarningHeight};
    };
    for (int n = 0; n < kWarningDots; ++n) {
        const float angle = myEngine::kTwoPi * static_cast<float>(n) / kWarningDots;
        if (std::abs(std::remainder(angle - warning.angle, myEngine::kTwoPi)) <= half) {
            continue;
        }
        renderer.QueueLine(at(angle - 0.012f, radius), at(angle + 0.012f, radius), 0.24f, color);
    }
    for (const float side : {-1.0f, 1.0f}) {
        const float edge = warning.angle + side * half;
        renderer.QueueLine(at(edge, radius), at(edge - side * 0.06f, radius + 1.8f), 0.16f, color);
    }
}

void SurvivorSpawnWarnings::QueueWaves(myEngine::NeonGridRenderer& renderer) const
{
    // 予告：輪は自機のまわりに、群れは湧く場所に、赤い破線の円を描く。湧く時刻が近いほど速く点滅する。
    for (const SurvivorSpawner::PendingWave& wave : spawner_.GetPendingWaves()) {
        const float left = (std::max)(0.0f, wave.at - state_.elapsed);
        const float blink = 0.5f + 0.5f * std::sin(state_.elapsed * (10.0f + 14.0f * (1.0f - left / (std::max)(0.1f, config_.telegraph.lead))));
        const myEngine::Vector3 center = wave.ring ? world_.resources.player_->GetWorldPosition() : wave.center;
        const float radius = wave.ring ? config_.threat.ringRadius : config_.swarmSpread + 1.5f;
        const myEngine::Vector4 color{1.8f, 0.18f, 0.22f, 0.45f + 0.55f * blink};
        for (int n = 0; n < kDashes; n += 2) {
            const float a = myEngine::kTwoPi * static_cast<float>(n) / kDashes;
            const float b = myEngine::kTwoPi * static_cast<float>(n + 1) / kDashes;
            renderer.QueueLine(center + myEngine::Vector3{std::cos(a) * radius, std::sin(a) * radius, -0.3f},
                                                          center + myEngine::Vector3{std::cos(b) * radius, std::sin(b) * radius, -0.3f},
                                                          0.16f, color);
        }
    }
}

void SurvivorSpawnWarnings::Draw()
{
    size_t used = 0;
    for (const SurvivorSpawner::PendingWave& wave : spawner_.GetPendingWaves()) {
        if (wave.ring || used >= marks_.size() || !marks_[used]) {
            continue;
        }
        const myEngine::Vector2 screen = world_.gameplayHud->WorldToScreen(wave.center);
        const float x = (std::clamp)(screen.x, 96.0f, static_cast<float>(myEngine::WinApp::kClientWidth) - 96.0f);
        const float y = (std::clamp)(screen.y, 120.0f, static_cast<float>(myEngine::WinApp::kClientHeight) - 110.0f);
        const float blink = 0.5f + 0.5f * std::sin(state_.elapsed * 16.0f);
        marks_[used]->SetPosition({x - 20.0f, y - 34.0f});
        marks_[used]->SetAlpha(0.55f + 0.45f * blink);
        marks_[used]->Draw();
        ++used;
    }
}

} // namespace gameplay
