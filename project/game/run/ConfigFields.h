#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// 設定ファイル（json）の項目の表を、読む・書くの両方に使うための道具（計画書 p17）。
// 項目の表は、値1つを1行で書いた関数。ConfigReader を渡すと読み、ConfigWriter を渡すと書く。
//
//   void HealthFields(auto& v, auto& health)
//   {
//       v("maxHitRatio", health.maxHitRatio, 0.01f, 1.0f); // 名前・値・下限・上限
//   }
//
// 値を足すときは、構造体の宣言と、表の1行だけを書く。読むときは、無い項目と型の違う項目を今の値のままにし、範囲の外を端に寄せる。
// 書くときは、小数を4桁に丸め、表に無い項目（comment など）はそのまま残す。
namespace survivor {

/// @brief 項目の表に従って、json から読む。
class ConfigReader {
public:
    explicit ConfigReader(const nlohmann::json& object) : object_(object) {}

    /// @brief 値を1つ読む（数・真偽・文字）。
    template <class T> void operator()(const char* key, T& value) const
    {
        if (const nlohmann::json* item = Find(key)) {
            Read(*item, value);
        }
    }
    /// @brief 下限（と上限）のある数を読む。
    template <class T>
    void operator()(const char* key, T& value, std::type_identity_t<T> low, std::type_identity_t<T> high = (std::numeric_limits<T>::max)()) const
    {
        (*this)(key, value);
        value = (std::clamp)(value, low, high);
    }
    /// @brief いつもの値（usual）なら書かない項目。
    template <class T, class... Range> void Optional(const char* key, T& value, const std::type_identity_t<T>&, Range... range) const
    {
        (*this)(key, value, range...);
    }
    /// @brief 名前で書く種類。
    template <class T, class ToKey, class FromKey> void Enum(const char* key, T& value, ToKey&&, FromKey&& fromKey) const
    {
        std::string name;
        (*this)(key, name);
        if (!name.empty()) {
            value = fromKey(name);
        }
    }
    /// @brief 中かっこで囲んだまとまり。
    template <class Fields> void Section(const char* key, Fields&& fields) const
    {
        const nlohmann::json* item = Find(key);
        if (item && item->is_object()) {
            ConfigReader section(*item);
            fields(section);
        }
    }
    /// @brief used のときだけ書くまとまり（前から書いてあれば、いつも書く）。
    template <class Fields> void OptionalSection(const char* key, bool, Fields&& fields) const
    {
        Section(key, fields);
    }
    /// @brief used のときだけ書く項目。読むのはいつも。
    template <class Fields> void When(bool, Fields&& fields) const
    {
        fields(*this);
    }
    /// @brief 数か文字の並び。空なら今の値のまま。
    template <class T> void Values(const char* key, std::vector<T>& values) const
    {
        std::vector<T> read;
        for (const nlohmann::json& item : Array(key)) {
            T value{};
            if (Read(item, value)) {
                read.push_back(std::move(value));
            }
        }
        if (!read.empty()) {
            values = std::move(read);
        }
    }
    /// @brief 長さの決まった数の並び。書いてある分だけ読む。
    template <class T, size_t Size> void Values(const char* key, std::array<T, Size>& values, std::type_identity_t<T> low) const
    {
        const nlohmann::json& items = Array(key);
        for (size_t i = 0; i < Size && i < items.size(); ++i) {
            Read(items[i], values[i]);
            values[i] = (std::max)(low, values[i]);
        }
    }
    /// @brief 1行にまとめて書く数の組（[秒, 数] など）。fields は cell(値) か cell(値, 下限) を並べる。
    template <class T, class Fields> void Row(const char* key, T& row, Fields&& fields) const
    {
        ReadRow(Array(key), row, fields);
    }
    /// @brief 数の組の並び。空なら今の値のまま。
    template <class T, class Fields> void Rows(const char* key, std::vector<T>& rows, Fields&& fields) const
    {
        std::vector<T> read;
        for (const nlohmann::json& item : Array(key)) {
            T row{};
            if (ReadRow(item, row, fields)) {
                read.push_back(std::move(row));
            }
        }
        if (!read.empty()) {
            rows = std::move(read);
        }
    }
    /// @brief まとまりの並び。書いてあれば、前の中身と入れ替える（空にもできる）。
    template <class T, class Fields> void List(const char* key, std::vector<T>& list, Fields&& fields) const
    {
        const nlohmann::json* items = Find(key);
        if (!items || !items->is_array()) {
            return;
        }
        list.clear();
        for (const nlohmann::json& item : *items) {
            if (item.is_object()) {
                ConfigReader reader(item);
                fields(reader, list.emplace_back());
            }
        }
    }
    /// @brief 長さの決まったまとまりの並び（段の表など）。書いてある分だけ読む。
    template <class T, size_t Size, class Fields> void List(const char* key, std::array<T, Size>& list, Fields&& fields) const
    {
        const nlohmann::json& items = Array(key);
        for (size_t i = 0; i < Size && i < items.size(); ++i) {
            if (items[i].is_object()) {
                ConfigReader reader(items[i]);
                fields(reader, list[i]);
            }
        }
    }
    /// @brief 名前の付いたまとまりの集まり。読むときは、書いてある物だけを上書き・追加する。
    template <class T, class Fields> void Map(const char* key, std::map<std::string, T>& map, Fields&& fields) const
    {
        const nlohmann::json* items = Find(key);
        if (!items || !items->is_object()) {
            return;
        }
        for (const auto& [name, item] : items->items()) {
            if (item.is_object()) {
                ConfigReader reader(item);
                fields(reader, map[name]);
            }
        }
    }
    /// @brief このまとまりの中の、key を名前に持つ物（武器・機体など）。知らない名前の物は、canAdd(読む物) が真なら足す。
    template <class List, class CanAdd, class Fields> void Keyed(List& list, CanAdd&& canAdd, Fields&& fields) const
    {
        for (const auto& [name, item] : object_.items()) {
            if (!item.is_object()) {
                continue;
            }
            const ConfigReader reader(item);
            auto found = std::find_if(list.begin(), list.end(), [&name](const auto& entry) { return entry.key == name; });
            if (found == list.end()) {
                if constexpr (requires { list.emplace_back(); }) {
                    if (!canAdd(reader)) {
                        continue;
                    }
                    list.emplace_back().key = name;
                    found = std::prev(list.end());
                } else {
                    continue;
                }
            }
            fields(reader, *found);
        }
    }
    bool Has(const char* key) const
    {
        return Find(key) != nullptr;
    }

private:
    const nlohmann::json* Find(const char* key) const
    {
        const auto found = object_.find(key);
        return found == object_.end() ? nullptr : &*found;
    }
    const nlohmann::json& Array(const char* key) const
    {
        static const nlohmann::json kEmpty = nlohmann::json::array();
        const nlohmann::json* item = Find(key);
        return item && item->is_array() ? *item : kEmpty;
    }
    template <class T> static bool Read(const nlohmann::json& item, T& value)
    {
        const bool matches = std::is_same_v<T, bool> ? item.is_boolean() : std::is_same_v<T, std::string> ? item.is_string() : item.is_number();
        if (matches) {
            value = item.get<T>();
        }
        return matches;
    }
    /// @brief 数の組を読む。数の個数が違うか、数でない物が混ざっていれば読まない。
    template <class T, class Fields> static bool ReadRow(const nlohmann::json& item, T& row, Fields& fields)
    {
        size_t count = 0;
        fields(row, [&count](auto&, auto...) { ++count; });
        if (!item.is_array() || item.size() != count || !std::all_of(item.begin(), item.end(), [](const auto& cell) { return cell.is_number(); })) {
            return false;
        }
        size_t index = 0;
        fields(row, [&](auto& value, auto... low) {
            Read(item[index++], value);
            ((value = (std::max)(low, value)), ...);
        });
        return true;
    }

    const nlohmann::json& object_;
};

/// @brief 項目の表に従って、json へ書く。前からある、表に無い項目は残す。
class ConfigWriter {
public:
    explicit ConfigWriter(nlohmann::json& object) : object_(object) {}

    template <class T, class... Range> void operator()(const char* key, const T& value, Range...) const
    {
        object_[key] = Json(value);
    }
    template <class T, class... Range> void Optional(const char* key, const T& value, const std::type_identity_t<T>& usual, Range...) const
    {
        // 前からある項目は、いつもの値に戻したときも書く（古い値が残ると、次に読んだときに戻ってしまう）。
        if (value != usual || object_.contains(key)) {
            (*this)(key, value);
        }
    }
    template <class T, class ToKey, class FromKey> void Enum(const char* key, const T& value, ToKey&& toKey, FromKey&&) const
    {
        object_[key] = toKey(value);
    }
    template <class Fields> void Section(const char* key, Fields&& fields) const
    {
        nlohmann::json& item = object_[key];
        if (!item.is_object()) {
            item = nlohmann::json::object();
        }
        ConfigWriter section(item);
        fields(section);
    }
    template <class Fields> void OptionalSection(const char* key, bool used, Fields&& fields) const
    {
        if (used || object_.contains(key)) {
            Section(key, fields);
        }
    }
    template <class Fields> void When(bool used, Fields&& fields) const
    {
        if (used) {
            fields(*this);
        }
    }
    template <class Values_, class... Range> void Values(const char* key, const Values_& values, Range...) const
    {
        nlohmann::json items = nlohmann::json::array();
        for (const auto& value : values) {
            items.push_back(Json(value));
        }
        object_[key] = std::move(items);
    }
    template <class T, class Fields> void Row(const char* key, const T& row, Fields&& fields) const
    {
        object_[key] = RowJson(row, fields);
    }
    template <class T, class Fields> void Rows(const char* key, const std::vector<T>& rows, Fields&& fields) const
    {
        nlohmann::json items = nlohmann::json::array();
        for (const T& row : rows) {
            items.push_back(RowJson(row, fields));
        }
        object_[key] = std::move(items);
    }
    template <class List_, class Fields> void List(const char* key, const List_& list, Fields&& fields) const
    {
        nlohmann::json items = nlohmann::json::array();
        for (const auto& entry : list) {
            items.push_back(nlohmann::json::object());
            ConfigWriter writer(items.back());
            fields(writer, entry);
        }
        object_[key] = std::move(items);
    }
    template <class T, class Fields> void Map(const char* key, const std::map<std::string, T>& map, Fields&& fields) const
    {
        nlohmann::json items = nlohmann::json::object();
        for (const auto& [name, entry] : map) {
            items[name] = nlohmann::json::object();
            ConfigWriter writer(items[name]);
            fields(writer, entry);
        }
        object_[key] = std::move(items);
    }
    template <class List, class CanAdd, class Fields> void Keyed(const List& list, CanAdd&&, Fields&& fields) const
    {
        for (const auto& entry : list) {
            Section(std::string(entry.key).c_str(), [&](auto& writer) { fields(writer, entry); });
        }
    }
private:
    template <class T> static nlohmann::json Json(const T& value)
    {
        if constexpr (std::is_floating_point_v<T>) {
            return std::round(static_cast<double>(value) * 10000.0) / 10000.0;
        } else {
            return value;
        }
    }
    template <class T, class Fields> static nlohmann::json RowJson(const T& row, Fields& fields)
    {
        nlohmann::json cells = nlohmann::json::array();
        fields(row, [&cells](const auto& value, auto...) { cells.push_back(Json(value)); });
        return cells;
    }

    nlohmann::json& object_;
};
} // namespace survivor
