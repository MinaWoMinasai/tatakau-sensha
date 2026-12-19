#include "game/run/session/SurvivorTestOptions.h"
#include "game/run/session/SurvivorHero.h"
#include <Windows.h>
#include <functional>
#include <string>

namespace gameplay {

namespace {
/// @brief 自動確認の、決まった乱数の種。
constexpr uint32_t kDefaultSeed = 20261028u;

/// @brief 環境変数を読む。無ければ空。
std::wstring ReadVariable(const wchar_t* name)
{
    wchar_t value[64]{};
    const DWORD length = GetEnvironmentVariableW(name, value, 64);
    return length > 0 && length < 64 ? std::wstring(value) : std::wstring();
}

/// @brief 文字の中の数字を1つずつ取り出し、先頭から順に渡す。
void ForEachDigit(const std::wstring& text, const std::function<void(size_t, int)>& apply)
{
    size_t index = 0;
    for (const wchar_t c : text) {
        if (c >= L'0' && c <= L'9') {
            apply(index++, static_cast<int>(c - L'0'));
        }
    }
}
} // namespace

void SurvivorTestOptions::Read()
{
    const std::wstring name = ReadVariable(L"MYENGINE_SURVIVOR_AUTOTEST");
    mode = name == L"tour" ? Mode::Tour : name == L"perf" ? Mode::Perf : !name.empty() && name[0] == L'1' ? Mode::Sector : Mode::None;
    const std::wstring speed = ReadVariable(L"MYENGINE_SURVIVOR_SPEED_TEST");
    speedTest = !speed.empty();
    speedTestAutoQuit = speed == L"auto";
    const auto isOn = [](const std::wstring& value) {
        return !value.empty() && value[0] == L'1';
    };
    mortal = mode == Mode::Sector && isOn(ReadVariable(L"MYENGINE_SURVIVOR_MORTAL"));
    fullRun = mode == Mode::Sector && isOn(ReadVariable(L"MYENGINE_SURVIVOR_FULL_RUN"));
}

void SurvivorTestOptions::ApplyStartBuild(SurvivorHero& hero) const
{
    if (!IsAutomatic()) {
        return;
    }
    ForEachDigit(ReadVariable(L"MYENGINE_SURVIVOR_PERKS"), [&](size_t index, int tier) {
        hero.Build().SetPerkTier(hero.Build().FirstNewPerk() + index, tier);
    });
    ForEachDigit(ReadVariable(L"MYENGINE_SURVIVOR_SUBS"), [&](size_t index, int tier) {
        if (index < survivor::kSubWeaponCount) {
            hero.SetSubWeaponTier(index, tier);
        }
    });
}

uint32_t SurvivorTestOptions::ChooseSeed() const
{
    if (!IsAutomatic()) {
        return static_cast<uint32_t>(GetTickCount64());
    }
    const std::wstring seed = ReadVariable(L"MYENGINE_SURVIVOR_SEED");
    return seed.empty() ? kDefaultSeed : static_cast<uint32_t>(_wtoi(seed.c_str()));
}

} // namespace gameplay
