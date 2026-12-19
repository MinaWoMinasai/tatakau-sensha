#include "game/run/hero/abilities/AbilityBehavior.h"

// 技の一覧。SurvivorHeroes.h の AbilityKind と同じ番号に置く。

namespace gameplay::ability {
namespace {
/// @brief 技が付いていないとき。強化の文は、主武器を武器のまま使うときの物（数値は SurvivorShop.h の PrimaryWeaponDamageScale など）。
class NoAbility final : public AbilityBehavior {
public:
    const survivor::AbilityInfo& Info() const override
    {
        static const survivor::AbilityInfo kInfo{
            .label = "なし",
            .slot = survivor::AbilitySlot::Primary,
            .icon = "main",
            .summary = "武器をそのまま撃つ",
            .tiers = {{"威力 ×1.15", "威力 ×1.15"},
                      {"威力 ×1.15", "威力 ×1.15"},
                      {"挙動が変わる：弾が当たった所で小さく爆発する", "弾が当たった所で小さく爆発する"}},
        };
        return kInfo;
    }
    void Update(HeroHost&, const survivor::AbilityDefinition&, int, float) override {}
    void AppendRecord(std::ostream&) const override {}
};
} // namespace

std::unique_ptr<AbilityBehavior> MakeNone()
{
    return std::make_unique<NoAbility>();
}

AbilityList CreateAll()
{
    using survivor::AbilityKind;
    AbilityList all;
    all[static_cast<size_t>(AbilityKind::None)] = MakeNone();
    all[static_cast<size_t>(AbilityKind::Barrage)] = MakeBarrage();
    all[static_cast<size_t>(AbilityKind::BurstGun)] = MakeBurstGun();
    all[static_cast<size_t>(AbilityKind::CrescentSlash)] = MakeCrescentSlash();
    all[static_cast<size_t>(AbilityKind::SpinSlash)] = MakeSpinSlash();
    all[static_cast<size_t>(AbilityKind::DroneSquad)] = MakeDroneSquad();
    all[static_cast<size_t>(AbilityKind::DroneSweep)] = MakeDroneSweep();
    return all;
}

} // namespace gameplay::ability

namespace survivor {
const AbilityInfo& GetAbilityInfo(AbilityKind kind)
{
    // 決まりは動きと同じファイルにあるので、一覧を1つ作って引く（決まりは変わらない）。
    static const gameplay::ability::AbilityList kAll = gameplay::ability::CreateAll();
    return kAll[static_cast<size_t>(kind)]->Info();
}
} // namespace survivor
