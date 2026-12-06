#pragma once
// Player.cppだけが読み込む。機体の制作画面へ渡す窓口を、Playerの入れ子クラスとして定義する。
// 入れ子クラスはPlayerの非公開メンバを使えるが、制作画面からは窓口のインターフェースしか見えない。
#include "Player.h"
#include "game/player/editor/PlayerClassEditorTarget.h"

/// @brief 機体設定の制作画面に渡す窓口。必要な操作だけを自機の非公開メンバへ中継する。
class Player::ClassEditorTarget final : public PlayerClassEditorTarget {
public:
    explicit ClassEditorTarget(Player& player) : player_(player) {}

    PlayerClassCatalog& GetClassCatalog() override
    {
        return player_.classCatalog_;
    }

    const std::string& GetCurrentClassId() const override
    {
        return player_.currentClassId_;
    }

    const std::vector<float>& GetWeaponGroupCooldowns() const override
    {
        return player_.weaponGroupCooldowns_;
    }

    const char* GetCurrentClassName() const override
    {
        return player_.GetCurrentClassName();
    }

    const PlayerClassConfig* GetClassConfig(const std::string& classId) const override
    {
        return player_.GetClassConfig(classId);
    }

    PlayerClassConfig* GetMutableClassConfig(const std::string& classId) override
    {
        return player_.GetMutableClassConfig(classId);
    }

    PlayerClassConfig CreateDefaultClassConfig(ClassType type) const override
    {
        return player_.CreateDefaultClassConfig(type);
    }

    bool LoadPlayerClassConfigs() override
    {
        return player_.LoadPlayerClassConfigs();
    }

    void SavePlayerClassConfigs() const override
    {
        player_.SavePlayerClassConfigs();
    }

    void EvolveById(const std::string& classId) override
    {
        player_.EvolveById(classId);
    }

    void InitializeBarrels() override
    {
        player_.InitializeBarrels();
    }

    void UpdateBarrelLayout() override
    {
        player_.UpdateBarrelLayout();
    }

private:
    Player& player_;
};
