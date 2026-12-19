#pragma once
#include "game/exp/ExpEnemyStats.h"
#include "MathTypes.h"
#include <cstdint>
#include <memory>

class AttackController;
class ExpEnemy;
class Player;
class Stage;
enum class ExpEnemyType;

namespace expenemy {
class RolePainter;

/// @brief 指揮官が召喚した数の記録。召喚の要求は溜めず、1回ぶんだけ持つ。
class SummonLedger {
public:
    void Request()
    {
        requested_ = true;
    }

    /// @brief 要求の有無を返して消す。
    bool Consume()
    {
        const bool request = requested_;
        requested_ = false;
        return request;
    }

    /// @brief 召喚した個体の累計を1増やす。倒されても減らさない。
    void Record()
    {
        ++total_;
    }

    int GetTotal() const
    {
        return total_;
    }

private:
    bool requested_ = false;
    int total_ = 0;
};

/// @brief 動き回って戦う敵の役割（妨害・召喚・斬る・突進・銃・盾）。種類ごとの攻撃の周期と見た目を持つ。
/// @details 標的を見る→向く→攻撃と移動を決める→体を動かす、の順は Update が決め、違いだけを派生クラスが書く。
class Role {
public:
    /// @brief 1回の更新で使う物。前半は敵の本体が渡し、後半（標的）は Update が計算して入れる。
    struct Context {
        ExpEnemy& body;
        Stage& stage;
        Player* player;
        AttackController& attack;
        const AuthoredStats& authored;
        const Balance& balance;
        myEngine::Vector3& aimDirection;
        float deltaTime;

        myEngine::Vector3 origin{};
        myEngine::Vector3 toTarget{};
        myEngine::Vector3 targetDirection{};
        myEngine::Vector3 tangent{}; ///< 標的のまわりを回る向き。
        float distance = 0.0f;
        bool hasTarget = false;
        bool visible = false;
    };

    Role(ExpEnemyType type, const myEngine::Vector3& spawnPosition);
    virtual ~Role() = default;
    Role(const Role&) = delete;
    Role& operator=(const Role&) = delete;

    /// @brief 照準・攻撃周期・自律移動を進める。押し返しは敵の本体が動かす。
    void Update(Context& context);

    /// @brief 体が動き終わった位置から、攻撃予告の線の長さを決める。
    virtual void UpdateTelegraph(const Context&) {}

    /// @brief 光の残り時間を進める。
    virtual void AdvanceEffects(float) {}

    /// @brief 体・攻撃予告・残弾などを描く。
    virtual void Draw(const RolePainter& painter) const = 0;

    /// @brief 弾倉の数と再装填の秒を決めて満タンに戻す。0以下は種類の既定値。弾倉がなければ何もしない。
    virtual void ReloadMagazine(int, float) {}

    /// @brief 向きを固定している段階か。
    virtual bool IsAimLocked() const = 0;

    /// @brief 攻撃後の隙（再装填・回復）の段階か。
    virtual bool IsRecovering() const
    {
        return false;
    }

    /// @brief 速く動いている最中か。壁に当たったら、その回の残りを進めない。
    virtual bool IsDashing() const
    {
        return false;
    }

    /// @brief 強い押し返しで、突進や短いダッシュを止める。
    virtual void Interrupt() {}

    /// @brief 自機に触れたとき。突進が当たって止まったら true。
    virtual bool OnTouchPlayer()
    {
        return false;
    }

    /// @brief 攻撃を受けた向き。盾の判定に使う。
    struct Hit {
        myEngine::Vector3 position; ///< 受けた敵の位置。
        myEngine::Vector3 facing;   ///< 受けた敵の向き。
        myEngine::Vector3 source;   ///< 攻撃が来た側の位置。
    };

    /// @brief 正面の盾で受けた後のダメージを返す。盾がなければ amount のまま。
    virtual uint32_t ReduceDamage(uint32_t amount, const Hit&, bool)
    {
        return amount;
    }

    /// @brief 正面で弾を跳ね返せたら true。弾を作るのは呼び出し側。
    virtual bool TryReflect(const Hit&)
    {
        return false;
    }

    /// @brief 召喚の記録を返す。召喚しない役割では nullptr。
    virtual SummonLedger* GetSummons()
    {
        return nullptr;
    }

protected:
    /// @brief 役割ごとの攻撃と移動。移動したければ Navigate を呼ぶ。
    virtual void Act(const Context& context) = 0;

    /// @brief 次の照準の向きを返す。既定ではすぐに desired を向く。
    virtual myEngine::Vector3 TurnTo(const myEngine::Vector3&, const myEngine::Vector3& desired, float) const
    {
        return desired;
    }

    /// @brief 向きを変えてよいか。
    virtual bool CanTurn() const
    {
        return !IsAimLocked();
    }

    /// @brief 攻撃の構えで、すぐに足を止めるか。
    virtual bool IsBraced() const
    {
        return false;
    }

    /// @brief direction へ speed（毎秒）で進む目標速度を決める。
    /// @param pathToTarget 標的へ近づく移動か。前が塞がっていれば回り道をさがす。
    void Navigate(const Context& context, const myEngine::Vector3& direction, float speed, bool pathToTarget);

    ExpEnemyType GetType() const
    {
        return type_;
    }

    /// @brief 同じ種類がいっせいに動かないようにする、出現位置から決めた秒数のずれ。
    float GetStagger() const
    {
        return stagger_;
    }

private:
    void FindTarget(Context& context) const;
    void Move(const Context& context);

    ExpEnemyType type_;
    float stagger_ = 0.0f;
    float orbitSign_ = 1.0f;
    float repathTimer_ = 0.0f;
    myEngine::Vector3 waypoint_{};
    myEngine::Vector3 moveVelocity_{};
    myEngine::Vector3 desiredVelocity_{};
    bool movingToTarget_ = false;
    bool wasDashing_ = false;
};

/// @brief 種類に合う役割を作る。図形と動かない砲には役割がなく nullptr。
std::unique_ptr<Role> MakeRole(ExpEnemyType type, const myEngine::Vector3& spawnPosition);
} // namespace expenemy
