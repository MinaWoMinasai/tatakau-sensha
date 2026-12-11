#pragma once
#include "game/run/session/SurvivorCinematic.h"
#include <memory>
#include <random>

namespace gameplay {

/// @brief 演出の段階が、更新のときに使う物。
struct SurvivorCinematicScene {
    GameWorld& world;
    const SurvivorCinematic::Frame& frame;
    /// @brief 爆発の位置をずらす乱数（出撃で共有している物）。
    std::mt19937& random;
    /// @brief この段階に入ってからの秒。
    float time = 0.0f;
    /// @brief 見る点（倒れた位置）。
    myEngine::Vector3 anchor{};
};

/// @brief 演出の段階（状態）の共通の型。カメラの目標を決め、終わりの時刻と次の段階は、段階が自分で決める。
/// 段階を足すとき：SurvivorCinematicPhases.cpp にクラスを1つ足し、作る関数をここに並べる。
class SurvivorCinematicPhase {
public:
    /// @brief 1回の更新の結果。next が空なら、この段階を続ける。
    struct Result {
        SurvivorCinematic::Event event = SurvivorCinematic::Event::None;
        std::unique_ptr<SurvivorCinematicPhase> next;
    };

    virtual ~SurvivorCinematicPhase() = default;
    virtual SurvivorCinematic::Mode GetMode() const = 0;
    /// @brief 段階を進め、カメラの目標を shot に入れる。shot には、自機を真上から見る値が入っている。
    virtual Result Update(SurvivorCinematicScene& scene, SurvivorCinematic::Shot& shot) = 0;
    /// @brief ふだんの追従と同じく、カメラを部屋の枠の内側で止めるか（演出が終わったときに跳ばないように）。
    virtual bool StaysInsideRoom() const
    {
        return false;
    }
    /// @brief 演出の進み（0〜1）。長さの決まっていない段階では負。
    virtual float GetProgress(float time) const
    {
        (void)time;
        return -1.0f;
    }
};

/// @brief 演出の無い、ふだんの段階。
std::unique_ptr<SurvivorCinematicPhase> MakeIdlePhase();
std::unique_ptr<SurvivorCinematicPhase> MakeRivalIntroPhase();
std::unique_ptr<SurvivorCinematicPhase> MakeRivalDefeatPhase();
std::unique_ptr<SurvivorCinematicPhase> MakePlayerDownPhase();

} // namespace gameplay
