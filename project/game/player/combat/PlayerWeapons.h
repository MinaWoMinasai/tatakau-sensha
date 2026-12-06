#pragma once
#include "Player.h"

/// @brief 自機の射撃・特殊攻撃とドローンへの指示を担当する。
class PlayerWeapons {
public:
    using SpecialEventKind = Player::SpecialEventKind;

    /// @brief 戦闘主体である自機を借用する。
    explicit PlayerWeapons(Player& player) : player_(player) {}

    using PlayerClassConfig = ::PlayerClassConfig;
    using MineDropEvent = Player::MineDropEvent;
    using MeleeSlashEvent = Player::MeleeSlashEvent;
    using LaserShotEvent = Player::LaserShotEvent;



    /// @brief チャージ演出用に先頭砲塔の銃口のワールド座標を返す。設定がなければ照準方向の既定位置。
    myEngine::Vector3 GetRailChargeMuzzle() const;


    /// @brief 誘導・ドローン照準に使う対象のワールド座標を、先頭48件までコピーする。
    void SetRunHomingTargets(const std::vector<myEngine::Vector3>& targets);

    /// @brief 入力・装備・発射待ち時間に従って主攻撃を処理し、反動と実行イベントを更新する。
    /// @param deltaTime この処理で進める経過時間（秒）。
    /// @note 初期化後に有効な弾管理先を渡す。内部でAddが拒否した場合も、攻撃の集計は登録弾数を保証しない。
    void Attack(BulletManager* bulletManager, float deltaTime);

    /// @brief ドローン数と待ち時間の条件を満たせば、ドローンを1機生成して弾管理先を設定する。
    /// @note この関数自体は弾を発射しない。ドローンの射撃は各ドローンの更新で行う。
    void DroneShoot(BulletManager* bulletManager);

    /// @brief Smasherの押下中の突進力を蓄積し、入力を離したときに突進速度を設定する。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void Smash(float deltaTime);


    /// @brief ためた秒数 charge のレール弾を、今の機体の砲身から撃つ。power はため撃ちの威力の強さ。
    void FireRailShot(BulletManager* bullets, float charge, float power);
    /// @brief 排熱砲の弾を1発撃つ。威力は 主砲1発 × heat × damagePerHeat。熱が多いほど太く、多くの敵を貫く。
    void FireHeatVent(BulletManager* bullets, float heat, float damagePerHeat);
    /// @brief 機体の技の弾を1発撃つ（ロケット・弾幕）。熱は使わない。
    void FireSurvivorShot(BulletManager* bullets, const Player::SurvivorShot& shot);


    /// @brief EMP・ドローン任務待ち時間・ロック・回転斬撃・ダッシュ斬撃・壁衝突候補を初期状態へ戻す。
    void ResetAdditionalAbilities();



    /// @brief 現在の機体・ラン補正・EMPなどから、ドローンの射撃性能・発射間隔・追従設定を更新する。
    void ConfigureRunDrone(PlayerDrone& drone) const;

    /// @brief 発射条件へ現在の射撃強化・反射・耐久度・貫通などを反映する。
    /// @param applyFan 互換用の未使用引数。
    /// @note ラン補正無効でも弾数を1、分裂数を0に設定する。自機の扇状配置は砲身で表す。
    void ApplyRunProjectileRules(AttackParam& param, bool applyFan = true) const;

    /// @brief ランの加速効果と突撃系統のダッシュ後の補正を含む、発射間隔に掛ける倍率を返す。
    float GetRunFireIntervalScale() const;

    /// @brief 登録した対象位置と誘導能力に従って、往路の自機弾の向きを更新する。弾の移動は行わない。
    /// @param deltaTime この処理で進める経過時間（秒）。
    void UpdateRunProjectiles(BulletManager* bulletManager, float deltaTime);

    /// @brief 機体設定に従って弾・レーザー・地雷・近接攻撃を生成または予約し、発射待ち時間を更新する。
    /// @param baseReload 基準の発射間隔（秒）。
    /// @param recoilDir 発射後の反動方向の出力先。
    /// @param recoilPower 発射後の反動の大きさの出力先。ドローン方式では0にする。
    /// @return 攻撃処理を進めた場合true。待ち時間・上限などで処理しない場合false。
    /// @note 有効な弾管理先が必要。trueでも、ドローン上限やAddの拒否などにより生成弾数が増えるとは限らない。
    bool FireConfiguredClass(const PlayerClassConfig& config, BulletManager* bulletManager, float baseReload, myEngine::Vector3& recoilDir,
                             float& recoilPower);

    /// @brief 機体設定と再使用待ち時間から特殊行動を選んで開始する。開始した場合true。
    bool TryActivateSpecialAction();

    /// @brief スタミナと移動方向の条件を満たせばダッシュを開始し、trueを返す。
    /// @note ジャスト回避の成立は後の衝突通知で判定する。この関数は回避成功を保証しない。
    bool ActivatePerfectDodge(const PlayerClassConfig& config);

    /// @brief 使用可能な近接装備とスタミナがあれば、剣カウンターの受付時間を設定してtrueを返す。
    bool ActivateSaberCounter(const PlayerClassConfig& config);

    /// @brief 最初の使用可能な近接装備で反撃を予約し、受付時間の解除・無敵時間・スロー要求を設定する。
    void TriggerSaberCounter(const PlayerClassConfig& config);

private:
    Player& player_;
};
