#pragma once
#include "MathTypes.h"
#include "game/enemy/boss/RivalBossCombat.h"

class AttackController;
class BulletManager;
class Player;

namespace boss {
class Navigator;

/// @brief 宿敵の操縦。行動の順番は RivalBossCombat が決め、ここは動く向き・突進先・弾を決める。
class RivalPilot {
public:
    /// @brief 宿敵が見る物と、今の体の状態。
    struct Context {
        const Navigator& navigator;
        Player& player;
        const BulletManager& bullets;
        AttackController& attack;
        myEngine::Vector3 position;
        float bodyRadius;
        float hpRatio;
        float bulletHp; ///< 弾の耐久度の設定。宿敵の弾には専用の下限もある。
    };
    /// @brief 表示用の、攻撃の段階・残弾・突進の方向。
    struct Status {
        bool enabled = false;
        bool phase2 = false;
        RivalBossCombat::Phase phase = RivalBossCombat::Phase::Reposition;
        RivalBossCombat::Pattern pattern = RivalBossCombat::Pattern::AimedBurst;
        float progress = 0.0f;
        int ammo = 0;
        int capacity = 0;
        unsigned shotsFired = 0, dashCount = 0, reloadCount = 0;
        myEngine::Vector3 direction{1.0f, 0.0f, 0.0f};
        myEngine::Vector3 dashDirection{0.0f, 1.0f, 0.0f};
        float dashDistance = 0.0f;
    };

    /// @brief 行動を最初からやり直す。強さ・弾の見た目の設定は保つ。
    void Reset();
    void SetTuning(const RivalBossCombat::Tuning& tuning)
    {
        combat_.SetTuning(tuning);
    }

    /// @brief 撃つ弾の形：速さの倍率と、当たりの半径（0なら弾の既定値）。
    struct BulletShape {
        float speedScale = 1.0f;
        float radius = 0.0f;
    };

    /// @brief 撃つ弾の形を替える。次に撃つ弾から効く。
    void ShapeBullets(const BulletShape& shape)
    {
        bulletShape_ = shape;
    }

    /// @brief 行動を進め、速度（60FPS基準の1フレームあたり）と向きを決める。
    /// @return 撃ったら true。
    bool Update(const Context& context, myEngine::Vector3& velocity, float& rotation, float deltaTime);

    bool IsDashing() const
    {
        return combat_.GetPhase() == RivalBossCombat::Phase::Dash;
    }
    /// @brief 壁に当たった突進を終える。通常の突進は再装填、避けるための突進は位置取りへ戻る。
    void FinishDash();
    /// @brief 残りの突進の距離を捨てる（倒れたとき）。
    void ClearDashDistance()
    {
        dashDistance_ = 0.0f;
    }
    Status GetStatus() const;

private:
    /// @brief 自機の位置から求めた、今の向きと距離。
    struct Sight {
        myEngine::Vector3 toward;
        float distance;
    };

    bool IsThreatened(const Context& context) const;
    void ChooseDash(const Context& context, const myEngine::Vector3& toward);
    myEngine::Vector3 DashVelocity(float deltaTime);
    myEngine::Vector3 DesiredVelocity(const Context& context, const Sight& sight, float deltaTime);
    /// @brief desired が塞がっていれば、回り道・反対回り・後退・前進の順に選び直す。
    myEngine::Vector3 AvoidWalls(const Context& context, const myEngine::Vector3& desired, const myEngine::Vector3& toward,
                                 float deltaTime);
    void Fire(const Context& context, const RivalBossCombat::Shot& shot) const;

    RivalBossCombat combat_{};
    myEngine::Vector3 dashDirection_{0.0f, 1.0f, 0.0f};
    float dashDistance_ = 0.0f;
    myEngine::Vector3 pathDirection_{};
    float pathTimer_ = 0.0f;
    float strafeSign_ = 1.0f;
    BulletShape bulletShape_{};
};
} // namespace boss
