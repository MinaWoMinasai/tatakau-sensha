#include "game/run/session/SurvivorCinematicPhases.h"
#include "game/session/GameplaySystems.h"
#include <algorithm>
#include <array>

// 演出の段階（State Pattern）。宿敵の登場 → 宿敵との戦闘 → ふだん、宿敵の撃破 → ふだん。1段階1クラスで、次の段階は段階が自分で決める。

namespace gameplay {
namespace {
using Mode = SurvivorCinematic::Mode;
using Event = SurvivorCinematic::Event;
using Shot = SurvivorCinematic::Shot;

// 登場は止めて見せる秒数、撃破はスローの間の秒数（どちらも実時間）。
constexpr float kIntroSeconds = 2.6f;
constexpr float kDefeatSeconds = 2.4f;
// 撃破の演出で、追加の爆発を起こす時刻。
constexpr std::array<float, 3> kDefeatBurstSeconds{0.35f, 0.8f, 1.3f};

/// @brief 演出の無い、ふだんの段階。自機を真上から見る。
class IdlePhase final : public SurvivorCinematicPhase {
public:
    Mode GetMode() const override
    {
        return Mode::None;
    }
    Result Update(SurvivorCinematicScene&, Shot&) override
    {
        return {};
    }
    bool StaysInsideRoom() const override
    {
        return true;
    }
};

/// @brief 宿敵との戦闘。ふだんの追従と同じく、自機を同じ距離で見る（視野を広げない）。
class RivalFightPhase final : public SurvivorCinematicPhase {
public:
    Mode GetMode() const override
    {
        return Mode::RivalFight;
    }
    Result Update(SurvivorCinematicScene& scene, Shot& shot) override
    {
        if (!scene.frame.rivalActive) {
            return {Event::None, MakeIdlePhase()};
        }
        // 傾きの設定（hud.cinematicTilt）を上げたときだけ、少し傾ける。
        shot.tilt = 14.0f;
        return {};
    }
    bool StaysInsideRoom() const override
    {
        return true;
    }
};

/// @brief 宿敵の登場。宿敵へ寄り、白く光った姿から赤に戻りながら現れるのを見せる。
class RivalIntroPhase final : public SurvivorCinematicPhase {
public:
    Mode GetMode() const override
    {
        return Mode::RivalIntro;
    }
    Result Update(SurvivorCinematicScene& scene, Shot& shot) override
    {
        if (scene.world.resources.enemy_) {
            shot.focus = scene.world.resources.enemy_->GetWorldPosition();
        }
        shot.distance = 0.55f;
        shot.tilt = 28.0f;
        shot.letterbox = 1.0f;
        if (scene.time >= kIntroSeconds) {
            return {Event::FightStarted, std::make_unique<RivalFightPhase>()};
        }
        return {};
    }
    float GetProgress(float time) const override
    {
        return (std::clamp)(time / kIntroSeconds, 0.0f, 1.0f);
    }
};

/// @brief 宿敵の撃破。倒れた位置へ寄り、スローの間に爆発を重ねる。終わったら片付けて出口を開く。
class RivalDefeatPhase final : public SurvivorCinematicPhase {
public:
    Mode GetMode() const override
    {
        return Mode::RivalDefeat;
    }
    Result Update(SurvivorCinematicScene& scene, Shot& shot) override
    {
        shot.focus = scene.anchor;
        shot.distance = 0.6f;
        shot.tilt = 24.0f;
        shot.letterbox = 1.0f;
        FireBursts(scene);
        if (scene.time >= kDefeatSeconds) {
            return {Event::DefeatFinished, MakeIdlePhase()};
        }
        return {};
    }
    float GetProgress(float time) const override
    {
        return (std::clamp)(time / kDefeatSeconds, 0.0f, 1.0f);
    }

private:
    /// @brief 時刻が来た爆発を起こす。
    void FireBursts(SurvivorCinematicScene& scene)
    {
        while (bursts_ < kDefeatBurstSeconds.size() && scene.time >= kDefeatBurstSeconds[bursts_]) {
            std::uniform_real_distribution<float> offset(-2.5f, 2.5f);
            scene.world.combatEffects->TriggerDeathPostPulse(scene.anchor + myEngine::Vector3{offset(scene.random), offset(scene.random), 0.0f},
                                                             1.1f + 0.2f * static_cast<float>(bursts_));
            auto& presentation = scene.world.presentation;
            presentation.cameraShakeDuration_ = 0.3f;
            presentation.cameraShakeTimer_ = presentation.cameraShakeDuration_;
            presentation.cameraShakePower_ = 0.5f;
            ++bursts_;
        }
    }

    size_t bursts_ = 0;
};

/// @brief 自機の撃破。結果画面が出るまで、倒れた自機へ寄る。
class PlayerDownPhase final : public SurvivorCinematicPhase {
public:
    Mode GetMode() const override
    {
        return Mode::PlayerDown;
    }
    Result Update(SurvivorCinematicScene& scene, Shot& shot) override
    {
        shot.focus = scene.anchor;
        shot.distance = 0.5f;
        shot.tilt = 22.0f;
        shot.letterbox = 1.0f;
        return {};
    }
};
} // namespace

std::unique_ptr<SurvivorCinematicPhase> MakeIdlePhase()
{
    return std::make_unique<IdlePhase>();
}

std::unique_ptr<SurvivorCinematicPhase> MakeRivalIntroPhase()
{
    return std::make_unique<RivalIntroPhase>();
}

std::unique_ptr<SurvivorCinematicPhase> MakeRivalDefeatPhase()
{
    return std::make_unique<RivalDefeatPhase>();
}

std::unique_ptr<SurvivorCinematicPhase> MakePlayerDownPhase()
{
    return std::make_unique<PlayerDownPhase>();
}

} // namespace gameplay
