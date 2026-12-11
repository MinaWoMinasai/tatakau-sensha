#pragma once
#include "MathTypes.h"
#include <optional>

class Stage;

namespace boss {
/// @brief ボスの体の幅で、地形を避けて進む道をさがす。
class Navigator {
public:
    /// @brief 調べる地形を借用する。使う間は有効に保つ。
    void SetStage(const Stage* stage)
    {
        stage_ = stage;
    }

    /// @brief from から to まで、体の幅でまっすぐ進めるか。
    bool HasClearRoute(const myEngine::Vector3& from, const myEngine::Vector3& to) const;
    /// @brief from から to が見えるか。ほぼ同じ位置なら false。
    bool CanSee(const myEngine::Vector3& from, const myEngine::Vector3& to) const;
    /// @brief 遮られているとき、回り道の次の一歩の向きを返す。まっすぐ進めるか、道がなければ nullopt。
    std::optional<myEngine::Vector3> FindPathDirection(const myEngine::Vector3& from, const myEngine::Vector3& to) const;

private:
    /// @brief マップのマス。x は右向き、y は下向き。
    struct Cell {
        int x = 0;
        int y = 0;
    };

    /// @brief start から goal への道の、最初のマスを返す。
    std::optional<Cell> FindFirstStep(const Cell& start, const Cell& goal) const;
    /// @brief 体の幅だけ周りも空いているマスか。
    bool IsPassable(int x, int y) const;
    bool IsOpen(int x, int y) const;
    /// @brief base に最も近い、通れるマスを返す。近くになければ base。
    Cell FindNearestPassable(const Cell& base) const;

    static std::optional<Cell> ToCell(const myEngine::Vector3& position);
    static myEngine::Vector3 ToWorld(const Cell& cell);

    const Stage* stage_ = nullptr;
};
} // namespace boss
