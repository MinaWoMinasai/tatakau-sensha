#include "game/run/session/SurvivorPickups.h"
#include "Calculation.h"
#include "game/render/neon/NeonGridRenderer.h"
#include "game/render/neon/RainbowColor.h"
#include <algorithm>
#include <cmath>

namespace gameplay {
namespace {
// 落ちた直後の散らばりが止まる速さ（1秒あたりの減り方）。
constexpr float kScatterDamping = 6.0f;
// 回収器の3段：落ちてこの秒がたった欠片は、距離によらず寄ってくる。
constexpr float kHomingSeconds = 0.6f;
constexpr int kMaxTier = 5;
// 段ごとの色（白・緑・青・紫・金）。虹は時間で流す。光らせるため 1 を超える明るさにする。
constexpr std::array<myEngine::Vector3, kMaxTier> kTierColors{{
    {1.55f, 1.55f, 1.55f},
    {0.35f, 1.75f, 0.50f},
    {0.30f, 0.85f, 2.00f},
    {1.30f, 0.40f, 2.00f},
    {2.00f, 1.40f, 0.30f},
}};
constexpr float kRainbowBrightness = 1.9f;
constexpr float kRainbowSaturation = 0.9f;
// 場所による虹の色のずれ（1単位で何周）。並んだ虹の欠片が波のように色を変える。
constexpr float kRainbowWave = 0.04f;
// 大きさ：基本の半径と、1段ごとに足す半径。六角形は文字を入れるので大きくする。
constexpr float kLetterRadius = 0.30f;
constexpr float kHexagonRadius = 0.42f;
constexpr float kRadiusPerTier = 0.045f;
// 出てきたときと段が上がったときに弾む秒と、弾む強さ。
constexpr float kSpawnPopSeconds = 0.28f;
constexpr float kTierPopSeconds = 0.3f;
constexpr float kTierPopScale = 0.45f;
// 拾えるまでの間は、少し薄く見せる。
constexpr float kWaitingAlpha = 0.55f;
// 線の太さ（半径に対する割合）と、まわりの淡い光（太さの倍・明るさの割合）。
constexpr float kLineWidth = 0.10f;
constexpr float kHaloWidth = 3.2f;
constexpr float kHaloAlpha = 0.22f;
// 欠片を床より少し手前に置く。
constexpr float kShardDepth = -0.25f;

/// @brief 文字の線（-0.5〜0.5 の箱の中の、始点と終点）。
struct Stroke {
    float x0, y0, x1, y1;
};

constexpr std::array<Stroke, 4> kLetterE{
    {{-0.3f, -0.5f, -0.3f, 0.5f}, {-0.3f, 0.5f, 0.3f, 0.5f}, {-0.3f, 0.0f, 0.2f, 0.0f}, {-0.3f, -0.5f, 0.3f, -0.5f}}};
constexpr std::array<Stroke, 2> kPlus{{{0.45f, 0.2f, 0.85f, 0.2f}, {0.65f, 0.0f, 0.65f, 0.4f}}};
// 「EXP」：1文字の幅 0.5、間 0.2。
constexpr std::array<Stroke, 9> kLettersExp{{{-0.95f, -0.5f, -0.95f, 0.5f},
                                             {-0.95f, 0.5f, -0.45f, 0.5f},
                                             {-0.95f, 0.0f, -0.55f, 0.0f},
                                             {-0.95f, -0.5f, -0.45f, -0.5f},
                                             {-0.25f, -0.5f, 0.25f, 0.5f},
                                             {-0.25f, 0.5f, 0.25f, -0.5f},
                                             {0.45f, -0.5f, 0.45f, 0.5f},
                                             {0.45f, 0.5f, 0.95f, 0.5f},
                                             {0.95f, 0.5f, 0.95f, 0.0f}}};
constexpr Stroke kExpBowl{0.95f, 0.0f, 0.45f, 0.0f};
// E+ は「+」の分だけ左へ寄せて、真ん中に見せる。
constexpr float kPlusShift = -0.2f;
// 六角形の中の文字の高さ（半径に対する割合）。
constexpr float kExpHeight = 0.42f;
constexpr int kHexagonSides = 6;
// 紫（3段）から上は「E+」。
constexpr int kPlusTier = 3;

/// @brief 行きすぎて戻る弾み（0→1、少し 1 を超えてから 1 に落ち着く）。
float EaseOutBack(float t)
{
    constexpr float kBack = 1.70158f;
    const float u = t - 1.0f;
    return 1.0f + u * u * ((kBack + 1.0f) * u + kBack);
}
} // namespace

int SurvivorPickups::TierOf(int pieces) const
{
    int tier = 0;
    for (const int need : config_.rules.tierShards) {
        tier += pieces >= need ? 1 : 0;
    }
    return (std::min)(tier, kMaxTier);
}

int SurvivorPickups::CollectedValue(const Shard& shard) const
{
    const float bonus = 1.0f + config_.rules.tierBonus * static_cast<float>(shard.tier);
    return static_cast<int>(std::lround(static_cast<float>(shard.value) * bonus));
}

void SurvivorPickups::Drop(const myEngine::Vector3& position, uint32_t value, std::mt19937& random)
{
    if (value == 0) {
        return;
    }
    const int perShard = (std::max)(1, config_.valuePerShard);
    int remaining = static_cast<int>(value);
    const int count = (remaining + perShard - 1) / perShard;
    std::uniform_real_distribution<float> angle(0.0f, myEngine::kTwoPi);
    std::uniform_real_distribution<float> speed(2.0f, 6.0f);
    for (int i = 0; i < count; ++i) {
        const int shardValue = (std::min)(perShard, remaining);
        remaining -= shardValue;
        if (shards_.size() >= config_.maxShards && !shards_.empty()) {
            // 上限を超えたら、新しく作らずに既にある欠片へ足す。
            std::uniform_int_distribution<size_t> pick(0, shards_.size() - 1);
            Shard& target = shards_[pick(random)];
            target.value += shardValue;
            ++target.pieces;
            target.tier = (std::max)(target.tier, TierOf(target.pieces));
            continue;
        }
        // 撃破位置から少し散らばる（1体から複数出るときに重ならないように）。
        const float a = angle(random), s = count > 1 ? speed(random) : speed(random) * 0.4f;
        Shard shard;
        shard.position = {position.x, position.y, 0.0f};
        shard.velocity = {std::cos(a) * s, std::sin(a) * s, 0.0f};
        shard.value = shardValue;
        shard.phase = angle(random);
        shards_.push_back(shard);
    }
}

bool SurvivorPickups::Pull(Shard& shard, const myEngine::Vector3& toPlayer, float distance, float dt) const
{
    // 速さは加速して上限まで上げ、向きは自機の方へ曲げる。前の向きの速さが残り続けないので、自機のまわりを回り続けない。
    const myEngine::Vector3 direction = toPlayer / distance;
    const float speed = (std::min)(config_.pullMaxSpeed, myEngine::Length(shard.velocity) + config_.pullAcceleration * dt);
    const float turn = 1.0f - std::exp(-config_.rules.steer * dt);
    shard.velocity = shard.velocity + (direction * speed - shard.velocity) * turn;
    // 1回の動きで自機まで届くなら、通り過ぎずにその場で拾う。
    return myEngine::Length(shard.velocity) * dt >= distance;
}

int SurvivorPickups::Update(float dt, const myEngine::Vector3& player, float magnetScale, bool homing,
                            const std::vector<myEngine::Vector3>& gatherers, float gatherRadius)
{
    const auto gathered = [&](const myEngine::Vector3& position) {
        return gatherRadius > 0.0f && std::any_of(gatherers.begin(), gatherers.end(), [&](const myEngine::Vector3& from) {
                   return std::hypot(from.x - position.x, from.y - position.y) <= gatherRadius;
               });
    };
    time_ += dt;
    int collected = 0;
    const float magnet = config_.magnetRadius * magnetScale;
    for (auto& shard : shards_) {
        shard.age += dt;
        shard.pop = (std::max)(0.0f, shard.pop - dt);
        const bool waiting = shard.age < config_.rules.pickupDelay;
        myEngine::Vector3 toPlayer{player.x - shard.position.x, player.y - shard.position.y, 0.0f};
        const float distance = myEngine::Length(toPlayer);
        if (!waiting && distance <= config_.collectRadius) {
            collected += CollectedValue(shard);
            shard.value = 0;
            ++pickedCount_;
            continue;
        }
        if (!waiting && !shard.attracted && (distance <= magnet || (homing && shard.age >= kHomingSeconds) || gathered(shard.position))) {
            shard.attracted = true;
        }
        if (shard.attracted) {
            // 一度吸い寄せ始めたら、範囲の外へ出ても追い続ける。
            if (Pull(shard, toPlayer, distance, dt)) {
                collected += CollectedValue(shard);
                shard.value = 0;
                ++pickedCount_;
                continue;
            }
        } else {
            // 落ちた直後の散らばりは、すぐに止まる。止まった後は、近くの欠片へゆっくり寄っていく。
            shard.velocity = shard.velocity * (std::max)(0.0f, 1.0f - kScatterDamping * dt);
            if (!waiting) {
                shard.position += shard.drift * dt;
            }
        }
        shard.position += shard.velocity * dt;
    }
    if (config_.rules.mergeRadius > 0.0f) {
        mergeTimer_ += dt;
        if (mergeTimer_ >= config_.rules.mergeInterval) {
            mergeTimer_ = 0.0f;
            Merge();
        }
    }
    shards_.erase(std::remove_if(shards_.begin(), shards_.end(),
                                 [](const Shard& shard) {
                                     return shard.value <= 0;
                                 }),
                  shards_.end());
    return collected;
}

void SurvivorPickups::Merge()
{
    const float reach = config_.rules.mergeRadius * config_.rules.mergeRadius;
    const auto settled = [this](const Shard& shard) {
        return shard.value > 0 && !shard.attracted && shard.age >= config_.rules.pickupDelay;
    };
    for (size_t i = 0; i < shards_.size(); ++i) {
        for (size_t j = i + 1; j < shards_.size() && settled(shards_[i]); ++j) {
            if (!settled(shards_[j])) {
                continue;
            }
            const float dx = shards_[i].position.x - shards_[j].position.x, dy = shards_[i].position.y - shards_[j].position.y;
            if (dx * dx + dy * dy > reach) {
                continue;
            }
            // 大きい方へ、小さい方が吸い込まれる（大きい方の場所はそのまま）。
            Shard& keep = shards_[i].pieces >= shards_[j].pieces ? shards_[i] : shards_[j];
            Shard& gone = &keep == &shards_[i] ? shards_[j] : shards_[i];
            keep.value += gone.value;
            keep.pieces += gone.pieces;
            gone.value = 0;
            const int tier = TierOf(keep.pieces);
            if (tier > keep.tier) {
                keep.tier = tier;
                keep.pop = kTierPopSeconds;
                ++tierUps_;
            }
        }
    }
    // くっつかなかった欠片：いちばん近い欠片の方へ寄る向きを決める（次に調べるまで、その向きに動く）。
    const float gather = config_.rules.gatherRadius * config_.rules.gatherRadius;
    for (Shard& shard : shards_) {
        shard.drift = {};
        if (!settled(shard) || config_.rules.gatherSpeed <= 0.0f) {
            continue;
        }
        float best = gather;
        const Shard* nearest = nullptr;
        for (const Shard& other : shards_) {
            if (&other == &shard || !settled(other)) {
                continue;
            }
            const float dx = other.position.x - shard.position.x, dy = other.position.y - shard.position.y;
            const float distance = dx * dx + dy * dy;
            if (distance < best) {
                best = distance;
                nearest = &other;
            }
        }
        if (nearest) {
            const float length = std::sqrt(best);
            shard.drift = myEngine::Vector3{nearest->position.x - shard.position.x, nearest->position.y - shard.position.y, 0.0f} *
                          (config_.rules.gatherSpeed / (std::max)(length, 0.001f));
        }
    }
}

void SurvivorPickups::Queue(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraRight, const myEngine::Vector3& cameraUp,
                            const myEngine::Vector3& viewCenter, float halfWidth, float halfHeight) const
{
    const myEngine::Vector3 cameraForward = myEngine::Normalize(myEngine::Cross(cameraRight, cameraUp));
    for (const auto& shard : shards_) {
        if (shard.value <= 0 || std::abs(shard.position.x - viewCenter.x) > halfWidth ||
            std::abs(shard.position.y - viewCenter.y) > halfHeight) {
            continue;
        }
        QueueShard(renderer, shard, cameraRight, cameraUp, cameraForward);
    }
}

void SurvivorPickups::QueueShard(myEngine::NeonGridRenderer& renderer, const Shard& shard, const myEngine::Vector3& cameraRight,
                                 const myEngine::Vector3& cameraUp, const myEngine::Vector3& cameraForward) const
{
    const auto& rules = config_.rules;
    // 大きさ：出てきたときに弾み、ゆっくり脈打ち、段が上がった瞬間にもう一度弾む。
    const float spawn = EaseOutBack((std::min)(1.0f, shard.age / kSpawnPopSeconds));
    const float pulse = 1.0f + rules.pulse * std::sin(shard.age * rules.bobSpeed * 1.7f + shard.phase);
    const float pop = shard.pop > 0.0f ? 1.0f + kTierPopScale * std::sin(myEngine::kPi * (1.0f - shard.pop / kTierPopSeconds)) : 1.0f;
    const float radius = ((rules.hexagon ? kHexagonRadius : kLetterRadius) + kRadiusPerTier * static_cast<float>(shard.tier)) * rules.size *
                         spawn * pulse * pop;
    if (radius <= 0.001f) {
        return;
    }
    // 上下にゆっくり揺れる（欠片ごとにずらす）。
    const myEngine::Vector3 center = myEngine::Vector3{shard.position.x, shard.position.y, kShardDepth} +
                                     cameraUp * (rules.bob * std::sin(shard.age * rules.bobSpeed + shard.phase));
    const myEngine::Vector3 tint =
        shard.tier >= kMaxTier
            ? RainbowColor(time_ * rules.rainbowSpeed + (shard.position.x + shard.position.y) * kRainbowWave, kRainbowSaturation) *
                  kRainbowBrightness
            : kTierColors[shard.tier];
    const float alpha = shard.age < rules.pickupDelay ? kWaitingAlpha : 1.0f;
    const myEngine::Vector4 core{tint.x, tint.y, tint.z, alpha};
    const myEngine::Vector4 halo{tint.x, tint.y, tint.z, alpha * kHaloAlpha};
    const float width = radius * kLineWidth;
    // 線は芯と、そのまわりの淡い光の2本で描く（明るい芯がブルームで広がる）。
    const auto line = [&](const myEngine::Vector3& a, const myEngine::Vector3& b) {
        renderer.QueueCameraFacingLine(a, b, width * kHaloWidth, halo, cameraForward);
        renderer.QueueCameraFacingLine(a, b, width, core, cameraForward);
    };
    const auto strokes = [&](const auto& list, float scale, float shiftX) {
        for (const Stroke& stroke : list) {
            line(center + cameraRight * ((stroke.x0 + shiftX) * scale) + cameraUp * (stroke.y0 * scale),
                 center + cameraRight * ((stroke.x1 + shiftX) * scale) + cameraUp * (stroke.y1 * scale));
        }
    };
    if (!rules.hexagon) {
        const bool plus = shard.tier >= kPlusTier;
        const float shift = plus ? kPlusShift : 0.0f;
        strokes(kLetterE, radius * 2.0f, shift);
        if (plus) {
            strokes(kPlus, radius * 2.0f, shift);
        }
        return;
    }
    // 六角形の枠（頂点を上に）と、中の「EXP」。
    for (int i = 0; i < kHexagonSides; ++i) {
        const auto corner = [&](int index) {
            const float angle = myEngine::kHalfPi + myEngine::kTwoPi * static_cast<float>(index) / static_cast<float>(kHexagonSides);
            return center + cameraRight * (std::cos(angle) * radius) + cameraUp * (std::sin(angle) * radius);
        };
        line(corner(i), corner(i + 1));
    }
    const float letter = radius * kExpHeight;
    strokes(kLettersExp, letter, 0.0f);
    strokes(std::array<Stroke, 1>{kExpBowl}, letter, 0.0f);
}

bool SurvivorPickups::FindNearest(const myEngine::Vector3& position, float maxDistance, myEngine::Vector3& out) const
{
    float best = maxDistance;
    bool found = false;
    for (const auto& shard : shards_) {
        const float distance = myEngine::Length(myEngine::Vector3{shard.position.x - position.x, shard.position.y - position.y, 0.0f});
        if (distance < best) {
            best = distance;
            out = shard.position;
            found = true;
        }
    }
    return found;
}

int SurvivorPickups::GetPendingValue() const
{
    int total = 0;
    for (const auto& shard : shards_) {
        total += shard.value;
    }
    return total;
}

} // namespace gameplay
