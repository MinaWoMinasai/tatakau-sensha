#pragma once
#include "Player.h"

/// @brief 自機の射撃とダッシュを担当する。
class PlayerWeapons {
public:
    using SpecialEventKind = Player::SpecialEventKind;

    /// @brief 戦闘主体である自機を借用する。
    explicit PlayerWeapons(Player& player) : player_(player) {}

    /// @brief チャージ演出用に先頭砲塔の銃口のワールド座標を返す。設定がなければ照準方向の既定位置。
    myEngine::Vector3 GetRailChargeMuzzle() const;

    /// @brief 誘導に使う対象のワールド座標を、先頭48件までコピーする。
    void SetRunHomingTargets(const std::vector<myEngine::Vector3>& targets);

    /// @brief 入力・装備・発射待ち時間に従って主攻撃を処理し、反動と実行イベントを更新する。
    /// @param deltaTime この処理で進める経過時間（秒）。
    /// @note 初期化後に有効な弾管理先を渡す。内部でAddが拒否した場合も、攻撃の集計は登録弾数を保証しない。
    void Attack(BulletManager* bulletManager, float deltaTime);

    /// @brief ためた秒数 charge のレール弾を、今の機体の砲身から撃つ。power はため撃ちの威力の強さ。
    void FireRailShot(BulletManager* bullets, float charge, float power);
    /// @brief 機体の技の弾を1発撃つ（ロケット・弾幕）。熱は使わない。
    void FireSurvivorShot(BulletManager* bullets, const Player::SurvivorShot& shot);

    /// @brief EMPの妨害を初期状態へ戻す。
    void ResetAdditionalAbilities();

    /// @brief 発射条件へ現在の射撃強化・反射・耐久度・貫通などを反映する。
    /// @note ラン補正無効でも弾数を1、分裂数を0に設定する。自機の扇状配置は砲身で表す。
    void ApplyRunProjectileRules(AttackParam& param) const;

    /// @brief ランの加速効果と突撃系統のダッシュ後の補正を含む、発射間隔に掛ける倍率を返す。
    float GetRunFireIntervalScale() const;

    /// @brief 登録した対象位置と誘導能力に従って、往路の自機弾の向きを更新する。弾の移動は行わない。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void UpdateRunProjectiles(BulletManager* bulletManager, float deltaTime);

    /// @brief 主砲を撃ち、次に撃てるまでの時間と反動を付ける。待ち時間が残っているか、自機の弾が多すぎるなら撃たずに偽。
    /// @note 有効な弾管理先が必要。
    bool FireMainGun(BulletManager* bulletManager);

    /// @brief 待ち時間・スタミナ・移動方向の条件を満たせばダッシュを開始し、trueを返す。
    bool TryStartDash();

private:
    Player& player_;
};
