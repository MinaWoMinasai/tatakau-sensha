#pragma once
#include "Object3d.h"
#include <memory>
#include <vector>

namespace expenemy {
/// @brief 倒れた敵の描画用 Object3d の置き場。湧くたびに GPU の資源を作ると、まとめて倒して湧き直す場面で重いので使い回す。
/// @note フレームは同時に1つしか進まない（CPU は毎フレーム GPU の終わりを待つ）ので、次のフレームで使い回してよい。
class ObjectPool {
public:
    /// @brief 全部の敵で共有する置き場を返す。
    static ObjectPool& Shared();

    /// @brief 置き場を使い始める（EnemyManager が作られたとき）。
    void AddUser();
    /// @brief 置き場を使い終える。最後の利用者なら、置き場の Object3d を解放する。
    void RemoveUser();

    /// @brief 置き場から取り出す（材質は既定に戻す）。空なら新しく作る。
    std::unique_ptr<myEngine::Object3d> Take();
    /// @brief 置き場へ返す。利用者がいない・満杯のときは解放する。
    void Return(std::unique_ptr<myEngine::Object3d> object);

private:
    std::vector<std::unique_ptr<myEngine::Object3d>> objects_;
    int users_ = 0;
};
} // namespace expenemy
