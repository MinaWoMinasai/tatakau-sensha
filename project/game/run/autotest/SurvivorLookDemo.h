#pragma once
#include "game/run/autotest/SurvivorAutoTest.h"
#include <chrono>
#include <functional>
#include <vector>

namespace gameplay {
/// @brief 自動確認：見た目を測るための写真を、決まった並びの敵で順に撮る（MYENGINE_SURVIVOR_LOOKDEMO=1）。
/// 撮ったときの敵の画面の位置（1920×1080）を look_(名前).json に書く。最後に、160体を出した5秒間のコマ数を look_fps.json に書く。
class SurvivorLookDemo {
public:
    SurvivorLookDemo(SurvivorRunParts& run, SurvivorTestShots& shots);
    /// @brief 環境変数で選ばれているか。
    static bool IsRequested();
    /// @brief 撮っている間は真（ボットは動かさない）。
    bool Update();

private:
    /// @brief 並べる敵1体：図形の番号（四角・三角・五角）・自機からの位置・大きさ。
    struct Target {
        size_t shape;
        float x, y;
        float scale = 1.0f;
    };

    /// @brief 撮る場面1つ。
    struct Scene {
        /// @brief 写真の名前。空なら、場面の中で撮る。
        const char* name;
        /// @brief 自機の狙う点（自機から）と、動く向き。
        myEngine::Vector3 aim;
        myEngine::Vector2 move;
        /// @brief 前の場面から、これだけ待ってから並べる。
        float pause;
        std::function<void()> place;
        /// @brief 並べてからの秒を受け取り、撮ってよいなら真。
        std::function<bool(float wait)> ready;
    };

    void Place(const std::vector<Target>& targets, bool chase);
    void PlaceRow();
    void PlaceCrowd();
    void PlaceBrawl();
    void PressUltimate();
    void PlaceForBelt();
    void PlaceKillTargets(bool many);
    void PlaceMass();
    /// @brief 右の四角に当たった直後か。
    bool IsHit(float wait);
    /// @brief 並べて少し後に倒し、決まった秒ごとに撮る。撮り終えたら真。
    bool CaptureKill(float wait, const std::string& prefix);
    /// @brief 5秒間のコマ数を測って書く。書き終えたら真。
    bool MeasureMass(float wait);
    void Shoot(const std::string& name);

    SurvivorRunParts& run_;
    SurvivorTestShots& shots_;
    std::vector<Scene> scenes_;
    size_t scene_ = 0;
    bool placed_ = false;
    float at_ = 0.0f;
    float hitAt_ = 0.0f;
    float killAt_ = -1.0f;
    size_t killShot_ = 0;
    // 160体のコマ数を測り始めたときの、描いた回数・車体の向き・自機の位置・時刻。
    uint64_t massFrames_ = 0;
    float massHull_ = 0.0f;
    myEngine::Vector3 massSelf_{};
    std::chrono::steady_clock::time_point massClock_{};
};
} // namespace gameplay
