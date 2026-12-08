#include "game/render/neon/NeonGridRenderer.h"
#include "game/run/hero/HeroAbilityCore.h"
#include "game/session/GameWorld.h"
#include "game/session/GameplaySystems.h"

// 副武器（計画書 p7 の E4、p8 の F3）：レベルアップの3択で手に入り、勝手に動く武器。段は Lv1〜5 で、Lv5 で覚醒する。
// 1種ずつの動きと見た目は subweapons/ の1ファイルずつ（計画書 p15 の S1）。ここは一覧を回すだけ。

namespace gameplay {

void HeroAbilityCore::ResetSubWeapons()
{
    for (auto& weapon : subWeapons_) {
        weapon->Reset();
    }
}

void HeroAbilityCore::UpdateSubWeapons(float dt)
{
    if (dt <= 0.0f) {
        return;
    }
    for (size_t i = 0; i < subWeapons_.size(); ++i) {
        subWeapons_[i]->Update(*this, subWeaponTiers_[i], dt);
    }
}

uint32_t HeroAbilityCore::NextSubRandom()
{
    burstRandom_ ^= burstRandom_ << 13;
    burstRandom_ ^= burstRandom_ >> 17;
    burstRandom_ ^= burstRandom_ << 5;
    return burstRandom_;
}

void HeroAbilityCore::AppendSubWeaponRecords(std::ostream& out) const
{
    for (const auto& weapon : subWeapons_) {
        weapon->AppendRecord(out);
    }
}

void HeroAbilityCore::QueueSubWeapons(myEngine::NeonGridRenderer& renderer, const myEngine::Vector3& cameraForward) const
{
    const auto& look = heroWorld_.presentation.runNeonLook_;
    const subweapon::SubWeaponDraw draw{renderer, look, look.tubeEffects, cameraForward, heroWorld_.resources.player_->GetWorldPosition()};
    // 反応装甲（計画書 p8 の F4）：構えている間は自機のまわりに水色の六角、防いだ瞬間は白く広がる。
    if (heroWorld_.resources.player_->IsSurvivorGuardReady()) {
        draw.Circle(draw.self, 1.35f, 0.07f, {0.6f, 1.8f, 2.4f, 0.75f}, orbitAngle_ * 0.5f, 6);
    }
    if (guardFlash_ > 0.0f) {
        const float t = 1.0f - guardFlash_ / 0.35f;
        draw.Circle(draw.self, 1.35f + 1.2f * t, 0.12f, {2.4f, 2.4f, 2.4f, 0.9f * (1.0f - t)}, 0.0f, 6);
    }
    for (size_t i = 0; i < subWeapons_.size(); ++i) {
        subWeapons_[i]->Draw(*this, subWeaponTiers_[i], draw);
    }
}

} // namespace gameplay
