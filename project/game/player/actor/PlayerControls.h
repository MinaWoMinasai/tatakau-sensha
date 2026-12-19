#pragma once
#include "MathTypes.h"
#include "game/player/combat/PlayerWeapons.h"

namespace myEngine {
class Camera;
class Input;
} // namespace myEngine

/// @brief 自機の操作。キー・マウス・ゲームパッド、または自動操作から、動く向き・狙う向き・押しているボタンを読む。
class PlayerControls {
public:
    /// @brief 使う入力を決める。読む前に1回呼ぶ。
    void Initialize();

    /// @brief 自動操作の移動・ワールド座標の照準・射撃・ダッシュの入力を渡す。dash は1回だけ使う。
    /// @note 有効にすると部屋移動後の入力解放待ちを解除する。
    void SetDemoInput(bool enabled, const myEngine::Vector2& move, const myEngine::Vector3& aimWorld, bool shoot, bool dash);

    /// @brief 自動操作で、右クリック（形態の技）を押し続けているかを渡す。
    void SetDemoSpecialHold(bool held)
    {
        demo_.special = held;
    }

    /// @brief 自動で撃つ。有効なら、左クリックを押さなくても、向いている方へ主砲を撃ち続ける
    /// （撃つ間隔と熱はふつうのまま）。向きはふつうどおりで、右スティックを離している間は動いている方を向く。
    void SetAutoFire(bool enabled)
    {
        autoFire_ = enabled;
    }

    /// @brief 右クリックとShiftでのダッシュを、それぞれ許すか。
    void SetDashButtons(bool rightClick, bool shift)
    {
        rightClickDash_ = rightClick;
        shiftDash_ = shift;
    }

    /// @brief 傾いたカメラのとき、マウスの位置から床の上の照準を求める。
    void SetFloorAimEnabled(bool enabled)
    {
        floorAim_ = enabled;
    }
#if defined(USE_IMGUI) && !defined(NDEBUG)
    /// @brief 主攻撃を押し続ける開発用の設定。
    void SetDebugAutoFireEnabled(bool enabled)
    {
        debugAutoFire_ = enabled;
    }

    bool IsDebugAutoFireEnabled() const
    {
        return debugAutoFire_;
    }
#endif

    /// @brief マウスのボタンをいったん離すまで、攻撃とダッシュを止める（部屋を移ったとき）。
    void WaitForRelease()
    {
        waitingRelease_ = true;
    }

    bool IsWaitingForRelease() const
    {
        return waitingRelease_;
    }

    /// @brief ボタンが離れていれば、待つのをやめる。
    void UpdateRelease();

    /// @brief 動く向き。長さは傾きの大きさ（1を超えることもある）。
    myEngine::Vector3 ReadMove() const;
    /// @brief 狙う向き。決められなければ current を返す。
    /// @param move 今の動く向き（自動で撃つとき、右スティックの代わりに使う）。
    myEngine::Vector3 ReadAim(myEngine::Camera* camera, const myEngine::Vector3& position, const myEngine::Vector3& current,
                              const myEngine::Vector3& move) const;
    /// @brief ダッシュを押した瞬間か。rightClickTaken なら、右クリックは主砲のため撃ちに使う。
    bool ConsumeDash(bool rightClickTaken);
    PlayerWeapons::Trigger ReadTrigger() const;

private:
    /// @brief 自動操作の入力。
    struct Demo {
        bool enabled = false;
        myEngine::Vector2 move{};
        myEngine::Vector3 aim{};
        bool shoot = false;
        bool special = false;
        bool dash = false;
    };

    myEngine::Vector3 ReadStickAim(const myEngine::Vector3& current, const myEngine::Vector3& move) const;
    myEngine::Vector3 ReadFloorAim(myEngine::Camera* camera, const myEngine::Vector3& position, const myEngine::Vector3& current) const;
    myEngine::Vector3 ReadMouseAim(myEngine::Camera& camera, const myEngine::Vector3& position) const;
    bool IsMousePressed(int button) const;

    myEngine::Input* input_ = nullptr;
    Demo demo_{};
    bool autoFire_ = false;
    bool rightClickDash_ = true;
    bool shiftDash_ = false;
    bool floorAim_ = false;
    bool waitingRelease_ = false;
#if defined(USE_IMGUI) && !defined(NDEBUG)
    bool debugAutoFire_ = false;
#endif
};
