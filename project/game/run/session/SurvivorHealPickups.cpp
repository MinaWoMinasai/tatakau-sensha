#include "game/run/session/SurvivorHealPickups.h"
#include "Calculation.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <cmath>

// 途中の回復（光るスパナ）を落とす・拾う・描く。

namespace gameplay {

namespace {
// スパナを拾う距離・寄ってくる距離（磁石のパークで広がる）と寄る速さ、消える前に点滅する秒。
constexpr float kHealCollectRadius = 1.4f;
constexpr float kHealPullRadius = 2.5f;
constexpr float kHealPullSpeed = 9.0f;
constexpr float kHealBlinkSeconds = 5.0f;
// 色：明るい緑（1 を超える分がブルームで光る）。大きさは敵の四角に負けないくらい（1.7倍、中ボスの物は2.3倍）。
constexpr myEngine::Vector4 kHealColor{0.6f, 3.6f, 1.5f, 1.0f};
} // namespace

void SurvivorHealPickups::Drop(const myEngine::Vector3& position, bool midBoss, float chanceScale)
{
    const auto& heroes = config_.heroes;
    if (heroes.healDropHeal <= 0.0f) {
        return;
    }
    if (!midBoss) {
        const float chance = heroes.healDropChance * chanceScale;
        if (chance <= 0.0f || std::uniform_real_distribution<float>(0.0f, 1.0f)(random_) >= chance) {
            return;
        }
    }
    if (heroes.healDropMax > 0 && pickups_.size() >= static_cast<size_t>(heroes.healDropMax)) {
        pickups_.erase(pickups_.begin());
    }
    pickups_.push_back({position, 0.0f, midBoss});
    ++stats_.dropped;
    stats_.bigDropped += midBoss ? 1 : 0;
}

void SurvivorHealPickups::Update(float dt, float pullScale, const CollectedFunction& onCollected)
{
    if (pickups_.empty() || dt <= 0.0f) {
        return;
    }
    auto& player = *world_.resources.player_;
    const myEngine::Vector3 self = player.GetWorldPosition();
    const float pull = kHealPullRadius * pullScale;
    for (auto it = pickups_.begin(); it != pickups_.end();) {
        it->age += dt;
        myEngine::Vector3 to{self.x - it->position.x, self.y - it->position.y, 0.0f};
        const float distance = myEngine::Length(to);
        if (distance <= kHealCollectRadius) {
            const float ratio = config_.heroes.healDropHeal * (it->big ? 1.5f : 1.0f);
            const int amount = (std::max)(1, static_cast<int>(std::round(static_cast<float>(player.GetMaxHp()) * ratio)));
            player.GetVitality().ReduceWound(static_cast<float>(amount));
            const int hpBefore = player.GetHp();
            player.GetVitality().Heal(amount);
            stats_.healed += amount;
            ++stats_.collected;
            onCollected((std::max)(0, player.GetHp() - hpBefore), amount);
            it = pickups_.erase(it);
            continue;
        }
        if (distance < pull && distance > 0.001f) {
            it->position = it->position + to * ((std::min)(distance, kHealPullSpeed * dt) / distance);
        }
        if (config_.heroes.healDropLife > 0.0f && it->age >= config_.heroes.healDropLife && !it->big) {
            it = pickups_.erase(it);
            continue;
        }
        ++it;
    }
}

void SurvivorHealPickups::Queue(myEngine::NeonGridRenderer& renderer) const
{
    for (const Pickup& heal : pickups_) {
        QueuePickup(renderer, heal);
    }
}

void SurvivorHealPickups::QueuePickup(myEngine::NeonGridRenderer& renderer, const Pickup& heal) const
{
    // 消える前の数秒は点滅する（中ボスの物は消えない）。
    const float left = config_.heroes.healDropLife - heal.age;
    if (!heal.big && config_.heroes.healDropLife > 0.0f && left < kHealBlinkSeconds && std::fmod(heal.age * 6.0f, 1.0f) < 0.4f) {
        return;
    }
    const float scale = heal.big ? 2.3f : 1.7f;
    // 落ちた瞬間は小さく、0.25秒でふくらむ。ゆっくり回り、少し脈打つ。
    const float grow = (std::min)(1.0f, heal.age / 0.25f);
    const float pulse = 1.0f + 0.06f * std::sin(heal.age * 5.0f);
    const float s = scale * grow * pulse;
    const float angle = 0.6f + std::sin(heal.age * 1.3f) * 0.5f;
    const myEngine::Vector3 u{std::cos(angle), std::sin(angle), 0.0f};
    const myEngine::Vector3 v{-u.y, u.x, 0.0f};
    const myEngine::Vector3 center{heal.position.x, heal.position.y, -0.35f};
    auto point = [&](float x, float y) { return center + u * (x * s) + v * (y * s); };
    // 柄：まっすぐな太い線。
    renderer.QueueLine(point(-0.5f, 0.0f), point(0.22f, 0.0f), 0.17f * s, kHealColor);
    // 頭：口が +u の方へ開いた輪（スパナの口）。
    constexpr int kHeadSides = 12;
    const float headRadius = 0.27f;
    const float gap = 0.75f;
    for (int n = 0; n < kHeadSides; ++n) {
        const float a = gap + (myEngine::kTwoPi - 2.0f * gap) * static_cast<float>(n) / kHeadSides;
        const float b = gap + (myEngine::kTwoPi - 2.0f * gap) * static_cast<float>(n + 1) / kHeadSides;
        renderer.QueueLine(point(0.42f + std::cos(a) * headRadius, std::sin(a) * headRadius),
                           point(0.42f + std::cos(b) * headRadius, std::sin(b) * headRadius), 0.13f * s, kHealColor);
    }
    // 尻：小さな輪。
    constexpr int kTailSides = 8;
    for (int n = 0; n < kTailSides; ++n) {
        const float a = myEngine::kTwoPi * static_cast<float>(n) / kTailSides;
        const float b = myEngine::kTwoPi * static_cast<float>(n + 1) / kTailSides;
        renderer.QueueLine(point(-0.6f + std::cos(a) * 0.12f, std::sin(a) * 0.12f), point(-0.6f + std::cos(b) * 0.12f, std::sin(b) * 0.12f),
                           0.08f * s, kHealColor);
    }
    // まわりの淡い輪：拾える物だと分かるように、ゆっくり脈打つ。
    constexpr int kHaloSides = 24;
    const float halo = 0.95f * s + 0.1f * std::sin(heal.age * 3.0f);
    const myEngine::Vector4 haloColor{kHealColor.x * 0.6f, kHealColor.y * 0.6f, kHealColor.z * 0.6f, 0.35f};
    for (int n = 0; n < kHaloSides; ++n) {
        const float a = myEngine::kTwoPi * static_cast<float>(n) / kHaloSides;
        const float b = myEngine::kTwoPi * static_cast<float>(n + 1) / kHaloSides;
        renderer.QueueLine(center + myEngine::Vector3{std::cos(a) * halo, std::sin(a) * halo, 0.0f},
                           center + myEngine::Vector3{std::cos(b) * halo, std::sin(b) * halo, 0.0f}, 0.05f, haloColor);
    }
}

bool SurvivorHealPickups::FindNearest(const myEngine::Vector3& position, float maxDistance, myEngine::Vector3& out) const
{
    float best = maxDistance;
    bool found = false;
    for (const Pickup& heal : pickups_) {
        const float distance = myEngine::Length(myEngine::Vector3{heal.position.x - position.x, heal.position.y - position.y, 0.0f});
        if (distance <= best) {
            best = distance;
            out = heal.position;
            found = true;
        }
    }
    return found;
}

} // namespace gameplay
