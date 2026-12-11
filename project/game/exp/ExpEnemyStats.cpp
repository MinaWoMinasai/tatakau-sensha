#include "game/exp/ExpEnemyStats.h"
#include "game/run/TankEnemyCatalog.h"
#include <algorithm>

namespace expenemy {
Balance Balance::Clamped() const
{
    Balance result;
    result.contactDamage = (std::max)(1u, contactDamage);
    result.shooterContactDamage = (std::max)(1u, shooterContactDamage);
    result.shooterBulletDamage = (std::max)(1u, shooterBulletDamage);
    result.shooterDetectionRadius = (std::max)(1.0f, shooterDetectionRadius);
    result.shooterTurnSpeed = (std::max)(0.1f, shooterTurnSpeed);
    result.shooterFireInterval = (std::max)(0.1f, shooterFireInterval);
    result.shooterBulletSpeed = (std::max)(0.01f, shooterBulletSpeed);
    return result;
}

AuthoredStats AuthoredStats::From(const tankcontent::Enemy& definition)
{
    AuthoredStats stats;
    stats.enabled = true;
    stats.contactDamage = static_cast<uint32_t>((std::clamp)(definition.contactDamage, 0, 999));
    stats.bulletDamage = static_cast<uint32_t>((std::clamp)(definition.bulletDamage, 1, 999));
    stats.moveSpeedScale = (std::clamp)(definition.moveSpeedScale, 0.1f, 3.0f);
    stats.fireIntervalScale = (std::clamp)(definition.fireIntervalScale, 0.3f, 4.0f);
    return stats;
}
} // namespace expenemy
