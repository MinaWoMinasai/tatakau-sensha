#pragma once
#include "Player.h"

/// @brief 自機の装備・機体設定・成長と性能の再計算を担当する。
class PlayerProgression {
public:
    /// @brief 戦闘主体である自機を借用する。
    explicit PlayerProgression(Player& player) : player_(player) {}

    using PlayerClassConfig = ::PlayerClassConfig;
    using BodyShape = Player::BodyShape;
    using BalanceConfig = Player::BalanceConfig;

    /// @brief 性能調整設定を現在の状態へ適用する。
    void ApplyBalanceConfig(const BalanceConfig& config);


    /// @brief ラン補正をコピーして性能・装備へ反映する。補正の有効化・無効化に伴う状態も初期化する。
    void SetRunModifiers(const TankRunModifiers& modifiers);



    // 0: Twin, 1: MachineGun, 2: Overseer
    /// @brief ラン中の自機のHPを回復する。
    /// @note amountが正で生存中の場合、最大HPまで回復する。ラン補正無効なら何もしない。
    void HealRunPlayer(int amount);

    /// @brief ラン中の自機のHPを費用として消費する。
    /// @return 正のamountを支払ってHPが1以上残る場合true。ラン補正無効・死亡中・支払不可なら変更せずfalse。
    bool SpendRunHealth(int amount);








    /// @brief 部屋移動時に一時的な戦闘状態・ドローン・イベントをリセットし、指定ワールド座標へ移す。
    /// @note ラン補正有効かつ生存中に行う。HP・成長は保ち、スタミナを全回復して短い無敵時間を設定する。
    /// 通常入力はマウスボタンを解放するまで攻撃を待つ。生成済みの弾はここでは消去しない。
    void ResetRunRoomState(const myEngine::Vector3& position);

    /// @brief 経験値を加算してレベル・強化ポイントを更新する。通貨方式では獲得通貨として保留する。
    /// @param amount 獲得した経験値。呼び出し側では非負の値を渡す。
    /// @note 通常方式ではレベル上限で加算を止める。通貨方式の保留上限は1000000。
    void AddExp(int amount);




    /// @brief 強化レベルを返す。
    /// @param index 強化項目の添字（0～6）。範囲外なら0。
    int GetUpgradeLevel(int index) const;

    /// @brief 現在の機体の表示名を借用して返す。設定がなければ旧機体名またはUnknown。
    /// @note 設定の編集・再読込・機体切り替えをまたいで保持せず、必要なら文字列をコピーする。
    const char* GetCurrentClassName() const;

    /// @brief 通常方式の強化ポイントを1消費し、指定項目を1段階上げて性能と実行イベントを更新する。
    /// @param index 0: スタミナ回復、1: 最大HP、2: 接触ダメージ、3: 弾速、4: 弾の威力、5: 発射間隔、6: 移動速度。
    /// @return 強化した場合true。ラン補正有効・範囲外・ポイント不足・上限到達なら変更せずfalse。
    bool ApplyStatUpgrade(int index);

    /// @brief 通常方式の指定強化を1段階戻し、ポイントを1返却して性能を再計算する。
    /// @return 返却した場合true。ラン補正有効・添字の範囲外・未強化なら変更せずfalse。
    bool RefundStatUpgrade(int index);

    /// @brief 機体設定を再読込し、現在の機体の砲塔と配置に反映する。
    /// @return 現在の機体を保ったまま再読込できた場合true。
    /// @note HPと成長状態を初期化しない。
    /// 読み込み失敗や現在の機体IDが欠けている場合は既存設定を保持する。成功時は設定の借用ポインターを再取得する。
    bool ReloadPlayerClassConfigs(const std::string& path = "resources/configs/playerClasses.json");

    /// @brief レベルから解放ランク（1～4）を返す。5・10・15以上でそれぞれランク2・3・4になる。
    int GetRankFromLevel(int level) const;

    /// @brief 現在のレベルから、次のレベルアップに必要な経験値を計算する。
    int GetNextLevelExp() const;

    /// @brief 発射間隔の基準値を60FPS相当のフレーム数で返す。基礎値を使う。
    float GetRunBaseReloadFrames() const;



    /// @brief 旧機体種類をIDへ変換し、EvolveByIdへ渡す。
    void Evolve(ClassType newClass);

    /// @brief 指定IDの機体へ進化し、装備と外観を反映する。
    /// @note 設定がないかランで使用できない機体なら何もしない。ランク・進化経路の判定は呼び出し側で行う。
    void EvolveById(const std::string& classId);

    /// @brief 進化条件を満たす機体へ切り替え、履歴と確定イベントを更新する。成功ならtrue。
    bool TryConfirmEvolutionById(const std::string& classId);

    /// @brief 指定機体が次ランクの接続先で、使用条件と必要ランクを満たすか判定する。
    bool CanEvolveTo(const std::string& classId) const;

    /// @brief ランで使用できるドローン機体または射撃砲塔を持つ機体か判定する。ラン補正無効ならtrue。
    /// @note ランではSmasherを対象外とする。
    bool IsRunCompatibleClass(const PlayerClassConfig& config) const;

    /// @brief 進化画面で機体を表示対象にするか判定する。ラン補正無効、または現在の機体IDならtrue。
    bool IsEvolutionClassVisible(const std::string& classId) const;

    /// @brief 読み込んだ進化経路にfromからtoへの接続があるか判定する。
    bool HasEvolutionEdge(const std::string& from, const std::string& to) const;

    /// @brief 機体設定を一時Catalogへ読み、現在の機体IDを検証してから置き換える。
    /// @return 読み込みと現在の機体の検証に成功した場合true。
    /// @note 失敗時は現在の設定を保つ。実行中のHPや装備の再初期化は行わない。
    bool LoadPlayerClassConfigs(const std::string& path = "resources/configs/playerClasses.json");

    /// @brief 機体Catalogを指定パスのJSONへ保存する。保存の成否は戻り値で通知しない。
    void SavePlayerClassConfigs(const std::string& path = "resources/configs/playerClasses.json") const;

    /// @brief 指定した旧機体種類の既定設定を値で返す。
    PlayerClassConfig CreateDefaultClassConfig(ClassType type) const;

    /// @brief 機体種類からCatalogの設定を借用する。見つからなければnullptr。
    /// @note 読み込み成功・既定値へのリセット・対象の削除後は再取得する。
    const PlayerClassConfig* GetClassConfig(ClassType type) const;

    /// @brief 機体IDからCatalogの設定を借用する。見つからなければnullptr。
    /// @note 読み込み成功・既定値へのリセット・対象の削除後は再取得する。
    const PlayerClassConfig* GetClassConfig(const std::string& classId) const;

    /// @brief 現在使用する機体設定を借用する。ランの進化設定・初期装備を優先し、なければCatalogを参照する。
    /// @note 設定切り替えや再読込後は再取得する。Catalogに現在IDがなければnullptrになり得る。
    const PlayerClassConfig* GetCurrentClassConfig() const;

    /// @brief 指定IDのCatalog設定を編集用に借用する。見つからなければnullptr。寿命はGetClassConfigと同じ。
    PlayerClassConfig* GetMutableClassConfig(const std::string& classId);

    /// @brief 基礎性能に、強化・ランの補正を掛けて性能を再計算する。
    /// @param healToFull HPを新しい最大値まで回復するか。
    /// @note falseでも再計算前が満タンなら新しい最大HPにする。それ以外は新しい上限内に保つ。
    void RecalculateStatsFromBase(bool healToFull);

private:
    Player& player_;
};
