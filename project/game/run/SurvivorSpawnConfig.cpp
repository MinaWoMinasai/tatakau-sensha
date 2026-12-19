#include "game/run/SurvivorSpawnConfig.h"
#include "game/run/ConfigFields.h"
#include <fstream>

// survivor_endless.json の項目の表（計画書 p17）。1行が値1つで、読む・範囲に収める・書くを兼ねる（使い方は ConfigFields.h）。
namespace survivor {
namespace {

void TimedFields(auto& v, auto& timed)
{
    v("from", timed.from);
    v("interval", timed.interval, 0.5f);
}

void ColorFields(auto& v, auto& color, const char* red = "red", const char* green = "green", const char* blue = "blue")
{
    v(red, color[0]);
    v(green, color[1]);
    v(blue, color[2]);
}

// ---- 湧き ----

void SpawnRingFields(auto& v, auto& config)
{
    v("minDistance", config.ringMinDistance);
    v("maxDistance", config.ringMaxDistance);
    v("maxPerSecond", config.maxSpawnsPerSecond);
    v("screenEdge", config.ringScreenEdge);
    v.Optional("forward", config.spawnForward, 0.0f, 0.0f);
    v.Optional("side", config.spawnSide, 0.0f, 0.0f);
    v.Optional("back", config.spawnBack, 0.0f, 0.0f);
}

void SeparationFields(auto& v, auto& separation)
{
    v("radiusScale", separation.radiusScale, 0.1f, 5.0f);
    v("strength", separation.strength, 0.0f, 1.0f);
    v("maxPush", separation.maxPush, 0.0f, 2.0f);
}

void ShardFields(auto& v, auto& shards)
{
    v("pickupDelay", shards.pickupDelay, 0.0f, 2.0f);
    v("mergeRadius", shards.mergeRadius, 0.0f, 4.0f);
    v("mergeInterval", shards.mergeInterval, 0.02f, 1.0f);
    v("gatherRadius", shards.gatherRadius, 0.0f, 10.0f);
    v("gatherSpeed", shards.gatherSpeed, 0.0f, 10.0f);
    v("tierGreen", shards.tierShards[0], 1, 10000);
    v("tierBlue", shards.tierShards[1], 1, 10000);
    v("tierPurple", shards.tierShards[2], 1, 10000);
    v("tierGold", shards.tierShards[3], 1, 10000);
    v("tierRainbow", shards.tierShards[4], 1, 10000);
    v("tierBonus", shards.tierBonus, 0.0f, 1.0f);
    v("steer", shards.steer, 1.0f, 60.0f);
    v("hexagon", shards.hexagon);
    v("size", shards.size, 0.3f, 3.0f);
    v("bob", shards.bob, 0.0f, 0.5f);
    v("bobSpeed", shards.bobSpeed, 0.0f, 20.0f);
    v("pulse", shards.pulse, 0.0f, 0.5f);
    v("rainbowSpeed", shards.rainbowSpeed, -5.0f, 5.0f);
}

void TitleDemoFields(auto& v, auto& demo)
{
    v("from", demo.from);
    v("to", demo.to);
    v("interval", demo.interval, 0.05f);
    v("count", demo.count);
    v("maxAlive", demo.maxAlive);
    v("ultimateCharge", demo.ultimateCharge, 1.0f);
}

void GrowthFields(auto& v, auto& growth)
{
    v("enabled", growth.enabled);
    v.Rows("points", growth.points, [](auto& point, auto&& cell) {
        cell(point.at);
        cell(point.interval, 0.05f);
        cell(point.count, 0.0f);
        cell(point.maxAlive, 0.0f);
    });
    v("hpPerMinute", growth.hpPerMinute, 0.5f, 3.0f);
    v("speedPerMinute", growth.speedPerMinute, 0.0f, 1.0f);
    v("speedMax", growth.speedMax, 1.0f, 3.0f);
}

void ShapeFields(auto& v, auto& config)
{
    const auto pair = [](auto& row, auto&& cell) {
        cell(row.first);
        cell(row.second);
    };
    auto& chase = config.shapeChase;
    v.OptionalSection("chase", chase[0].second > 0.0f || chase[1].second > 0.0f || chase[2].second > 0.0f, [&](auto& shape) {
        shape.Row("square", chase[0], pair);
        shape.Row("triangle", chase[1], pair);
        shape.Row("pentagon", chase[2], pair);
    });
    v.Rows("targetAlive", config.shapeTargetAlive, pair);
    v("overtimePerMinute", config.shapeOvertimePerMinute);
    v.OptionalSection("growth", config.growth.enabled, [&](auto& growth) { GrowthFields(growth, config.growth); });
    v.List("weights", config.shapeWeights, [](auto& item, auto& entry) {
        item("from", entry.from);
        item("square", entry.weights[0]);
        item("triangle", entry.weights[1]);
        item("pentagon", entry.weights[2]);
    });
}

void SwarmFields(auto& v, auto& config)
{
    TimedFields(v, config.swarm);
    v("count", config.swarmCount);
    v("spread", config.swarmSpread);
    v("acceleration", config.swarmAcceleration);
    v("maxSpeed", config.swarmMaxSpeed);
}

void ThreatFields(auto& v, auto& threat)
{
    v("stageSeconds", threat.stageSeconds, 1.0f);
    v("maxStage", threat.maxStage);
    v("enemyHpPerStage", threat.enemyHpPerStage);
    v("swarmCountPerStage", threat.swarmCountPerStage);
    v("swarmIntervalScalePerStage", threat.swarmIntervalScalePerStage, 0.2f, 2.0f);
    v("swarmSpeedPerStage", threat.swarmSpeedPerStage);
    v("tankMaxAlivePerStage", threat.tankMaxAlivePerStage);
    v("ringFromStage", threat.ringFromStage);
    v("ringInterval", threat.ringInterval, 1.0f);
    v("ringCount", threat.ringCount);
    v("ringRadius", threat.ringRadius);
}

void HeavySquareFields(auto& v, auto& heavy)
{
    v("fromStage", heavy.fromStage);
    v("interval", heavy.interval, 0.5f);
    v("count", heavy.count);
    v("scale", heavy.scale);
    v("hpScale", heavy.hpScale);
    v("acceleration", heavy.acceleration);
    v("maxSpeed", heavy.maxSpeed);
}

void LungePentagonFields(auto& v, auto& lunge)
{
    v("fromStage", lunge.fromStage);
    v("chance", lunge.chance);
    v("acceleration", lunge.acceleration);
    v("maxSpeed", lunge.maxSpeed);
    v("lungeSpeed", lunge.lungeSpeed);
    v("interval", lunge.interval);
    v("windup", lunge.windup);
    v("duration", lunge.duration);
}

void RivalFields(auto& v, auto& rival)
{
    v("enabled", rival.enabled);
    v("hp", rival.hp);
    v("exp", rival.exp);
    v("spawnCountScale", rival.spawnCountScale, 0.0f, 2.0f);
    v("spawnMaxScale", rival.spawnMaxScale, 0.0f, 2.0f);
    v("homingCount", rival.homingCount, 0, 6);
    v("homingSpeed", rival.homingSpeed, 0.1f, 2.0f);
    v("homingTurn", rival.homingTurn, 0.0f, 360.0f);
    v("homingSeconds", rival.homingSeconds, 0.5f, 10.0f);
    v("dashWarning", rival.dashWarning, 0.0f, 3.0f);
    v("dashLine", rival.dashLine, 0.02f, 1.0f);
    v("dashShake", rival.dashShake, 0.0f, 1.0f);
}

void EliteFields(auto& v, auto& elites)
{
    v("fromStage", elites.fromStage);
    v("erraticRatio", elites.erraticRatio);
    v("erraticStrength", elites.erraticStrength);
    v("erraticFrequency", elites.erraticFrequency);
    v("healerFirst", elites.healerFirst);
    v("healerInterval", elites.healerInterval);
    v("healerMaxAlive", elites.healerMaxAlive);
    v("healerHpScale", elites.healerHpScale);
    v("healerSpeed", elites.healerSpeed);
    v("healInterval", elites.healInterval);
    v("healRadius", elites.healRadius);
    v("healRatio", elites.healRatio);
    v("warperFirst", elites.warperFirst);
    v("warperInterval", elites.warperInterval);
    v("warperMaxAlive", elites.warperMaxAlive);
    v("warperHpScale", elites.warperHpScale);
    v("warpInterval", elites.warpInterval);
    v("warpDistance", elites.warpDistance);
    v("mineLayerFirst", elites.mineLayerFirst);
    v("mineLayerInterval", elites.mineLayerInterval);
    v("mineLayerMaxAlive", elites.mineLayerMaxAlive);
    v("mineLayerHpScale", elites.mineLayerHpScale);
    v("layInterval", elites.layInterval);
    v("mineMaxAlive", elites.mineMaxAlive);
    v("mineHp", elites.mineHp);
    v("mineArmSeconds", elites.mineArmSeconds);
    v("mineLifeSeconds", elites.mineLifeSeconds);
    v("mineTriggerRadius", elites.mineTriggerRadius);
    v("mineBlastRadius", elites.mineBlastRadius);
    v("mineDamage", elites.mineDamage);
}

// ---- 進み方 ----

void TimelineEventFields(auto& v, auto& event)
{
    v("at", event.at);
    v("kind", event.kind);
    v("shape", event.shape);
    v("side", event.side);
    v("count", event.count);
    v("speed", event.speed);
    v("radius", event.radius);
    v("hp", event.hp);
    v("scale", event.scale);
    v("exp", event.exp);
    v("rewards", event.rewards);
    v("text", event.text);
    v.When(event.kind == "surge", [&](auto& surge) {
        surge("duration", event.duration);
        surge("intervalScale", event.intervalScale);
        surge("countScale", event.countScale);
        surge("maxAliveAdd", event.maxAliveAdd);
    });
    v.When(event.gap > 0.0f, [&](auto& ring) {
        ring("gap", event.gap, 0.0f, 300.0f);
        ring("warn", event.warn, 0.0f, 10.0f);
    });
}

void WaveFields(auto& v, auto& waves)
{
    // 0 なら波は無く、始めからボスの波だけ（1つのステージを bossDelay 秒で遊ぶ。計画書 p7 の E6）。
    v("count", waves.count, 0, 20);
    v("seconds", waves.seconds, 5.0f);
    v("bossDelay", waves.bossDelay, 0.0f);
    v.Values("threatOffset", waves.threatOffset);
    v.Values("enemyHp", waves.enemyHp);
    v.Section("points", [&](auto& points) {
        points("triangle", waves.triangle);
        points("square", waves.square);
        points("pentagon", waves.pentagon);
        points("heavySquare", waves.heavySquare);
        points("bigPentagon", waves.bigPentagon);
        points("tank", waves.tank);
        points("boss", waves.boss);
    });
    v.Section("score", [&](auto& score) {
        score("perWave", waves.scorePerWave);
        score("perPoint", waves.scorePerPoint);
        score("boss", waves.scoreBoss);
        score("firstClear", waves.scoreFirstClear);
    });
}

void ExperienceFields(auto& v, auto& config)
{
    v("magnetRadius", config.magnetRadius);
    v("collectRadius", config.collectRadius);
    v("valuePerShard", config.valuePerShard);
    v("maxShards", config.maxShards);
    v.Section("shards", [&](auto& section) {
        ShardFields(section, config.shards);
    });
    v("maxLevel", config.maxLevel);
    v.Section("levelCurve", [&](auto& curve) {
        curve("base", config.levelBase);
        curve("growth", config.levelGrowth);
        curve("power", config.levelPower);
    });
}

/// @brief パーク1つ（計画書 p15 の S3）。並びの順に、ショップと持ち物の画面に出る。
void PerkFields(auto& v, auto& perk)
{
    v("key", perk.key);
    v("name", perk.name);
    v("text", perk.text);
    v("price", perk.price, 0, 10000);
    v.Optional("maxTier", perk.maxTier, 0, 0, 9);
    v.List("effects", perk.effects, [](auto& item, auto& effect) {
        item.Enum("stat", effect.stat, [](PerkStat stat) { return GetPerkStatInfo(stat).key; }, FindPerkStat);
        item("value", effect.value, 0.0f);
    });
}

/// @brief 副武器（計画書 p15 の S2）。数値の一覧は SurvivorSubWeaponConfig.h の Fields にあり、調整パネル（F2）と同じ物を使う。
void SubWeaponFields(auto& v, auto& config)
{
    const auto numbersOf = [](auto& item) {
        return [&item](const char* key, const char*, auto& value, auto low, auto high) { item(key, value, low, high); };
    };
    SubWeaponConfig::ForEach(config, [&](SubWeapon weapon, auto& numbers) {
        using Numbers = std::remove_cvref_t<decltype(numbers)>;
        auto& text = config.texts[static_cast<size_t>(weapon)];
        v.Section(GetSubWeaponInfo(weapon).key, [&](auto& item) {
            Numbers::Fields(numbers, numbersOf(item));
            item.List("tiers", numbers.tiers, [&](auto& tierItem, auto& tier) {
                const auto index = static_cast<size_t>(&tier - numbers.tiers.data());
                Numbers::Tier::Fields(tier, numbersOf(tierItem));
                tierItem("text", text.detail[index]);
                tierItem("effect", text.effect[index]);
            });
        });
    });
}

void ShopFields(auto& v, auto& shop)
{
    v("offerCount", shop.offerCount, 1, 8);
    v("rerollCost", shop.rerollCost, 0);
    v("rerollStep", shop.rerollStep, 0);
    v.Values("upgradePrices", shop.upgradePrices, 0);
    v.List("perks", shop.perks, [](auto& item, auto& perk) { PerkFields(item, perk); });
}

// ---- 自機と機体 ----

void HealthFields(auto& v, auto& health)
{
    v("maxHitRatio", health.maxHitRatio, 0.01f, 1.0f);
    v("maxPerSecondRatio", health.maxPerSecondRatio, 0.01f, 1.0f);
    v("sameSourceSeconds", health.sameSourceSeconds, 0.0f);
    v("woundRatio", health.woundRatio, 0.0f, 1.0f);
    v("repairCost", health.repairCost, 0);
    v("repairHeal", health.repairHeal, 0);
    v("contactKnockback", health.contactKnockback, 0.0f, 3.0f);
    v("hurtInvincible", health.hurtInvincible, 0.0f, 3.0f);
}

void HeatFields(auto& v, auto& heat)
{
    v.Optional("enabled", heat.enabled, true);
    v("max", heat.maxHeat, 1.0f);
    v("perShot", heat.heatPerShot);
    v("coolDelay", heat.coolDelay);
    v("coolPerSecond", heat.coolPerSecond);
    v("coolPerSecondWhileFiring", heat.coolPerSecondWhileFiring);
    v("overheatSeconds", heat.overheatSeconds);
}

void FormFields(auto& v, auto& form)
{
    v("reloadScale", form.reloadScale, 0.05f);
    v("damageScale", form.damageScale);
    v("speedScale", form.speedScale);
    v("heatScale", form.heatScale);
    v("barrelLength", form.barrelLength);
    v.Optional("fanAngle", form.fanAngle, 0.0f);
    v.Optional("spreadDeg", form.spreadDeg, -1.0f);
    v.Optional("wallBounces", form.wallBounces, 0, 0, 8);
    v.When(form.markDetonation, [&](auto& mark) { mark("markHits", form.markHits, 1, 8); });
    v.Optional("chainExtraTargets", form.chainExtraTargets, 0);
    v.Optional("chainRadiusScale", form.chainRadiusScale, 1.0f);
    v.Optional("railWidth", form.railWidth, 1.0f);
    v.Optional("railPierce", form.railPierce, 0);
    v.When(form.railCharge, [&](auto& rail) {
        rail("railPower", form.railPower);
        rail("railHeatBase", form.railHeatBase);
        rail("railHeatPerCharge", form.railHeatPerCharge);
    });
}

void WeaponFields(auto& v, auto& weapon, const auto& forms)
{
    const auto formKey = [&](FormId form) { return form == FormId::Count ? "basic" : forms[static_cast<size_t>(form)].key; };
    v("name", weapon.name);
    v.Enum("form", weapon.form, formKey, [&](const std::string& key) { return FindForm(forms, key); });
    v("railAmmoCost", weapon.railAmmoCost, 1);
    v("damageScale", weapon.damageScale);
    v("reloadScale", weapon.reloadScale, 0.05f);
    v("speedScale", weapon.speedScale);
    v("heatScale", weapon.heatScale);
    v.Optional("spreadDeg", weapon.spreadDeg, -1.0f);
    v.Optional("blastRadius", weapon.blastRadius, 0.0f);
    v.Optional("blastCenter", weapon.blastCenter, 0.0f);
    v.Optional("blastSplash", weapon.blastSplash, 0.0f);
    v.Optional("heavyBarrel", weapon.heavyBarrel, false);
    v.Optional("railCharge", weapon.railCharge, false);
    v.Optional("homingPower", weapon.homingPower, 0.0f);
}

/// @brief 技1つ（主武器の部品 primaryAbility と、Q の ultimate で同じ書き方）。
void AbilityFields(auto& v, auto& ability)
{
    v.Enum("kind", ability.kind, AbilityKindKey, FindAbilityKind);
    v("name", ability.name);
    v("cooldown", ability.cooldown, 0.0f);
    v("duration", ability.duration, 0.0f);
    v("power", ability.power);
    v("radius", ability.radius);
    v("rate", ability.rate);
    v("size", ability.size, 0.0f);
    // 斬撃とドローンだけが使う値は、使っているときだけ書く。
    v.Optional("count", ability.count, 0.0f);
    v.Optional("angle", ability.angle, 0.0f);
    v.Optional("push", ability.push, 0.0f);
}

void TraitFields(auto& v, auto& trait)
{
    v.Enum("kind", trait.kind, TraitKindKey, FindTraitKind);
    v("name", trait.name);
    v("value", trait.value);
    v("limit", trait.limit);
    v("seconds", trait.seconds);
    v("radius", trait.radius);
}

void HeroLookFields(auto& v, auto& look)
{
    v("shape", look.shape);
    ColorFields(v, look.color);
    v.Enum("slashFill", look.slashFill, [](SlashFill fill) { return fill == SlashFill::Glow ? "glow" : "dark"; },
           [](const std::string& key) { return key == "glow" ? SlashFill::Glow : SlashFill::Dark; });
}

/// @brief 機体1台（計画書 p4・p16）。
void HeroFields(auto& v, auto& hero)
{
    v("name", hero.name);
    v("primary", hero.primary);
    v("ultimateCharge", hero.ultimateCharge, 1.0f);
    v("primaryHeatScale", hero.primaryHeatScale, 0.0f);
    v("maxHp", hero.maxHp, 0);
    v("unlockCost", hero.unlockCost, 0);
    v("unlockFirst", hero.unlockFirst);
    // 機体ごとの速さ・会心率・固有パッシブ（計画書 p13 の A1）。
    v.Optional("walkSpeed", hero.walkSpeed, 0.0f, 0.0f, 40.0f);
    v.Optional("critChance", hero.critChance, 0.0f, 0.0f, 0.9f);
    v.Optional("innatePerk", hero.innatePerk, "");
    v.Optional("innatePerkTier", hero.innatePerkTier, 1, 1, 10);
    v.OptionalSection("primaryAbility", hero.primaryAbility.kind != AbilityKind::None,
                      [&](auto& ability) { AbilityFields(ability, hero.primaryAbility); });
    v.Section("ultimate", [&](auto& ability) { AbilityFields(ability, hero.ultimate); });
    v.Optional("text", hero.text, "");
    v.OptionalSection("trait", hero.trait.kind != TraitKind::None, [&](auto& trait) { TraitFields(trait, hero.trait); });
    v.OptionalSection("look", !hero.look.shape.empty() || hero.look.HasColor(), [&](auto& look) { HeroLookFields(look, hero.look); });
}

/// @brief 機体の遊び方の決まりと、機体の表（同じまとまりの中に、機体の名前で並ぶ）。
void HeroesFields(auto& v, auto& heroes)
{
    v("enabled", heroes.enabled);
    v("start", heroes.start);
    v("moveScale", heroes.moveScale, 0.2f, 2.0f);
    v.Optional("single", heroes.single, false);
    v.Optional("heroSelect", heroes.heroSelect, true);
    v("autoFire", heroes.autoFire);
    v("levelUps", heroes.levelUps);
    v.Optional("walkSpeed", heroes.walkSpeed, 0.0f, 0.0f, 40.0f);
    v("subWeapons", heroes.subWeapons);
    v.Optional("heroSkills", heroes.heroSkills, false);
    v.Optional("perkMaxTier", heroes.perkMaxTier, 1, 1, 9);
    v.Optional("subWeaponSlots", heroes.subWeaponSlots, 0, 0, 12);
    v.Optional("perkSlots", heroes.perkSlots, 0, 0, 12);
    v.Optional("fillerHeal", heroes.fillerHeal, 0.0f, 0.0f, 1.0f);
    v.Optional("fillerMaxHp", heroes.fillerMaxHp, 0, 0, 500);
    v.Optional("fillerPower", heroes.fillerPower, 0.0f, 0.0f, 1.0f);
    v.Optional("healDropChance", heroes.healDropChance, 0.0f, 0.0f, 1.0f);
    v.Optional("healDropHeal", heroes.healDropHeal, 0.0f, 0.0f, 1.0f);
    v.Optional("healDropLife", heroes.healDropLife, 45.0f, 0.0f, 600.0f);
    v.Optional("healDropMax", heroes.healDropMax, 6, 0, 64);
    v.Optional("mainOfferPity", heroes.mainOfferPity, 0, 0, 20);
    v.Optional("subWeaponPower", heroes.subWeaponPower, 1.0f, 0.1f, 10.0f);
    // 知らない名前のまとまりは、新しい機体として足す。
    v.Keyed(heroes.heroes, [](const auto&) { return true; }, [](auto& item, auto& hero) { HeroFields(item, hero); });
}

// ---- 画面と音 ----

void DamageNumberFields(auto& v, auto& numbers)
{
    v("enabled", numbers.enabled);
    v("maxActive", numbers.maxActive, 1, 80);
    v("lifeSeconds", numbers.lifeSeconds);
    v("scale", numbers.scale);
    v("bigRatio", numbers.bigRatio);
    v("mergeSeconds", numbers.mergeSeconds);
    v("critScale", numbers.critScale, 0.5f, 4.0f);
    v("alpha", numbers.alpha, 0.0f, 1.0f);
    v("bigScale", numbers.bigScale, 0.5f, 4.0f);
    v("nearRadius", numbers.nearRadius, 0.0f, 20.0f);
    v("nearAlpha", numbers.nearAlpha, 0.0f, 1.0f);
    v("enemyHpBars", numbers.enemyHpBars);
}

void HudFields(auto& v, auto& hud)
{
    v("compact", hud.compact);
    v("topExpBar", hud.topExpBar);
    v("levelUpRainbow", hud.levelUpRainbow);
    v("scale", hud.scale, 0.4f, 3.0f);
    v("offset", hud.offset, -200.0f, 200.0f);
    v("levelUpScreen", hud.levelUpScreen);
    v("levelUpEffect", hud.levelUpEffect);
    v("levelUpSlow", hud.levelUpSlow, 0.0f, 2.0f);
    v("hurtNumbers", hud.hurtNumbers);
    v("hurtScale", hud.hurtScale, 0.4f, 3.0f);
    v("hurtEdge", hud.hurtEdge, 0.0f, 1.0f);
    v("hurtShake", hud.hurtShake, 0.0f, 3.0f);
    v("blastShake", hud.blastShake, 0.0f, 3.0f);
    v("killShake", hud.killShake, 0.0f, 2.0f);
    v("killShakeSeconds", hud.killShakeSeconds, 0.0f, 1.0f);
    v("killVibrate", hud.killVibrate, 0.0f, 1.0f);
    v("killVibrateSeconds", hud.killVibrateSeconds, 0.0f, 1.0f);
    v("killInterval", hud.killInterval, 0.0f, 2.0f);
    v("cinematicTilt", hud.cinematicTilt, 0.0f, 2.0f);
}

void AudioFields(auto& v, auto& audio)
{
    v("musicVolume", audio.musicVolume);
    v("effectsVolume", audio.effectsVolume);
    v("fadeSeconds", audio.fadeSeconds);
    v("duckRatio", audio.duckRatio);
    const auto cueFields = [](auto& item, auto& cue) {
        item("file", cue.file);
        item("volume", cue.volume);
        item("pitch", cue.pitch);
        item("pitchJitter", cue.pitchJitter);
        item("cooldown", cue.cooldown);
        item("voices", cue.voices);
    };
    v.Map("music", audio.music, cueFields);
    v.Map("cues", audio.cues, cueFields);
}

void NeonLookFields(auto& v, auto& look)
{
    v("enabled", look.enabled);
    v("enemyCoreWhite", look.enemyCoreWhite, 0.0f, 1.0f);
    v("enemyCoreIntensity", look.enemyCoreIntensity);
    v("enemyHaloIntensity", look.enemyHaloIntensity);
    v("enemyHaloWidth", look.enemyHaloWidth);
    v("enemyColor", look.enemyColor);
    v("flatBody", look.flatBody);
    v("enemyLine", look.enemyLine, 0.1f, 3.0f);
    v("nebula", look.nebula, 0.0f, 3.0f);
    v("colorShift", look.colorShift, 0.0f, 3.0f);
    v("persistence", look.persistence, 0.0f, 1.3f);
    v("scanline", look.scanline, 0.0f, 3.0f);
    v("enemyGrid", look.enemyGrid, 0.0f, 3.0f);
    v("temporal", look.temporal);
    v("nearGlow", look.nearGlow, 0.0f, 4.0f);
    v("nearGlowRadius", look.nearGlowRadius, 0.05f, 2.0f);
    v("worldGrid", look.worldGrid);
    v("localGrid", look.localGrid);
    v("walls", look.walls);
    v("floorLight", look.floorLight);
    v("bloom", look.bloom);
    v("crowdBloom", look.crowdBloom);
    v("crowdCount", look.crowdCount, 1.0f);
}

void EffectLookFields(auto& v, auto& look)
{
    v("enabled", look.enabled);
    v("line", look.line, 0.1f, 4.0f);
    v("brightness", look.brightness, 0.0f, 4.0f);
    v("debris", look.debris, 0.0f, 1.0f);
    v("sparks", look.sparks, 0.0f, 1.0f);
    v("ring", look.ring, 0.0f, 2.0f);
    v("clearRadius", look.clearRadius, 0.0f, 12.0f);
    v("clearAlpha", look.clearAlpha, 0.0f, 1.0f);
    v("topMost", look.topMost);
    v("glow", look.glow, 0.0f, 8.0f);
    v("birth", look.birth, 1.0f, 6.0f);
    v("flash", look.flash, 0.0f, 4.0f);
    v("edges", look.edges);
    v("crowd", look.crowd, 0.0f, 1.0f);
    v("edgeSpeed", look.edgeSpeed, 0.0f, 40.0f);
    v("edgeVary", look.edgeVary, 0.0f, 1.0f);
    v("edgeHold", look.edgeHold, 0.1f, 2.0f);
    v("edgeBlink", look.edgeBlink, 0, 4);
    v("edgeGap", look.edgeGap, 0.02f, 0.5f);
    v("edgeShift", look.edgeShift, 0.0f, 1.0f);
    v("edgeBright", look.edgeBright, 0.0f, 4.0f);
    v("edgeDrag", look.edgeDrag, 0.0f, 12.0f);
    v("edgeLong", look.edgeLong, 1.0f, 3.0f);
    v("calmBlink", look.calmBlink);
    v("soft", look.soft, 0.0f, 1.5f);
    v("softLife", look.softLife, 0.1f, 2.0f);
    v("overlap", look.overlap, 0.0f, 4.0f);
    v("dust", look.dust, 0.0f, 40.0f);
    v("dustSpeed", look.dustSpeed, 0.0f, 30.0f);
    v("dustDrag", look.dustDrag, 0.0f, 12.0f);
    v("dustLife", look.dustLife, 0.1f, 8.0f);
    v("dustSize", look.dustSize, 0.02f, 1.0f);
    v("dustBright", look.dustBright, 0.0f, 4.0f);
    v("dustMax", look.dustMax, 0, 2000);
    v("hue", look.hue, 0.0f, 180.0f);
    v("dustHueDrift", look.dustHueDrift, -360.0f, 360.0f);
    v("plate", look.plate, 0.0f, 1.0f);
    v("plateFeather", look.plateFeather, 0.0f, 1.0f);
}

void NeedleLookFields(auto& v, auto& look)
{
    v("enabled", look.enabled);
    v("line", look.line, 0.1f, 4.0f);
    v("back", look.back, 0.0f, 4.0f);
    v("front", look.front, 0.05f, 2.0f);
    v("tail", look.tail, 0.0f, 6.0f);
    v("tailAlpha", look.tailAlpha, 0.0f, 1.0f);
    v("brightness", look.brightness, 0.0f, 4.0f);
    v("nearGlow", look.nearGlow, 0.0f, 4.0f);
    v("bloom", look.bloom, 0.0f, 2.0f);
    v("rainbow", look.rainbow);
    v("rainbowSpeed", look.rainbowSpeed, -5.0f, 5.0f);
    v("rainbowWave", look.rainbowWave, -1.0f, 1.0f);
    v("rainbowTail", look.rainbowTail, -2.0f, 2.0f);
    v("rainbowSaturation", look.rainbowSaturation, 0.0f, 1.0f);
}

void TankLookFields(auto& v, auto& look)
{
    v("enabled", look.enabled);
    v("line", look.line, 0.1f, 4.0f);
    v("brightness", look.brightness, 0.0f, 4.0f);
    v("nearGlow", look.nearGlow, 0.0f, 4.0f);
    v("scale", look.scale, 0.3f, 3.0f);
    v("turn", look.turn, 0.5f, 60.0f);
    v("flow", look.flow, 0.0f, 4.0f);
    ColorFields(v, look.color);
}

void BossTankLookFields(auto& v, auto& look)
{
    v("enabled", look.enabled);
    v("scale", look.scale, 0.5f, 4.0f);
    v("brightness", look.brightness, 0.0f, 4.0f);
    ColorFields(v, look.color);
    v("bulletScale", look.bulletScale, 0.5f, 4.0f);
    v("bulletSpeed", look.bulletSpeed, 0.2f, 2.0f);
    ColorFields(v, look.bulletColor, "bulletRed", "bulletGreen", "bulletBlue");
}

void GlowFields(auto& v, auto& glow)
{
    v("trailBloomIntensity", glow.trailBloomIntensity);
    v("trailBloomGain", glow.trailBloomGain);
    v("trailBloomScatter", glow.trailBloomScatter, 0.0f, 0.9f);
    v("trailBloomRadius", glow.trailBloomRadius, 0.25f, 2.0f);
    v("trailTailBrightness", glow.trailTailBrightness);
    v("trailFadeCurve", glow.trailFadeCurve);
    v("trailTailWidth", glow.trailTailWidth);
    v("trailSeconds", glow.trailSeconds);
    v("lootRingRadius", glow.lootRingRadius);
    v("lootRingWidth", glow.lootRingWidth);
    v("lootTrailSeconds", glow.lootTrailSeconds);
    v("lootTrailWidth", glow.lootTrailWidth);
    v("collectFlashSeconds", glow.collectFlashSeconds);
    v("collectFlashRadius", glow.collectFlashRadius);
    v.OptionalSection("neon", glow.neon.enabled, [&](auto& look) { NeonLookFields(look, glow.neon); });
    v.OptionalSection("effects", glow.effects.enabled, [&](auto& look) { EffectLookFields(look, glow.effects); });
    v.OptionalSection("needle", glow.needle.enabled, [&](auto& look) { NeedleLookFields(look, glow.needle); });
    v.OptionalSection("tank", glow.tank.enabled, [&](auto& look) { TankLookFields(look, glow.tank); });
    v.OptionalSection("bossTank", glow.bossTank.enabled, [&](auto& look) { BossTankLookFields(look, glow.bossTank); });
}

// ---- ファイルの全部 ----

void ConfigFileFields(auto& v, auto& config)
{
    v("arenaMap", config.arenaMap);
    v("exitOpenSeconds", config.exitOpenSeconds);
    v("exitRadius", config.exitRadius);
    v.Section("spawnRing", [&](auto& section) { SpawnRingFields(section, config); });
    const auto& separation = config.separation;
    v.OptionalSection("separation", separation.radiusScale != 1.0f || separation.strength != 0.5f || separation.maxPush > 0.0f,
                      [&](auto& section) { SeparationFields(section, config.separation); });
    v.Section("shapes", [&](auto& section) { ShapeFields(section, config); });
    v.Section("titleDemo", [&](auto& section) { TitleDemoFields(section, config.titleDemo); });
    v.Section("triangleSwarm", [&](auto& section) { SwarmFields(section, config); });
    v.Section("tanks", [&](auto& section) {
        TimedFields(section, config.tanks);
        section("maxAlive", config.tanks.maxAlive);
        section.Values("types", config.tankTypes);
    });
    v.Section("bigPentagon", [&](auto& section) {
        TimedFields(section, config.bigPentagon);
        section("maxAlive", config.bigPentagon.maxAlive);
        section("scale", config.bigPentagonScale);
        section("hp", config.bigPentagonHp);
        section("exp", config.bigPentagonExp);
    });
    v.Section("threat", [&](auto& section) { ThreatFields(section, config.threat); });
    v.Section("telegraph", [&](auto& section) {
        section("lead", config.telegraph.lead, 0.0f);
        section("maxChasers", config.telegraph.maxChasers);
    });
    v.Section("heavySquare", [&](auto& section) { HeavySquareFields(section, config.heavySquare); });
    v.Section("lungePentagon", [&](auto& section) { LungePentagonFields(section, config.lungePentagon); });
    v.Section("rival", [&](auto& section) { RivalFields(section, config.rival); });
    v.Section("elites", [&](auto& section) { EliteFields(section, config.elites); });
    v.Section("stages", [&](auto& section) { section("swarmScale", config.stages.swarmScale); });
    v.Section("waves", [&](auto& section) { WaveFields(section, config.waves); });
    v.List("timeline", config.timeline, [](auto& item, auto& event) { TimelineEventFields(item, event); });
    v.Section("experience", [&](auto& section) { ExperienceFields(section, config); });
    v.Section("shop", [&](auto& section) { ShopFields(section, config.shop); });
    v.Section("health", [&](auto& section) { HealthFields(section, config.health); });
    v.Section("heat", [&](auto& section) { HeatFields(section, config.heat); });
    v.Section("forms", [&](auto& section) {
        section.Keyed(config.forms, [](const auto&) { return false; }, [](auto& item, auto& form) { FormFields(item, form); });
    });
    // 既定の武器は値を上書きし、知らない名前で name のあるものは新しい武器として足す。
    v.Section("weapons", [&](auto& section) {
        section.Keyed(config.weapons, [](const auto& item) { return item.Has("name"); },
                      [&](auto& item, auto& weapon) { WeaponFields(item, weapon, config.forms); });
    });
    v.Section("heroes", [&](auto& section) { HeroesFields(section, config.heroes); });
    v.Section("subWeapons", [&](auto& section) { SubWeaponFields(section, config.subWeapons); });
    v.Section("damageNumbers", [&](auto& section) { DamageNumberFields(section, config.damageNumbers); });
    const auto& hud = config.hud;
    v.OptionalSection("hud", hud.compact || hud.hurtNumbers || hud.levelUpScreen || hud.levelUpEffect,
                      [&](auto& section) { HudFields(section, config.hud); });
    v.Section("audio", [&](auto& section) { AudioFields(section, config.audio); });
    v.Section("glow", [&](auto& section) { GlowFields(section, config.glow); });
}

/// @brief 使えないパークと効き目を外す：名前の無い物・同じ名前の2つ目・知らない効き目（効き目の無くなったパークは、調整パネルで分かるように残す）。
void FixPerks(std::vector<PerkDefinition>& perks)
{
    std::vector<PerkDefinition> kept;
    for (PerkDefinition& perk : perks) {
        if (perk.key.empty() || FindPerk(kept, perk.key)) {
            continue;
        }
        std::erase_if(perk.effects, [](const PerkEffect& effect) { return effect.stat == PerkStat::Count; });
        for (PerkEffect& effect : perk.effects) {
            effect.value = (std::min)(effect.value, GetPerkStatInfo(effect.stat).max);
        }
        kept.push_back(std::move(perk));
    }
    perks = std::move(kept);
}

/// @brief 2つ以上の値にまたがる決まりを守らせる。
void FixTogether(SpawnConfig& config)
{
    FixPerks(config.shop.perks);
    auto& lunge = config.lungePentagon;
    lunge.interval = (std::max)(lunge.windup + lunge.duration + 0.1f, lunge.interval);
    if (config.shapeWeights.empty()) {
        config.shapeWeights.emplace_back();
    }
    std::stable_sort(config.timeline.begin(), config.timeline.end(), [](const auto& a, const auto& b) { return a.at < b.at; });
}

/// @brief 手で直しやすい形の文字にする。上の段は決まった順に、2段目は1行ずつ（comment を先に）書き、それより深いものは1行にまとめる。
std::string Format(const nlohmann::json& data)
{
    static constexpr std::array<const char*, 32> kOrder{
        "schemaVersion", "comment",   "arenaMap",    "exitOpenSeconds", "exitRadius", "spawnRing",  "separation", "shapes", "triangleSwarm", "tanks",
        "threat",        "telegraph", "heavySquare", "lungePentagon",   "rival",      "experience", "heat",       "forms",  "weapons",       "heroes",
        "stages",        "waves",     "health",      "shop",            "subWeapons", "elites",     "audio",      "glow",   "bigPentagon",   "damageNumbers",
        "hud",           "timeline"};
    std::vector<std::string> keys(kOrder.begin(), kOrder.end());
    for (const auto& item : data.items()) {
        if (std::find(keys.begin(), keys.end(), item.key()) == keys.end()) {
            keys.push_back(item.key());
        }
    }
    std::string text = "{\n";
    bool first = true;
    for (const auto& key : keys) {
        if (!data.contains(key)) {
            continue;
        }
        const nlohmann::json& value = data.at(key);
        text += std::string(first ? "" : ",\n") + "  " + nlohmann::json(key).dump() + ": ";
        first = false;
        if (!value.is_object() || value.empty()) {
            text += value.dump();
            continue;
        }
        text += "{\n";
        std::vector<std::string> inner;
        if (value.contains("comment")) {
            inner.push_back("comment");
        }
        for (const auto& item : value.items()) {
            if (item.key() != "comment") {
                inner.push_back(item.key());
            }
        }
        for (size_t i = 0; i < inner.size(); ++i) {
            const nlohmann::json& item = value.at(inner[i]);
            std::string body = item.dump();
            // パークの一覧は、手で足しやすいように1つ1行で書く。
            if (inner[i] == "perks" && item.is_array() && !item.empty()) {
                body.clear();
                for (const auto& perk : item) {
                    body += std::string(body.empty() ? "[\n" : ",\n") + "      " + perk.dump();
                }
                body += "\n    ]";
            }
            text += "    " + nlohmann::json(inner[i]).dump() + ": " + body + (i + 1 < inner.size() ? ",\n" : "\n");
        }
        text += "  }";
    }
    return text + "\n}\n";
}
} // namespace

bool LoadSpawnConfig(const std::string& path, SpawnConfig& config, std::string& error)
{
    std::ifstream input(path);
    if (!input) {
        error = "survivor config not found: " + path;
        return false;
    }
    const nlohmann::json data = nlohmann::json::parse(input, nullptr, false);
    if (data.is_discarded() || !data.is_object()) {
        error = "survivor config is not a JSON object: " + path;
        return false;
    }
    ConfigReader reader(data);
    ConfigFileFields(reader, config);
    FixTogether(config);
    return true;
}

std::string SpawnConfigText(const SpawnConfig& config)
{
    nlohmann::json data = nlohmann::json::object();
    ConfigWriter writer(data);
    ConfigFileFields(writer, config);
    return Format(data);
}

bool SaveSpawnConfig(const std::string& path, const SpawnConfig& config, std::string& error)
{
    nlohmann::json data = nlohmann::json::object();
    if (std::ifstream input(path); input) {
        nlohmann::json existing = nlohmann::json::parse(input, nullptr, false);
        if (!existing.is_discarded() && existing.is_object()) {
            data = std::move(existing);
        }
    }
    ConfigWriter writer(data);
    ConfigFileFields(writer, config);
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        error = "survivor config could not be written: " + path;
        return false;
    }
    output << Format(data);
    return static_cast<bool>(output);
}
} // namespace survivor
