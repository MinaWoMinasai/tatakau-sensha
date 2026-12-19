#include "game/run/hero/traits/TraitBehavior.h"

// 固有の働きの一覧。SurvivorHeroes.h の TraitKind と同じ番号に置く。

namespace gameplay::trait {
namespace {
class NoTrait final : public TraitBehavior {
public:
    const survivor::TraitInfo& Info() const override
    {
        static const survivor::TraitInfo kInfo{"なし", {}, [](const survivor::TraitDefinition&) { return std::string(); }};
        return kInfo;
    }
    void AppendRecord(std::ostream&) const override {}
};
} // namespace

TraitList CreateAll()
{
    using survivor::TraitKind;
    TraitList all;
    all[static_cast<size_t>(TraitKind::None)] = std::make_unique<NoTrait>();
    all[static_cast<size_t>(TraitKind::KillRush)] = MakeKillRush();
    all[static_cast<size_t>(TraitKind::Cornered)] = MakeCornered();
    all[static_cast<size_t>(TraitKind::DroneGuard)] = MakeDroneGuard();
    all[static_cast<size_t>(TraitKind::DroneGather)] = MakeDroneGather();
    return all;
}

} // namespace gameplay::trait

namespace survivor {
const TraitInfo& GetTraitInfo(TraitKind kind)
{
    static const gameplay::trait::TraitList kAll = gameplay::trait::CreateAll();
    return kAll[static_cast<size_t>(kind)]->Info();
}
} // namespace survivor
