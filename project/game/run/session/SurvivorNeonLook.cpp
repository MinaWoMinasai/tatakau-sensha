#include "game/run/session/SurvivorNeonLook.h"
#include "game/session/GameplaySystems.h"
#include "game/settings/UserSettings.h"
#include <algorithm>
#include <cmath>

// 育つ戦車の見た目：ネオン管の線・爆発・針の弾・履帯戦車の絵に、設定と今の状態を渡す。

namespace gameplay {

bool SurvivorNeonLook::NeedleShots(const survivor::SpawnConfig& config)
{
    return config.glow.neon.enabled && config.glow.needle.enabled;
}

bool SurvivorNeonLook::BossTank(const survivor::SpawnConfig& config)
{
    return config.glow.neon.enabled && config.glow.tank.enabled && config.glow.bossTank.enabled;
}

void SurvivorNeonLook::Update(float dt, const survivor::SpawnConfig& config, bool panelsOpen, int aliveEnemies)
{
    auto& out = world_.runLook.Edit();
    const auto& look = config.glow.neon;
    if (!look.enabled) {
        out = {};
    }
    const bool compactHud = config.hud.compact;
    const bool hurtNumbers = config.hud.hurtNumbers;
    out.smallEnemyHpBars = config.damageNumbers.enemyHpBars;
    // 文字を減らした HUD（計画書 p9 の H4）：弧の代わりに自機の下のバー。開発用の小さな窓は、調整パネルを開いている間だけ出す。
    out.playerHpArc = !compactHud;
    out.playerUltimateArc = !compactHud;
    out.playerStaminaArcs = !compactHud;
    out.hideDevWindows = compactHud && !panelsOpen;
    out.hurtText = !hurtNumbers;
    out.hurtShake = hurtNumbers ? config.hud.hurtShake : 1.0f;
    out.playerTank = look.enabled && config.glow.tank.enabled;
    UpdateEffects(config);
    world_.resources.object3dCommon->SetDebugUiEnabled(!out.hideDevWindows);
    if (!look.enabled) {
        return;
    }
    out.enemyCoreWhite = look.enemyCoreWhite;
    out.enemyCoreIntensity = look.enemyCoreIntensity;
    out.enemyHaloIntensity = look.enemyHaloIntensity;
    out.enemyHaloWidth = look.enemyHaloWidth;
    out.enemyColor = look.enemyColor;
    out.enemyFlatBody = look.flatBody;
    out.enemyLine = look.enemyLine;
    out.nebula = look.nebula;
    out.colorShift = look.colorShift;
    out.persistence = look.persistence;
    out.scanline = look.scanline;
    out.temporal = look.temporal;
    out.nearGlow = look.nearGlow;
    out.nearGlowRadius = look.nearGlowRadius;
    out.worldGrid = look.worldGrid;
    out.localGrid = look.localGrid;
    out.enemyGrid = look.enemyGrid;
    out.walls = look.walls;
    out.floorLight = look.floorLight;
    // 自動の露出合わせ：敵が多いほどブルームを弱める（0.5秒ほどでならす）。
    const float crowd = (std::clamp)(static_cast<float>(aliveEnemies) / (std::max)(1.0f, look.crowdCount), 0.0f, 1.0f);
    crowd_ += (crowd - crowd_) * (1.0f - std::exp(-(std::max)(0.0f, dt) * 2.0f));
    out.bloom = (std::max)(0.0f, look.bloom * (1.0f + (look.crowdBloom - 1.0f) * crowd_));
}

void SurvivorNeonLook::UpdateEffects(const survivor::SpawnConfig& config)
{
    auto& out = world_.runLook.Edit();
    const auto& look = config.glow.neon;
    // 爆発・破片・副武器（計画書 p10 の16章の M3）。粒子は、立体の粒ではなく線の粒で出す（白い玉は出さない）。
    const auto& effects = config.glow.effects;
    out.tubeEffects = look.enabled && effects.enabled;
    out.effectLine = effects.line;
    out.effectBrightness = effects.brightness;
    // 敵が多いときだけ、破片と火花を減らす。
    const float thin = 1.0f + (effects.crowd - 1.0f) * crowd_;
    out.effectDebris = effects.debris * thin;
    out.effectSparks = effects.sparks * thin;
    out.effectGlow = effects.glow;
    out.effectBirth = effects.birth;
    out.effectFlash = effects.flash;
    out.effectEdges = effects.edges;
    out.edgeSpeed = effects.edgeSpeed;
    out.edgeVary = effects.edgeVary;
    out.edgeHold = effects.edgeHold;
    out.edgeGap = effects.edgeGap;
    out.edgeShift = effects.edgeShift;
    out.edgeBright = effects.edgeBright;
    out.edgeDrag = effects.edgeDrag;
    out.edgeLong = effects.edgeLong;
    out.dust = effects.dust;
    out.dustSpeed = effects.dustSpeed;
    out.dustDrag = effects.dustDrag;
    out.dustLife = effects.dustLife;
    out.dustSize = effects.dustSize;
    out.dustBright = effects.dustBright;
    out.dustMax = effects.dustMax;
    out.hue = effects.hue;
    out.dustHueDrift = effects.dustHueDrift;
    out.edgeBlink = effects.edgeBlink;
    out.calmBlink = effects.calmBlink || usersettings::Get().calm;
    out.effectSoft = effects.soft;
    out.effectSoftLife = effects.softLife;
    out.effectOverlap = effects.overlap;
    out.tankPlate = out.tubeEffects ? effects.plate : 1.0f;
    out.tankPlateFeather = out.tubeEffects ? effects.plateFeather : 0.0f;
    out.effectRing = effects.ring;
    out.effectClearRadius = out.tubeEffects ? effects.clearRadius : 0.0f;
    out.effectClearAlpha = effects.clearAlpha;
    out.effectClearCenter = world_.resources.player_->GetWorldPosition();
    out.tankTopMost = out.playerTank && out.tubeEffects && effects.topMost;
    world_.resources.particles->SetNeonTriangleEffectMode(
        out.tubeEffects ? myEngine::NeonTriangleEffectMode::Outline
                        : static_cast<myEngine::NeonTriangleEffectMode>(world_.visuals->neonTriangleEffectMode));
}

void SurvivorNeonLook::ApplyNeedle(const survivor::SpawnConfig& config)
{
    if (!world_.resources.neonProjectileRenderer_) {
        return;
    }
    NeonProjectileParams params = world_.resources.neonProjectileRenderer_->GetParams();
    params.needle = {};
    if (NeedleShots(config)) {
        const auto& neon = config.glow.neon;
        const auto& look = config.glow.needle;
        auto& out = params.needle;
        out.enabled = true;
        out.width = world_.visuals->expEnemyNeonLineWidth * neon.enemyLine * look.line;
        out.back = look.back;
        out.front = look.front;
        out.tail = look.tail;
        out.tailAlpha = look.tailAlpha;
        out.brightness = look.brightness;
        out.nearGlow = neon.nearGlow * look.nearGlow;
        out.nearGlowRadius = neon.nearGlowRadius;
        out.rainbow = look.rainbow;
        out.rainbowSpeed = look.rainbowSpeed;
        out.rainbowWave = look.rainbowWave;
        out.rainbowTail = look.rainbowTail;
        out.rainbowSaturation = look.rainbowSaturation;
        out.style = myEngine::ActorNeonContourStyle();
        out.style.coreWhiteMix = neon.enemyCoreWhite;
        out.style.coreIntensity = neon.enemyCoreIntensity;
        out.style.haloIntensity = neon.enemyHaloIntensity;
        out.style.haloWidthScale = neon.enemyHaloWidth;
    }
    params.bossNeedle = {};
    if (NeedleShots(config) && BossTank(config)) {
        const auto& boss = config.glow.bossTank;
        params.bossNeedle.enabled = true;
        params.bossNeedle.scale = boss.bulletScale;
        params.bossNeedle.color = {boss.bulletColor[0], boss.bulletColor[1], boss.bulletColor[2]};
    }
    world_.resources.neonProjectileRenderer_->SetParams(params);
}

void SurvivorNeonLook::UpdatePlayerTank(float dt, const survivor::SpawnConfig& config, const std::optional<HeroPaint>& paint)
{
    auto& out = world_.runLook.Edit();
    if (!out.playerTank) {
        playerPose_.Restart();
        return;
    }
    const auto& look = config.glow.tank;
    const auto& player = *world_.resources.player_;
    playerPose_.AdvanceByInput(dt, player.GetWorldPosition(), player.HasMovementInput(), player.GetMovementInput(), look.turn, look.flow);
    out.tankLine = look.line;
    out.tankBrightness = look.brightness;
    out.tankNearGlow = look.nearGlow;
    out.tankScale = look.scale;
    out.tankColor = {look.color[0], look.color[1], look.color[2], 1.0f};
    out.tankShape.clear();
    if (paint) {
        out.tankColor = paint->color;
        out.tankShape = paint->shape;
    }
    out.tankHullAngle = playerPose_.HullAngle();
    out.tankTreadLeft = playerPose_.TreadLeft();
    out.tankTreadRight = playerPose_.TreadRight();
    out.tankSpeed = playerPose_.Speed();
}

void SurvivorNeonLook::UpdateBossTank(float dt, const survivor::SpawnConfig& config)
{
    auto& out = world_.runLook.Edit();
    out.bossTank = BossTank(config);
    if (!out.bossTank || !world_.resources.enemy_) {
        bossPose_.Restart();
        return;
    }
    const auto& look = config.glow.bossTank;
    const auto& tank = config.glow.tank;
    // 車体は、自機の半分の速さで回す。
    bossPose_.AdvanceByMotion(dt, world_.resources.enemy_->GetWorldPosition(), tank.turn * 0.5f, tank.flow);
    out.bossTankScale = look.scale;
    out.bossTankBrightness = look.brightness;
    out.bossTankColor = {look.color[0], look.color[1], look.color[2], 1.0f};
    out.bossHullAngle = bossPose_.HullAngle();
    out.bossTreadLeft = bossPose_.TreadLeft();
    out.bossTreadRight = bossPose_.TreadRight();
    out.bossSpeed = bossPose_.Speed();
    world_.resources.enemy_->SetRivalBulletSpeedScale(look.bulletSpeed);
    // 弾の当たりを、針の先の長さに合わせる（計画書 p12 の E3。針は中心から front × 大きさだけ前に出る）。
    world_.resources.enemy_->SetRivalBulletRadius((std::clamp)(config.glow.needle.front * look.bulletScale, 0.2f, 0.8f));
}

} // namespace gameplay
