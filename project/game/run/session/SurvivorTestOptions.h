#pragma once
#include <cstdint>

namespace gameplay {
class SurvivorHero;

/// @brief 自動確認の環境変数（MYENGINE_SURVIVOR_*）で決まる、出撃のあいだ変わらない選び。
/// @note 自動確認の中身は SurvivorAutoTest を受け継いだクラスが持つ。ここは、遊ぶ側の部品も見る物だけ。
struct SurvivorTestOptions {
    enum class Mode {
        None,
        Sector, // 区画を最後まで遊ぶ
        Tour,   // 部屋の四隅を回る
        Perf    // 敵を約200体に保つ
    };
    Mode mode = Mode::None;
    /// @brief 速さの確認（MYENGINE_SURVIVOR_SPEED_TEST=1、auto なら20秒で書き出して終わる）。
    bool speedTest = false;
    bool speedTestAutoQuit = false;
    /// @brief 波を全部通す確認（MYENGINE_SURVIVOR_FULL_RUN=1）。
    bool fullRun = false;
    /// @brief ダメージを受ける自動確認（MYENGINE_SURVIVOR_MORTAL=1）。
    bool mortal = false;

    /// @brief ボットが、このフレームに Q を押したことにするか。機体の入力を読むと戻る。
    bool ultimatePress = false;
    /// @brief 描いたコマの数（fps を出す）。
    uint64_t drawnFrames = 0;

    /// @brief 自動で動かしているか。真なら、本物のキーボードとマウスは読まない。
    bool IsAutomatic() const
    {
        return mode != Mode::None;
    }

    /// @brief 環境変数を読む。タイトルの見本では呼ばない。
    void Read();
    /// @brief 始めから持つ副武器（MYENGINE_SURVIVOR_SUBS=0,0,0,1,1,5,5）とパーク（MYENGINE_SURVIVOR_PERKS=1,1,1,1,1、会心の照準から順）の段を入れる。
    void ApplyStartBuild(SurvivorHero& hero) const;
    /// @brief 湧き方の乱数の種。自動確認は決まった種（MYENGINE_SURVIVOR_SEED で替える）、遊ぶときは毎回変わる。
    uint32_t ChooseSeed() const;
};
} // namespace gameplay
