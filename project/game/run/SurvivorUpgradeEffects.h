#pragma once
#include "game/run/SurvivorHeroSkills.h"
#include "game/run/SurvivorShop.h"
#include <algorithm>
#include <array>
#include <string>

// 強化の画面（計画書 p9 の L1）の札に出す、1行の効果。変わる所だけを短く、数字は「前 → 後」で書く。
// 副武器の文は設定の subWeapons にある（SurvivorSubWeaponConfig.h の SubWeaponEffect。計画書 p15 の S2）。
// パークの文は、効き目から作る（SurvivorPerks.h の PerkChangeText。S3）。
// 詳しい説明は SurvivorShop.h・SurvivorHeroSkills.h の文（持ち物の古い画面とショップが使う）。

namespace survivor {

/// @brief 機体専用スキル（tier は今の段）。
inline const char* HeroSkillEffect(HeroSkill skill, int tier)
{
    static constexpr std::array<std::array<const char*, kHeroSkillMaxTier>, kHeroSkillCount> kTexts{{
        {"止まるか、ゆっくり歩いている間\n主武器の威力 +20%", "止まっている間の威力 +20% → +35%",
         "止まっている間の威力 +35% → +50%\n弾のばらけが半分になる"},
        {"拡散連射の弾 5 → 6発", "拡散連射の弾 6 → 7発", "拡散連射の弾 7 → 8発"},
        {"敵を倒すたび2.5秒、連射が5%速くなる\n倒し続けると4回まで重なる（最大 +20%）",
         "重ねられる回数 4 → 7回\n連射の速さ 最大 +20% → +35%", "重ねられる回数 7 → 10回\n連射の速さ 最大 +35% → +50%"},
    }};
    return kTexts[static_cast<size_t>(skill)][static_cast<size_t>((std::clamp)(tier, 0, kHeroSkillMaxTier - 1))];
}

/// @brief 技の強化（対象 target、tier は今の段）。
inline std::string UpgradeEffect(const HeroDefinition& hero, int target, int tier)
{
    return NextTierText(hero, target, tier).brief;
}

} // namespace survivor
