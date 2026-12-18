#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

/// @brief 自機の体力。HP・シールド・無敵時間・傷・被弾の上限・立ち直りと、その記録を持つ。
/// @note HP が0になったことは呼び出し側が GetHp で見て、倒れる処理をする。0になった後は、回復も被弾もしない。
class PlayerVitality {
public:
    /// @brief 触れた相手から受けた後の、ふつうの無敵時間（秒）。
    static constexpr float kContactInvincibleSeconds = 0.45f;

    /// @brief シールド。最大HPに比例した上限を持ち、被弾でHPより先に減る。
    struct ShieldConfig {
        bool enabled = false;
        /// @brief シールドの上限の、最大HPに対する割合。
        float maxHpRatio = 0.2f;
        /// @brief 最後に被弾してから回復が始まるまでの秒数。
        float regenDelay = 3.0f;
        /// @brief 回復中に毎秒戻る量の、シールドの上限に対する割合。
        float regenPerSecond = 0.25f;
    };

    /// @brief 被弾の決まり。enabled なら被弾の後の無敵時間を使わず、
    /// 1回の被弾・1秒に受ける量・同じ相手から当たる間隔に上限を付け、受けたダメージの一部を「傷」にする。
    struct DamageRules {
        bool enabled = false;
        /// @brief 1回の被弾の上限（最大HPに対する割合）。
        float maxHitRatio = 0.2f;
        /// @brief 1秒に受けるダメージの上限（最大HPに対する割合）。
        float maxPerSecondRatio = 0.3f;
        /// @brief 同じ相手から当たる間隔（秒）。
        float sameSourceSeconds = 0.5f;
        /// @brief 受けたダメージのうち、傷になる割合（治すまで HP はそこまでしか戻らない）。
        float woundRatio = 0.3f;
        /// @brief 敵に触れたときに自機が押される強さの倍率（1 でふつう、0 で押されない。敵の弾は変えない）。
        float contactKnockback = 1.0f;
        /// @brief ダメージを受けた後、どの相手からも受けない秒（0 で無し）。
        float hurtInvincible = 0.0f;
    };

    /// @brief 1回の被弾。
    struct Hit {
        uint32_t amount = 0;
        /// @brief 受けた後の無敵時間（秒）。被弾の決まりが有効なら使わない。
        float invincibleSeconds = kContactInvincibleSeconds;
        /// @brief 当たった相手の id。0 なら分からない（同じ相手から当たる間隔を見ない）。
        uint64_t source = 0;
        /// @brief 死因に出す相手の名前。
        std::string name;
    };

    /// @brief 被弾と回復の記録。被弾の決まりが有効な間だけ数える物が多い。
    struct Records {
        /// @brief 決まりを通った被弾の合計（無敵の自動確認でも数える）。
        uint64_t damageTaken = 0;
        /// @brief 被弾で実際に減った HP の合計（シールドや反応装甲で防いだ分は入らない）。
        uint64_t hpLost = 0;
        /// @brief 上限で削った量。
        uint64_t capped = 0;
        /// @brief 実際に戻った HP の合計。
        uint64_t healed = 0;
        uint32_t hits = 0;
        /// @brief 同じ相手の間隔と、共通の無敵時間で防いだ回数。
        uint32_t sameSourceBlocked = 0;
        uint32_t invincibleBlocked = 0;
        /// @brief 反応装甲で防いだ回数と、立ち直った回数。
        uint32_t guardBlocks = 0;
        uint32_t revivesUsed = 0;
        /// @brief 決まりを通った最後の被弾の相手の名前（死因）。
        std::string lastHit;
    };

    /// @brief 無敵時間・シールドの回復・被弾の光を進める。
    void Update(float deltaTime);
    /// @brief 部屋を移るとき：短い無敵時間を付け、被弾の光を消す。
    void ResetForRoom();

    void TakeDamage(const Hit& hit);
    /// @brief HP を戻す。傷がある間は「最大HP − 傷」まで。
    void Heal(int amount);
    /// @brief HP を費用として払う。被弾ではないため、防げず、致死にもならない。
    /// @return 払って HP が1以上残るなら true。払えなければ何もせず false。
    bool Spend(int amount);

    int GetHp() const
    {
        return hp_;
    }

    int GetMaxHp() const
    {
        return maxHp_;
    }

    /// @brief もとの最大HP。heal なら満タンにする。偽でも、満タンだったなら新しい最大HPにする。
    void SetBaseMaxHp(int maxHp, bool heal);
    /// @brief 最大HPを機体の値にする（0 ならもとの最大HPに戻す）。heal の働きは SetBaseMaxHp と同じ。
    void SetMaxHpOverride(int maxHp, bool heal);

    bool IsInvincible() const
    {
        return invincibleSeconds_ > 0.0f;
    }

    float GetInvincibleSeconds() const
    {
        return invincibleSeconds_;
    }

    /// @brief 被弾で光っている残りの割合（0〜1）。
    float GetFeedbackRatio() const;

    /// @brief 被ダメージを無効にする開発用の設定。
    void SetDebugNoDamage(bool enabled)
    {
        debugNoDamage_ = enabled;
    }

    bool IsDebugNoDamage() const
    {
        return debugNoDamage_;
    }

    /// @brief シールドを設定し、満タンにする。
    void ConfigureShield(const ShieldConfig& config);

    /// @brief シールドの設定だけを替える（今のシールドは保ち、上限は次の更新で合わせる）。
    void SetShieldConfig(const ShieldConfig& config)
    {
        shieldConfig_ = config;
    }

    /// @brief シールドを持っているか（無効か、上限が0なら偽）。
    bool HasShield() const
    {
        return ShieldCapacity() > 0.0f;
    }

    /// @brief シールドの残りの割合（0〜1）。シールドが無ければ0。
    float ShieldRatio() const
    {
        const float capacity = ShieldCapacity();
        return capacity > 0.0f ? shield_ / capacity : 0.0f;
    }

    /// @brief 被弾の決まりを入れ、傷と上限の記録を0に戻す。
    void ConfigureDamageRules(const DamageRules& rules);

    const DamageRules& GetDamageRules() const
    {
        return rules_;
    }

    /// @brief 受けるダメージの倍率（機体の固有の働き）。1回と1秒の上限で削った後に掛ける。
    void SetDamageTakenScale(float scale)
    {
        damageTakenScale_ = scale;
    }

    /// @brief 今の傷（HP の上限から引かれる量）。
    int GetWound() const
    {
        return static_cast<int>(wound_);
    }

    void ReduceWound(float amount);

    void ClearWound()
    {
        wound_ = 0.0f;
    }

    /// @brief 反応装甲：ready なら、次の当たりを1回だけ防ぐ（防いだら少しの間無敵）。
    void SetGuardReady(bool ready)
    {
        guardReady_ = ready;
    }

    bool IsGuardReady() const
    {
        return guardReady_;
    }

    /// @brief 予備の動力：count 回、倒れる当たりで HP を最大の hpRatio 倍にして立ち直る。
    void SetRevives(int count, float hpRatio);

    /// @brief 立ち直った直後なら真を返し、偽に戻す（演出を一度だけ出す）。
    bool ConsumeRevived()
    {
        return std::exchange(revived_, false);
    }

    const Records& GetRecords() const
    {
        return records_;
    }

private:
    /// @brief シールドの上限。無効なら0。
    float ShieldCapacity() const
    {
        return shieldConfig_.enabled ? static_cast<float>(maxHp_) * shieldConfig_.maxHpRatio : 0.0f;
    }
    /// @brief 被弾の決まりで量を決める。当たらないなら0。
    uint32_t ApplyRules(const Hit& hit);
    /// @brief 同じ相手の間隔か、共通の無敵時間で防ぐか。
    bool IsBlocked(uint64_t source);
    /// @brief 1回と、最近1秒の合計の上限で削る。
    uint32_t Cap(uint32_t amount);
    /// @brief シールドで受け、残りの量を返す。
    uint32_t AbsorbWithShield(uint32_t amount);
    void ApplyMaxHp(bool heal);

    int hp_ = 10000;
    int maxHp_ = 10000;
    int baseMaxHp_ = 10000;
    int maxHpOverride_ = 0;
    float invincibleSeconds_ = 0.0f;
    float feedbackSeconds_ = 0.0f;
    bool debugNoDamage_ = false;

    ShieldConfig shieldConfig_{};
    float shield_ = 0.0f;
    float shieldRegenWait_ = 0.0f;

    DamageRules rules_{};
    float damageTakenScale_ = 1.0f;
    float wound_ = 0.0f;
    float clock_ = 0.0f;
    // 共通の無敵時間が終わる時刻。
    float blockedUntil_ = -1.0f;
    // 最近当たった相手（id と時刻）と、最近1秒の被弾（時刻と量）。
    std::vector<std::pair<uint64_t, float>> recentSources_;
    std::vector<std::pair<float, uint32_t>> recentDamage_;

    bool guardReady_ = false;
    int revives_ = 0;
    float reviveHpRatio_ = 0.5f;
    bool revived_ = false;

    Records records_{};
};
