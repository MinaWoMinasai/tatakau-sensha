#pragma once

namespace gameplay {
/// @brief 設定や見た目の値の集まりを、読むだけの参照で配る入れ物。
/// 値どうしに守る関係が無い物だけに使う（あるなら、専用の関数を持つクラスにする）。
/// 書き換えるときは Edit() を通すので、どこが書き換えるかを Edit() で探せる。
template <class T> class EditableValues {
public:
    const T& Get() const
    {
        return values_;
    }

    const T* operator->() const
    {
        return &values_;
    }

    T& Edit()
    {
        return values_;
    }

private:
    T values_{};
};
} // namespace gameplay
