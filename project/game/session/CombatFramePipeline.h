#pragma once
#include "game/session/GameWorld.h"

namespace gameplay {
/// @brief CombatFramePipelineの処理を担当し、同じプレイの共有状態を借用する。
class CombatFramePipeline {
public:
    explicit CombatFramePipeline(GameWorld& world) : world_(world) {}

    /// @brief シーンの状態に応じて戦闘・演出・進行を更新する。戦闘の呼び出し順は実装内に記載する。
    void Update();

private:
    /// @brief 開発用のブルームの見比べ（B・V キー）を進める。画面を止めている間は true を返し、この回の更新をやめる。
    bool UpdateBloomComparison();

    /// @brief F12 でブルームを切り替えたことを、画面の下に短く出す。
    void UpdateBloomCaption();

    /// @brief 開発用の見本の画面と、戦闘を止めた見比べを進める。どちらかの間は true を返し、この回の更新をやめる。
    bool UpdateFrozenDeveloperView(float baseDeltaTime);

    /// @brief 演出の減速・止めている画面から、戦闘へ渡す時間を決める。
    void UpdateTimeScale(float baseDeltaTime);

    /// @brief 点滅・画面の切り替わりのぼかし・fps の表示の時計を進める。
    void UpdatePresentationTimers(float baseDeltaTime);

    /// @brief 開発用の画面を出し、F7〜F12 のキーを受ける。見本の画面の間は true を返し、この回の更新をやめる。
    bool UpdateDeveloperUi(float baseDeltaTime);

    /// @brief 開発用の傾けた視点を、元のカメラへ戻す。
    void RestoreStageTilt();

    /// @brief カメラを、奥行きの戦い・自機の追従・演出・開発用の傾きの順に決めて更新する。
    void UpdateCamera(float baseDeltaTime);

    /// @brief カメラを自機へなめらかに寄せ、場の端で止め、揺れを足す。
    void FollowPlayerWithCamera(float baseDeltaTime);

    /// @brief 開発用の傾けた視点を、追従カメラに重ねる。
    void ApplyStageTilt();

    /// @brief 背景と、飾りの3D物体を更新する。
    void UpdateBackground(float baseDeltaTime);

    /// @brief 戦闘の1回分を進める。場、自機と敵と弾、当たり判定、その結果の順。
    void UpdateBattle(float baseDeltaTime);

    /// @brief 自機・敵・弾を順に動かす。
    void UpdateBattleActors(float baseDeltaTime);

    /// @brief 当たり判定を行い、開発用の当たりの輪を出す。
    void UpdateBattleCollisions();

    /// @brief 戦闘を進めない間の、撃破と死亡の演出を進める。
    void UpdateOutsideBattle(float baseDeltaTime);

    /// @brief ボスの見た目・特殊攻撃の演出・ポストエフェクトを進める。
    void UpdateCombatPresentation(float baseDeltaTime, bool depthIntroLocked);

    /// @brief パーティクルと、撃破したときの画面の脈打ちを進める。
    void UpdateParticles(float baseDeltaTime);

    /// @brief 画面の明転・暗転と、操作の案内を進める。
    void UpdateFadeAndGuides();

    GameWorld& world_;
};
} // namespace gameplay
