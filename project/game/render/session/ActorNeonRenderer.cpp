#include "game/render/session/ActorNeonRenderer.h"
#include "game/render/session/PlayerTankShape.h"
#include "game/session/GameplaySystems.h"
#include "game/weapon/CombatTypes.h"
#include "RuntimeProfiler.h"
#include "StartupTrace.h"
#include "GameStartMode.h"
#include "game/ui/TankCombatNeonGeometry.h"
#include "game/effects/TankSpecialNeonGeometry.h"
#include "CollisionConfig.h"
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

#include "game/session/GameplayHelpers.h"

namespace gameplay {

using namespace detail;

void ActorNeonRenderer::QueueActorNeonBillboards(const myEngine::Vector3& cameraRight, const myEngine::Vector3& cameraUp, bool drawBodies,
                                                 bool drawBarrels)
{
    if (!world_.resources.neonGridRenderer_) {
        return;
    }

    auto directionToRotation = [&](const myEngine::Vector3& worldDirection) {
        myEngine::Vector3 direction = worldDirection;
        if (myEngine::Length(direction) < 0.001f) {
            direction = {0.0f, -1.0f, 0.0f};
        }
        direction = myEngine::Normalize(direction);
        return std::atan2(myEngine::Dot(direction, cameraRight), -myEngine::Dot(direction, cameraUp));
    };

    auto lerpColor = [](const myEngine::Vector4& a, const myEngine::Vector4& b, float t) {
        t = (std::clamp)(t, 0.0f, 1.0f);
        return myEngine::Vector4{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
    };
    auto rotateDirection = [](const myEngine::Vector3& direction, float angle) {
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        return myEngine::Vector3{direction.x * c - direction.y * s, direction.x * s + direction.y * c, direction.z};
    };

    auto queueTankBillboard = [&](const myEngine::Vector3& center, const myEngine::Vector3& direction, float radius, float lineWidth,
                                  const myEngine::Vector4& color, const Player::NeonBodyLayout* bodyLayout,
                                  const std::vector<Player::NeonBarrelLayout>* barrelLayouts, bool allowIdleMeleeSaber,
                                  bool allowMuzzleFlash, float emission) {
        constexpr float kTwoPi = 6.28318530718f;
        auto queueBodyPolygon = [&](int segments, float rotation, const myEngine::Vector2& scale, const myEngine::Vector4& outlineColor) {
            myEngine::Vector4 emitted = outlineColor;
            emitted.x *= emission;
            emitted.y *= emission;
            emitted.z *= emission;
            tankneon::QueueBodyOutline(*world_.resources.neonGridRenderer_, center, radius, lineWidth, segments, rotation, scale, emitted,
                                       cameraRight, cameraUp, true);
        };

        myEngine::Vector3 mainDirection = direction;
        if (myEngine::Length(mainDirection) < 0.001f) {
            mainDirection = {0.0f, -1.0f, 0.0f};
        }
        mainDirection = myEngine::Normalize(mainDirection);
        const float mainRotation = directionToRotation(mainDirection);
        const myEngine::Vector3 mainForward = cameraRight * std::sin(mainRotation) + cameraUp * -std::cos(mainRotation);
        const myEngine::Vector3 mainRight = cameraRight * std::cos(mainRotation) + cameraUp * std::sin(mainRotation);

        if (drawBodies) {
            const Player::NeonBodyLayout defaultBody{};
            const Player::NeonBodyLayout& body = bodyLayout ? *bodyLayout : defaultBody;
            myEngine::Vector4 outlineColor = body.outlineColor;
            if (outlineColor.w <= 0.001f) {
                outlineColor = color;
            } else {
                outlineColor.w *= color.w;
                outlineColor = lerpColor(outlineColor, {1.8f, 1.8f, 1.8f, outlineColor.w},
                                         allowMuzzleFlash && world_.resources.player_
                                             ? std::pow(world_.resources.player_->GetDamageFeedbackRatio(), 2.0f) * 0.75f
                                             : 0.0f);
            }
            switch (body.shape) {
            case Player::BodyShape::Box:
                queueBodyPolygon(4, mainRotation + kTwoPi * 0.125f, body.scale, outlineColor);
                break;
            case Player::BodyShape::Triangle:
                queueBodyPolygon(3, mainRotation - kTwoPi * 0.25f, body.scale, outlineColor);
                break;
            case Player::BodyShape::Pentagon:
                queueBodyPolygon(5, mainRotation - kTwoPi * 0.25f, body.scale, outlineColor);
                break;
            case Player::BodyShape::Circle:
            default:
                queueBodyPolygon(28, mainRotation, body.scale, outlineColor);
                break;
            }
        }

        auto queueIdleMeleeSaber = [&](const Player::NeonBarrelLayout& layout) {
            if (!allowIdleMeleeSaber || !world_.presentation.showPlayerIdleMeleeSaber_ ||
                !world_.presentation.playerMeleeSlashes_.empty()) {
                return;
            }
            const float sideSign = layout.offset.y < -0.05f ? -1.0f : 1.0f;
            const float angle = world_.presentation.playerIdleSaberAngleDeg_ * 3.1415926535f / 180.0f * sideSign;
            const myEngine::Vector3 saberDir = myEngine::Normalize(mainForward * std::cos(angle) + mainRight * std::sin(angle));
            const myEngine::Vector3 saberRight = myEngine::Normalize(mainRight * std::cos(angle) - mainForward * std::sin(angle));
            const myEngine::Vector3 hiltCenter = center + mainForward * (world_.presentation.playerIdleSaberForwardOffset_ * radius) +
                                                 mainRight * (world_.presentation.playerIdleSaberSideOffset_ * radius * sideSign) +
                                                 myEngine::Vector3{0.0f, 0.0f, layout.offset.z};
            const float bladeLength = (std::max)(0.05f, world_.presentation.playerIdleSaberLength_) * radius;
            const float bladeWidth = (std::max)(0.005f, world_.presentation.playerIdleSaberBladeWidth_) * radius;
            const float hiltLength = (std::max)(0.02f, world_.presentation.playerIdleSaberHiltLength_) * radius;
            const myEngine::Vector3 hiltBase = hiltCenter - saberDir * (hiltLength * 0.45f);
            const myEngine::Vector3 bladeBase = hiltCenter + saberDir * (hiltLength * 0.42f);
            const myEngine::Vector3 bladeTip = bladeBase + saberDir * bladeLength;

            myEngine::Vector4 hiltColor = color;
            hiltColor.w *= 0.88f;
            world_.resources.neonGridRenderer_->QueueLine(hiltBase, bladeBase, bladeWidth * 0.72f, hiltColor);
            world_.resources.neonGridRenderer_->QueueLine(hiltCenter - saberRight * (bladeWidth * 1.55f),
                                                          hiltCenter + saberRight * (bladeWidth * 1.55f), bladeWidth * 0.42f, hiltColor);

            myEngine::Vector4 outerColor = color;
            outerColor.x *= 1.20f;
            outerColor.y *= 1.20f;
            outerColor.z *= 1.20f;
            outerColor.w *= 0.28f;
            world_.resources.neonGridRenderer_->QueueLine(bladeBase, bladeTip,
                                                          bladeWidth * world_.presentation.playerIdleSaberOuterWidthScale_, outerColor);

            myEngine::Vector4 haloColor = color;
            haloColor.x *= 1.35f;
            haloColor.y *= 1.35f;
            haloColor.z *= 1.35f;
            haloColor.w *= 0.78f;
            world_.resources.neonGridRenderer_->QueueLine(bladeBase + saberDir * (bladeLength * 0.03f), bladeTip, bladeWidth, haloColor);

            myEngine::Vector4 coreColor = {1.0f, 1.0f, 1.0f, color.w * 0.82f};
            world_.resources.neonGridRenderer_->QueueLine(bladeBase + saberDir * (bladeLength * 0.08f), bladeTip,
                                                          bladeWidth * world_.presentation.playerIdleSaberCoreWidthScale_, coreColor);
        };

        auto queueBarrel = [&](const Player::NeonBarrelLayout& layout) {
            if (layout.isMelee) {
                queueIdleMeleeSaber(layout);
                return;
            }
            auto groupColor = [&](int group, const myEngine::Vector4& fallback) {
                static const myEngine::Vector4 colors[] = {{0.55f, 1.00f, 0.35f, 1.0f}, {1.00f, 0.86f, 0.25f, 1.0f},
                                                           {0.30f, 0.92f, 1.00f, 1.0f}, {1.00f, 0.36f, 0.72f, 1.0f},
                                                           {0.76f, 0.54f, 1.00f, 1.0f}, {1.00f, 0.58f, 0.32f, 1.0f}};
                if (group < 0) {
                    return fallback;
                }
                myEngine::Vector4 result = colors[static_cast<size_t>(group) % (sizeof(colors) / sizeof(colors[0]))];
                result.w = fallback.w > 0.001f ? fallback.w : color.w;
                return result;
            };
            const myEngine::Vector3 barrelDirection = myEngine::Normalize(rotateDirection(mainDirection, layout.angleRad));
            const float barrelRotation = directionToRotation(barrelDirection);
            const myEngine::Vector3 barrelForward = cameraRight * std::sin(barrelRotation) + cameraUp * -std::cos(barrelRotation);
            const myEngine::Vector3 barrelRight = cameraRight * std::cos(barrelRotation) + cameraUp * std::sin(barrelRotation);
            const myEngine::Vector3 barrelCenter = center + mainForward * ((layout.offset.x - layout.recoilOffset) * radius) +
                                                   mainRight * (layout.offset.y * radius) + myEngine::Vector3{0.0f, 0.0f, layout.offset.z};
            float length = (std::max)(radius * 0.28f, layout.scale.x * radius * 0.72f);
            float half = (std::max)(lineWidth * 1.5f, layout.scale.y * radius * 0.75f);
            if (layout.shape == BarrelShape::Heavy) {
                length *= 1.12f;
                half *= 1.45f;
            } else if (layout.shape == BarrelShape::Short) {
                length *= 0.58f;
                half *= 1.08f;
            } else if (layout.shape == BarrelShape::Wide) {
                length *= 0.86f;
                half *= 1.80f;
            }
            const myEngine::Vector3 base = barrelCenter - barrelForward * (length * 0.20f);
            const myEngine::Vector3 tip = barrelCenter + barrelForward * (length * 0.80f);
            myEngine::Vector4 barrelColor = groupColor(layout.fireGroup, layout.outlineColor.w > 0.001f ? layout.outlineColor : color);
            barrelColor.w *= color.w;
            const float muzzleFlashRatio = allowMuzzleFlash ? (std::clamp)(layout.muzzleFlashRatio, 0.0f, 1.0f) : 0.0f;
            const float muzzleFlash = muzzleFlashRatio * muzzleFlashRatio;
            barrelColor = lerpColor(barrelColor, {1.80f, 1.80f, 1.50f, barrelColor.w}, muzzleFlash * 0.80f);
            barrelColor.x *= emission;
            barrelColor.y *= emission;
            barrelColor.z *= emission;
            tankneon::QueueBarrelOutline(*world_.resources.neonGridRenderer_, base, tip, barrelRight, half, lineWidth, barrelColor,
                                         layout.shape == BarrelShape::Trapezoid, true, myEngine::Cross(cameraRight, cameraUp));

            if (muzzleFlashRatio > 0.0f) {
                auto queueMuzzleRing = [&](float ringRadius, int segments, float ringLineWidth, const myEngine::Vector4& ringColor) {
                    myEngine::Vector3 previous{};
                    for (int i = 0; i <= segments; ++i) {
                        const float angle = static_cast<float>(i % segments) * (kTwoPi / static_cast<float>(segments));
                        const myEngine::Vector3 current =
                            tip + cameraRight * (std::cos(angle) * ringRadius) + cameraUp * (std::sin(angle) * ringRadius);
                        if (i > 0) {
                            world_.resources.neonGridRenderer_->QueueLine(previous, current, ringLineWidth, ringColor);
                        }
                        previous = current;
                    }
                };

                const float coreRadius = radius * (0.08f + muzzleFlashRatio * 0.04f);
                const float haloRadius = radius * (0.15f + muzzleFlashRatio * 0.09f);
                const myEngine::Vector4 coreColor{2.20f, 2.10f, 1.65f, muzzleFlashRatio};
                const myEngine::Vector4 haloColor{1.35f + muzzleFlash * 0.45f, 1.55f + muzzleFlash * 0.35f, 0.75f + muzzleFlash * 0.35f,
                                                  muzzleFlashRatio * 0.42f};
                queueMuzzleRing(haloRadius, 14, lineWidth * 0.65f, haloColor);
                queueMuzzleRing(coreRadius, 10, lineWidth * 1.15f, coreColor);

                const float sparkLength = radius * (0.10f + muzzleFlashRatio * 0.10f);
                const myEngine::Vector3 sparkTip = tip + barrelForward * sparkLength;
                world_.resources.neonGridRenderer_->QueueLine(tip, sparkTip, lineWidth * 1.15f, coreColor);
                world_.resources.neonGridRenderer_->QueueLine(tip, sparkTip + barrelRight * coreRadius, lineWidth * 0.72f, haloColor);
                world_.resources.neonGridRenderer_->QueueLine(tip, sparkTip - barrelRight * coreRadius, lineWidth * 0.72f, haloColor);
            }
        };

        if (!drawBarrels) {
            return;
        }
        if (barrelLayouts && !barrelLayouts->empty()) {
            for (const Player::NeonBarrelLayout& layout : *barrelLayouts) {
                queueBarrel(layout);
            }
        } else {
            queueBarrel({});
        }
    };

    const std::vector<Player::NeonBarrelLayout> playerBarrels =
        world_.resources.player_ ? world_.resources.player_->GetNeonBarrelLayouts() : std::vector<Player::NeonBarrelLayout>{};
    const Player::NeonBodyLayout playerBody =
        world_.resources.player_ ? world_.resources.player_->GetNeonBodyLayout() : Player::NeonBodyLayout{};

    for (const PlayerNeonAfterimage& afterimage : world_.presentation.playerNeonAfterimages_) {
        const float lifeRatio =
            (std::clamp)(afterimage.life / (std::max)(0.001f, world_.presentation.playerAfterimageLifetime_), 0.0f, 1.0f);
        myEngine::Vector4 color = world_.presentation.playerGridColor_;
        color.w *= world_.presentation.playerAfterimageAlpha_ * lifeRatio * lifeRatio;
        const float radius = world_.presentation.playerNeonBillboardRadius_ * (0.88f + lifeRatio * 0.12f);
        queueTankBillboard(afterimage.position + myEngine::Vector3{0.0f, 0.0f, 0.35f}, afterimage.direction, radius,
                           world_.presentation.actorNeonBillboardLineWidth_, color, &playerBody, &playerBarrels, false, false,
                           world_.presentation.playerNeonEmission_);
    }

    if (world_.presentation.playerNeonRenderMode_ == 1 && world_.resources.player_ && !world_.resources.player_->IsDead()) {
        myEngine::Vector4 color = world_.presentation.playerGridColor_;
        // 遠征の熱が高まるほど、自機の輪郭を赤く灼けた色へ寄せる。
        color = lerpColor(color, {2.2f, 0.32f, 0.22f, color.w}, (std::clamp)(world_.presentation.heatTint_, 0.0f, 1.0f) * 0.65f);
        const float feedback = world_.resources.player_->GetDamageFeedbackRatio();
        const float pulse = std::sin(feedback * 3.14159265f) * 0.10f;
        color = lerpColor(color, {1.8f, 1.8f, 1.8f, color.w}, feedback * feedback * 0.75f);
        if (world_.resources.player_->IsDashing()) {
            color.w *= world_.presentation.playerDashCurrentAlpha_;
        }
        // 武器の切り替えの間は、本体と砲の輪郭をディゾルブで消して（現して）いく。
        BeginPlayerSwapDissolve(cameraRight, cameraUp);
        // 履帯戦車のときは DrawPlayerTank が描く。
        if (!world_.presentation.runNeonLook_.playerTank) {
            queueTankBillboard(world_.resources.player_->GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.35f},
                               world_.resources.player_->GetDirection(), world_.presentation.playerNeonBillboardRadius_ * (1.0f + pulse),
                               world_.presentation.actorNeonBillboardLineWidth_, color, &playerBody, &playerBarrels, true, true,
                               world_.presentation.playerNeonEmission_);
        }
        world_.resources.neonGridRenderer_->EndLineDissolve();
        if (world_.resources.player_->HasSpikes()) {
            // 衝角の3段：車体のまわりに8本のトゲ。砲と重ならないよう、向きから半分ずらして車体と一緒に回す。
            const myEngine::Vector3 center = world_.resources.player_->GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.35f};
            const myEngine::Vector3 facing = world_.resources.player_->GetDirection();
            const float base = std::atan2(myEngine::Dot(facing, cameraUp), myEngine::Dot(facing, cameraRight));
            const float radius = world_.presentation.playerNeonBillboardRadius_;
            for (int i = 0; i < 8; ++i) {
                const float angle = base + 3.14159265f / 8.0f + static_cast<float>(i) * 3.14159265f / 4.0f;
                const myEngine::Vector3 radial = cameraRight * std::cos(angle) + cameraUp * std::sin(angle);
                world_.resources.neonGridRenderer_->QueueLine(center + radial * (radius * 0.98f), center + radial * (radius * 1.34f),
                                                              radius * 0.10f, color);
            }
        }
        if (drawBarrels && world_.combat.showFollowHpBars_ && (!world_.run.IsExpeditionRun() || world_.run.tankExpedition_.IsCombat())) {
            // 浮かんだHP/スタミナバーの代わりに、本体に沿った分割ゲージを表示する。
            // HPは本体色の下側の弧、スタミナはそれより短い上側の弧。
            const myEngine::Vector3 center = world_.resources.player_->GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.35f};
            const float radius = world_.presentation.playerNeonBillboardRadius_;
            auto queueSegmentedArc = [&](float arcRadius, float centerAngle, float span, int segments, float ratio,
                                         const myEngine::Vector4& lit, float thickness, int grayFrom = 1 << 30) {
                const float step = span / static_cast<float>(segments);
                const int litSegments =
                    static_cast<int>(std::ceil((std::clamp)(ratio, 0.0f, 1.0f) * static_cast<float>(segments) - 0.001f));
                for (int i = 0; i < segments; ++i) {
                    const float angle = centerAngle - span * 0.5f + step * (static_cast<float>(i) + 0.5f);
                    const myEngine::Vector3 radial = cameraRight * std::sin(angle) - cameraUp * std::cos(angle);
                    const myEngine::Vector3 tangent = cameraRight * std::cos(angle) + cameraUp * std::sin(angle);
                    const myEngine::Vector3 middle = center + radial * arcRadius;
                    const float half = arcRadius * step * 0.36f;
                    const bool on = i < litSegments;
                    // grayFrom 番目からは灰色（機体の遊び方の傷：治すまで戻らない分）。
                    const myEngine::Vector4 segmentColor = i >= grayFrom ? myEngine::Vector4{0.55f, 0.55f, 0.6f, 0.9f}
                                                           : on          ? lit
                                                                         : myEngine::Vector4{lit.x * 0.18f, lit.y * 0.18f, lit.z * 0.18f, 0.45f};
                    world_.resources.neonGridRenderer_->QueueLine(middle - tangent * half, middle + tangent * half, thickness,
                                                                  segmentColor);
                }
            };
            const float hpRatio = static_cast<float>(world_.resources.player_->GetHp()) /
                                  static_cast<float>((std::max)(1, world_.resources.player_->GetMaxHp()));
            myEngine::Vector4 hpColor = world_.presentation.playerGridColor_;
            hpColor = lerpColor({hpColor.x * 1.25f, hpColor.y * 1.25f, hpColor.z * 1.25f, 1.0f}, {1.9f, 0.35f, 0.25f, 1.0f},
                                hpRatio < 0.3f ? 0.75f : 0.0f);
            // 機体の遊び方（Q のゲージを出している間）：残りに応じて緑 → 黄 → 赤へ変える（計画書 p4 の K5）。
            // 遠征の機体（計画書 p5 の H3）でも同じ（Q のゲージを出しているのは機体のときだけ）。
            if ((world_.run.IsSurvivorRun() || world_.run.IsExpeditionRun()) && world_.presentation.heroUltimateRatio_ >= 0.0f) {
                const myEngine::Vector4 green{0.45f, 1.9f, 0.7f, 1.0f}, yellow{1.9f, 1.6f, 0.35f, 1.0f}, red{1.9f, 0.3f, 0.22f, 1.0f};
                hpColor = hpRatio > 0.5f ? lerpColor(yellow, green, (hpRatio - 0.5f) * 2.0f)
                                         : lerpColor(red, yellow, (std::max)(0.0f, hpRatio - 0.15f) / 0.35f);
            }
            const float woundRatio = static_cast<float>(world_.resources.player_->GetSurvivorWound()) /
                                     static_cast<float>((std::max)(1, world_.resources.player_->GetMaxHp()));
            const int woundSegments = woundRatio > 0.0f ? static_cast<int>(std::ceil(woundRatio * 12.0f - 0.001f)) : 0;
            // 無限の場の HUD（計画書 p9 の H4）は、弧の代わりに自機の下のバーで出す。
            if (world_.presentation.runNeonLook_.playerHpArc) {
                queueSegmentedArc(radius * 1.55f, 0.0f, 2.05f, 12, hpRatio, hpColor, radius * 0.30f, 12 - woundSegments);
            }
            // シールドはHPの弧のすぐ外側に、細い水色の弧として重ねる（試作のモードだけ）。
            const float shieldMax = world_.resources.player_->GetShieldMax();
            if (shieldMax > 0.0f) {
                queueSegmentedArc(radius * 1.82f, 0.0f, 2.05f, 12, world_.resources.player_->GetShield() / shieldMax,
                                  {0.55f, 1.35f, 1.95f, 1.0f}, radius * 0.13f);
            }
            // スタミナはシールドと同じ場所に、細い黄緑の弧として出す（尽きて張れない間は赤）。
            if (world_.presentation.runNeonLook_.playerStaminaArcs && (world_.run.IsSurvivorRun() || world_.run.IsExpeditionRun()) &&
                world_.presentation.playerStaminaRatio_ >= 0.0f) {
                const myEngine::Vector4 staminaColor = world_.presentation.playerStaminaExhausted_ ? myEngine::Vector4{1.9f, 0.3f, 0.25f, 1.0f}
                                                                                                    : myEngine::Vector4{0.85f, 1.8f, 0.55f, 1.0f};
                queueSegmentedArc(radius * 1.82f, 0.0f, 2.05f, 12, world_.presentation.playerStaminaRatio_, staminaColor, radius * 0.13f);
            }
            // 機体の技（計画書 p4 の K0）：本体の上側に、左から右クリック・Shift・E の短い弧（使えると水色で全部光る）と、
            // その外側に Q のゲージの弧（満タンで金色に脈打つ）。
            if (world_.run.IsSurvivorRun() || (world_.run.IsExpeditionRun() && world_.presentation.heroUltimateRatio_ >= 0.0f)) {
                static constexpr std::array<float, 3> kAbilityAngles{3.14159265f + 0.78f, 3.14159265f, 3.14159265f - 0.78f};
                for (size_t i = 0; i < kAbilityAngles.size(); ++i) {
                    const float ready = world_.presentation.heroAbilityReady_[i];
                    if (ready < 0.0f) {
                        continue;
                    }
                    const myEngine::Vector4 lit = ready >= 1.0f ? myEngine::Vector4{0.45f, 1.55f, 2.0f, 1.0f} : myEngine::Vector4{0.95f, 0.95f, 1.05f, 0.85f};
                    queueSegmentedArc(radius * 1.55f, kAbilityAngles[i], 0.62f, 4, ready, lit, radius * 0.22f);
                }
                const float ultimate = world_.presentation.heroUltimateRatio_;
                if (ultimate >= 0.0f && world_.presentation.runNeonLook_.playerUltimateArc) {
                    const float glow = ultimate >= 1.0f ? world_.presentation.heroUltimateGlow_ : 0.75f;
                    const myEngine::Vector4 lit{2.2f * glow, 1.6f * glow, 0.35f * glow, 1.0f};
                    queueSegmentedArc(radius * 1.82f, 3.14159265f, 2.05f, 16, ultimate, lit, radius * (ultimate >= 1.0f ? 0.18f : 0.13f));
                }
            }
            // 熱は主砲のまわりの輪。真上から時計回りに、熱の割合だけ光る。オーバーヒートの間は赤く点滅する。
            const PlayerHeat& heat = world_.resources.player_->GetHeat();
            if (heat.IsEnabled() && (heat.IsOverheated() || heat.GetRatio() > 0.01f)) {
                constexpr int kHeatSegments = 32;
                const float ratio = (std::clamp)(heat.GetRatio(), 0.0f, 1.0f);
                // 本体の白い輪（半径1倍）とHP・スタミナの弧（内側が約1.4倍）の間に置く。
                const float ringRadius = radius * 1.27f;
                myEngine::Vector4 lit = lerpColor({2.2f, 1.25f, 0.25f, 1.0f}, {2.4f, 0.35f, 0.18f, 1.0f}, ratio * ratio);
                if (heat.IsOverheated()) {
                    const float blink = 0.5f + 0.5f * std::sin(ratio * 40.0f);
                    lit = {2.0f, 0.30f, 0.22f, 0.45f + 0.55f * blink};
                }
                const float step = 6.2831853f / static_cast<float>(kHeatSegments);
                for (int i = 0; i < kHeatSegments; ++i) {
                    const bool on = (static_cast<float>(i) + 0.5f) / static_cast<float>(kHeatSegments) < ratio;
                    // 角度0を真上にし、時計回りに進める。
                    const float angle = 3.14159265f - step * (static_cast<float>(i) + 0.5f);
                    const myEngine::Vector3 radial = cameraRight * std::sin(angle) - cameraUp * std::cos(angle);
                    const myEngine::Vector3 tangent = cameraRight * std::cos(angle) + cameraUp * std::sin(angle);
                    const myEngine::Vector3 middle = center + radial * ringRadius;
                    const float half = ringRadius * step * 0.40f;
                    const myEngine::Vector4 color = on ? lit : myEngine::Vector4{0.55f, 0.34f, 0.12f, 0.40f};
                    world_.resources.neonGridRenderer_->QueueLine(middle - tangent * half, middle + tangent * half,
                                                                  on ? radius * 0.12f : radius * 0.06f, color);
                }
            }
            if (world_.combat.showPlayerStaminaBar_ && world_.presentation.runNeonLook_.playerStaminaArcs) {
                const Player::PlayerStats& stats = world_.resources.player_->GetStats();
                const float staminaRatio = stats.maxStamina > 0.0f ? stats.stamina / stats.maxStamina : 0.0f;
                queueSegmentedArc(radius * 1.52f, 3.14159265f, 1.15f, 6, staminaRatio, {1.75f, 1.45f, 0.35f, 1.0f}, radius * 0.20f);
            }
        }
    }
    if (!world_.bossPresentation->UseNeonBossVisual() && !world_.bossPresentation->UsesBossTank() && world_.presentation.bossNeonRenderMode_ == 1 &&
        world_.resources.enemy_ &&
        (world_.gameplayQueries->IsRunRivalActive() && !world_.resources.enemy_->IsDead())) {
        const float feedback = world_.resources.enemy_->GetDamageFeedbackRatio();
        const float impact = feedback * feedback;
        const myEngine::Vector4 color =
            lerpColor(world_.presentation.enemyGridColor_, {1.8f, 1.8f, 1.8f, world_.presentation.enemyGridColor_.w},
                      (std::min)(1.0f, impact * 0.95f));
        Player::NeonBodyLayout bossBody{};
        bossBody.outlineColor = color;
        Player::NeonBarrelLayout bossBarrel{};
        bossBarrel.offset = {world_.presentation.bossNeonBarrelForwardOffset_, world_.presentation.bossNeonBarrelSideOffset_, 0.0f};
        bossBarrel.scale = {world_.presentation.bossNeonBarrelLengthScale_, world_.presentation.bossNeonBarrelWidthScale_,
                            world_.presentation.bossNeonBarrelWidthScale_};
        bossBarrel.angleRad = world_.presentation.bossNeonBarrelAngleDeg_ * 3.1415926535f / 180.0f;
        bossBarrel.fireGroup = -1;
        bossBarrel.outlineColor = color;
        const std::vector<Player::NeonBarrelLayout> bossBarrels = {bossBarrel};
        queueTankBillboard(
            world_.resources.enemy_->GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.35f}, world_.resources.enemy_->GetAimDirection(),
            world_.presentation.bossNeonBillboardRadius_ * (1.0f + impact * 0.07f), world_.presentation.actorNeonBillboardLineWidth_, color,
            &bossBody, &bossBarrels, false, false, world_.presentation.bossNeonEmission_);
    }
    if (world_.run.UsesPrototypeRules() && world_.resources.player_ && world_.presentation.playerNeonRenderMode_ == 1) {
        for (PlayerDrone* drone : world_.resources.player_->GetDronePtrs()) {
            if (!drone || !drone->IsVisualVisible()) {
                continue;
            }
            constexpr float radius = 0.78f;
            const myEngine::Vector3 center = drone->GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.35f};
            const myEngine::Vector4 color{0.24f, 1.0f, 0.78f, 0.95f};
            Player::NeonBodyLayout droneBody{};
            droneBody.outlineColor = color;
            Player::NeonBarrelLayout droneBarrel{};
            droneBarrel.offset = {0.86f, 0.0f, 0.0f};
            droneBarrel.scale = {0.72f, 0.18f, 0.18f};
            droneBarrel.fireGroup = -1;
            droneBarrel.outlineColor = color;
            droneBarrel.muzzleFlashRatio = drone->GetNeonMuzzleFlashRatio();
            const std::vector<Player::NeonBarrelLayout> droneBarrels{droneBarrel};
            queueTankBillboard(center, drone->GetAimDirection(), radius, world_.presentation.actorNeonBillboardLineWidth_ * 0.75f, color,
                               &droneBody, &droneBarrels, false, true, world_.presentation.playerNeonEmission_);
            // 大きな光る円盤を描かずに、短い推進の筋で動きを伝える。
            const myEngine::Vector3 motion = drone->GetMove();
            const float speed = myEngine::Length(motion);
            if (drawBarrels && speed > 0.03f) {
                const myEngine::Vector3 backward = motion / speed;
                world_.resources.neonGridRenderer_->QueueLine(center - backward * radius,
                                                              center - backward * (radius + (std::min)(0.9f, speed * 3.0f)), 0.055f,
                                                              {0.20f, 0.88f, 1.1f, 0.24f});
            }
        }
    }
}

namespace {
/// @brief 被弾した瞬間に白へ寄せ、明るさを掛けた色（前の自機と同じ割合）。
myEngine::Vector4 TankColor(const myEngine::Vector4& base, float feedback, float brightness)
{
    const float white = feedback * feedback * 0.75f;
    auto toWhite = [&](float value) {
        return (value + (1.2f - value) * white) * brightness;
    };
    return {toWhite(base.x), toWhite(base.y), toWhite(base.z), 1.0f};
}

/// @brief 向きのベクトルから角度。向きが無ければ fallback。
float AngleOf(const myEngine::Vector3& direction, float fallback)
{
    return myEngine::Length(direction) < 0.001f ? fallback : std::atan2(direction.y, direction.x);
}
} // namespace

void ActorNeonRenderer::DrawPlayerTank(const myEngine::Vector3& cameraForward, const myEngine::Matrix4x4& viewProjection, bool noDepth, bool overlay)
{
    const auto& look = world_.presentation.runNeonLook_;
    if (!world_.resources.neonGridRenderer_ || !world_.resources.player_ || world_.resources.player_->IsDead() || !look.playerTank ||
        world_.presentation.playerNeonRenderMode_ != 1) {
        return;
    }
    const auto& player = *world_.resources.player_;
    const float feedback = player.GetDamageFeedbackRatio();
    TankDraw tank;
    tank.center = player.GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.35f};
    tank.scale = look.tankScale * (1.0f + std::sin(feedback * 3.14159265f) * 0.10f);
    tank.color = TankColor(look.tankColor, feedback, look.tankBrightness);
    // ダッシュ中は薄くする。
    if (player.IsDashing()) {
        tank.color.w *= world_.presentation.playerDashCurrentAlpha_;
    }
    tank.aim = AngleOf(player.GetDirection(), -1.5707963f);
    tank.hull = look.tankHullAngle;
    tank.treadLeft = look.tankTreadLeft;
    tank.treadRight = look.tankTreadRight;
    tank.speed = look.tankSpeed;
    tank.barrels = player.GetNeonBarrelLayouts();
    DrawTank(tank, cameraForward, viewProjection, noDepth, overlay, true);
}

void ActorNeonRenderer::DrawBossTank(const myEngine::Vector3& cameraForward, const myEngine::Matrix4x4& viewProjection, bool noDepth, bool overlay)
{
    const auto& look = world_.presentation.runNeonLook_;
    if (!world_.resources.neonGridRenderer_ || !world_.bossPresentation->UsesBossTank() || !world_.resources.enemy_ ||
        world_.gameplayQueries->IsTutorialCombatSuppressed()) {
        return;
    }
    const auto& boss = *world_.resources.enemy_;
    float feedback = boss.GetDamageFeedbackRatio();
    float fade = 1.0f;
    if (!world_.gameplayQueries->IsRunRivalActive() || boss.IsDead()) {
        // 倒れた後は、撃破の演出の間だけ、白く光らせてから薄くして消す。
        const float progress = world_.survivorRunController->RivalDefeatProgress();
        if (progress < 0.0f) {
            return;
        }
        feedback = 1.0f;
        fade = 1.0f - progress;
    } else if (const float intro = world_.survivorRunController->RivalIntroProgress(); intro >= 0.0f) {
        // 登場：白く光った姿で現れ（最初の3割で濃くなる）、赤へ戻っていく。
        feedback = (std::max)(feedback, 1.0f - intro);
        fade = (std::min)(1.0f, intro / 0.3f);
    }
    TankDraw tank;
    tank.center = boss.GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.35f};
    tank.scale = look.tankScale * look.bossTankScale * (1.0f + std::sin(feedback * 3.14159265f) * 0.10f);
    tank.color = TankColor(look.bossTankColor, feedback, look.bossTankBrightness);
    tank.color.w *= fade;
    tank.aim = AngleOf(boss.GetAimDirection(), look.bossHullAngle);
    tank.hull = look.bossHullAngle;
    tank.treadLeft = look.bossTreadLeft;
    tank.treadRight = look.bossTreadRight;
    tank.speed = look.bossSpeed;
    tank.barrels = {Player::NeonBarrelLayout{}};
    DrawTank(tank, cameraForward, viewProjection, noDepth, overlay, false);
}

void ActorNeonRenderer::DrawTank(const TankDraw& tank, const myEngine::Vector3& cameraForward, const myEngine::Matrix4x4& viewProjection, bool noDepth,
                                 bool overlay, bool playerSwap)
{
    const auto& look = world_.presentation.runNeonLook_;
    auto& renderer = *world_.resources.neonGridRenderer_;
    const playertank::Shape& shape = playertank::Get();
    const float scale = tank.scale;
    const myEngine::Vector4 color = tank.color;
    const myEngine::Vector3 center = tank.center;
    const float aim = tank.aim;
    const float hull = tank.hull;
    auto place = [&](float x, float y, float angle) {
        const float c = std::cos(angle) * scale, s = std::sin(angle) * scale;
        return center + myEngine::Vector3{x * c - y * s, x * s + y * c, 0.0f};
    };
    // 光り方は敵の管と同じ（芯・にじみ・先に描く近いにじみ）。
    myEngine::NeonContourStyle style = myEngine::ActorNeonContourStyle();
    if (look.enemyCoreWhite >= 0.0f) {
        style.coreWhiteMix = look.enemyCoreWhite;
        style.coreIntensity = look.enemyCoreIntensity;
        style.haloIntensity = look.enemyHaloIntensity;
        style.haloWidthScale = look.enemyHaloWidth;
    }
    const float nearGlow = look.nearGlow * look.tankNearGlow;
    // もう一度重ねるときはブルームが掛からないので、その分だけ芯を明るくする。
    if (overlay) {
        style.coreIntensity *= 1.5f;
        style.shoulderIntensity *= 1.5f;
    }
    myEngine::NeonContourStyle glow = myEngine::ActorNeonContourStyle();
    glow.coreWidthRatio = 0.08f;
    glow.coreIntensity = nearGlow;
    glow.coreWhiteMix = 0.0f;
    glow.shoulderIntensity = nearGlow * 0.42f;
    glow.haloWidthScale = 1.4f;
    glow.haloIntensity = nearGlow * 0.3f;
    glow.haloAlpha = 0.4f;
    const float glowWidth = look.nearGlowRadius / 0.7f;
    const float peak = (std::max)({color.x, color.y, color.z, 0.0001f});
    const myEngine::Vector4 glowColor{peak * std::pow(color.x / peak, 1.7f), peak * std::pow(color.y / peak, 1.7f),
                                      peak * std::pow(color.z / peak, 1.7f), color.w};
    const float width = world_.presentation.expEnemyNeonLineWidth_ * look.enemyLine * look.tankLine;

    uint32_t start = renderer.GetVertexCount();
    bool firstFill = true;
    auto flushLines = [&]() {
        renderer.DrawRange(start, renderer.GetVertexCount() - start, viewProjection, noDepth);
        start = renderer.GetVertexCount();
    };
    auto fill = [&](const std::vector<myEngine::Vector3>& points) {
        flushLines();
        renderer.SetBodyShadingEye(nullptr);
        // 光の上に重ねるときは、いちばん下の面だけ少し透かし、縁をぼかす（四角い板に見えないように）。
        const bool plate = overlay && firstFill;
        const float dark = plate ? look.tankPlate * color.w : color.w;
        renderer.QueueBeveledPolygonFill(points.data(), static_cast<uint32_t>(points.size()), {0.0f, 0.0f, 0.0f, dark}, {0.0f, 0.0f, 0.0f, 0.0f},
                                         {0.0f, 1.0f, 0.0f});
        if (plate && look.tankPlateFeather > 0.0f) {
            // 角の向きは両隣の辺の外向きの法線の平均にする（中心から外へ伸ばすと、角が黒く尖る）。
            const size_t count = points.size();
            float area = 0.0f;
            for (size_t i = 0; i < count; ++i) {
                const myEngine::Vector3 &a = points[i], &b = points[(i + 1) % count];
                area += a.x * b.y - b.x * a.y;
            }
            const float side = area >= 0.0f ? 1.0f : -1.0f;
            auto normal = [&](size_t i) {
                const myEngine::Vector3 edge = points[(i + 1) % count] - points[i];
                return myEngine::NormalizeOr(myEngine::Vector3{edge.y * side, -edge.x * side, 0.0f}, myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.0001f);
            };
            auto spread = [&](size_t i) {
                const myEngine::Vector3 n = normal((i + count - 1) % count) + normal(i);
                return points[i] + myEngine::NormalizeOr(n, myEngine::Vector3{1.0f, 0.0f, 0.0f}, 0.0001f) * (look.tankPlateFeather * scale);
            };
            for (size_t i = 0; i < count; ++i) {
                const size_t next = (i + 1) % count;
                renderer.QueueGradientQuad(points[i], points[next], spread(i), spread(next), {0.0f, 0.0f, 0.0f, dark}, {0.0f, 0.0f, 0.0f, 0.0f});
            }
        }
        firstFill = false;
        renderer.DrawRangeSolid(start, renderer.GetVertexCount() - start, viewProjection);
        start = renderer.GetVertexCount();
    };
    auto line = [&](const myEngine::Vector3& a, const myEngine::Vector3& b, float widthScale, float alpha) {
        myEngine::Vector4 lit = color, halo = glowColor;
        lit.w *= alpha;
        halo.w *= alpha;
        if (nearGlow > 0.0f) {
            renderer.QueueContourLine(a, b, glowWidth, halo, cameraForward, glow);
        }
        renderer.QueueContourLine(a, b, width * widthScale, lit, cameraForward, style);
    };
    std::vector<myEngine::Vector3> points;
    auto outline = [&](const std::vector<myEngine::Vector2>& from, float angle) {
        points.clear();
        for (const myEngine::Vector2& point : from) {
            points.push_back(place(point.x, point.y, angle));
        }
    };
    auto drawTreads = [&]() {
        const auto& treads = shape.treads;
        const float loop = treads.half * 2.0f;
        for (int side = -1; side <= 1; side += 2) {
            const float y = treads.side * static_cast<float>(side);
            line(place(-treads.half, y, hull), place(treads.half, y, hull), 0.55f, treads.rail);
            // 流れる光：速いほど明るい（止まっていても淡く見える）。+y が左の履帯。光は進む向きと逆へ流れる。
            const float offset = side > 0 ? tank.treadLeft : tank.treadRight;
            const float alpha = 0.45f + (std::min)(0.55f, tank.speed * 0.13f);
            for (int i = 0; i < treads.links; ++i) {
                float u = std::fmod(static_cast<float>(i) * loop / static_cast<float>(treads.links) - offset, loop);
                u = (u < 0.0f ? u + loop : u) - treads.half;
                const float from = (std::max)(-treads.half, u - treads.length * 0.5f), to = (std::min)(treads.half, u + treads.length * 0.5f);
                line(place(from, y, hull), place(to, y, hull), treads.line, alpha);
            }
        }
    };
    auto drawBarrels = [&]() {
        const auto& barrel = shape.barrel;
        for (const Player::NeonBarrelLayout& layout : tank.barrels) {
            if (layout.isMelee) {
                continue;
            }
            const float angle = aim + layout.angleRad;
            const float from = barrel.from - layout.recoilOffset, to = barrel.to - layout.recoilOffset, shift = layout.offset.y;
            points = {place(from, shift - barrel.halfBase, angle), place(to, shift - barrel.halfTip, angle),
                      place(to, shift + barrel.halfTip, angle), place(from, shift + barrel.halfBase, angle)};
            fill(points);
            line(points[0], points[1], barrel.line, 1.0f);
            line(points[3], points[2], barrel.line, 1.0f);
            // 撃った瞬間の短い光の筋。
            const float flash = (std::clamp)(layout.muzzleFlashRatio, 0.0f, 1.0f);
            if (flash > 0.05f) {
                const myEngine::Vector3 muzzle = place(to + 0.05f, shift, angle);
                line(muzzle, place(to + 0.05f + flash * 0.5f, shift, angle), 0.9f, flash);
                line(muzzle, place(to + 0.05f + flash * 0.3f, shift + 0.25f, angle), 0.9f, flash);
                line(muzzle, place(to + 0.05f + flash * 0.3f, shift - 0.25f, angle), 0.9f, flash);
            }
        }
    };

    // 武器の切り替えの間は、線をディゾルブで消して（現して）いく（自機だけ）。
    if (playerSwap) {
        BeginPlayerSwapDissolve({1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
    }
    bool treadsDrawn = false, barrelsDrawn = false;
    for (const playertank::Part& part : shape.parts) {
        // 砲身は車体の上・砲塔の下に入れる。
        if (part.aims && !barrelsDrawn) {
            drawBarrels();
            barrelsDrawn = true;
        }
        const float angle = part.aims ? aim : hull;
        outline(part.bottom, angle);
        fill(points);
        if (!treadsDrawn) {
            drawTreads();
            treadsDrawn = true;
        }
        if (part.line > 0.0f) {
            outline(part.top, angle);
            const auto count = static_cast<uint32_t>(points.size());
            if (nearGlow > 0.0f) {
                renderer.QueueContourPolygon(points.data(), count, glowWidth, glowColor, cameraForward, glow);
            }
            renderer.QueueContourPolygon(points.data(), count, width * part.line, color, cameraForward, style);
        }
    }
    if (!barrelsDrawn) {
        drawBarrels();
    }
    renderer.EndLineDissolve();
    flushLines();
}

void ActorNeonRenderer::BeginPlayerSwapDissolve(const myEngine::Vector3& cameraRight, const myEngine::Vector3& cameraUp)
{
    const float swapDissolve = world_.presentation.playerSwapDissolve_;
    if (swapDissolve <= 0.0f || !world_.resources.player_) {
        return;
    }
    const float radius = world_.presentation.playerNeonBillboardRadius_;
    myEngine::NeonGridRenderer::LineDissolve dissolve{};
    dissolve.origin = world_.resources.player_->GetWorldPosition();
    dissolve.direction = myEngine::Normalize(cameraRight - cameraUp);
    dissolve.extent = radius * 1.7f;
    dissolve.progress = swapDissolve;
    dissolve.pieceLength = radius * 0.16f;
    dissolve.edgeColor = world_.presentation.playerSwapDissolveColor_;
    world_.resources.neonGridRenderer_->BeginLineDissolve(dissolve);
}

void ActorNeonRenderer::DrawActorNeonBodyFillPass(bool restoreOutlines, BodySet bodies)
{
    const bool drawRound = bodies != BodySet::Enemies;
    const bool drawEnemies = bodies != BodySet::RoundActors;
    if (!world_.resources.neonGridRenderer_ || !world_.presentation.fillActorNeonBodies_) {
        return;
    }

    const myEngine::Matrix4x4 viewMatrix = myEngine::Object3dCommon::GetInstance()->GetIsDebugCamera()
                                               ? world_.resources.debugCamera->GetViewMatrix()
                                               : world_.resources.camera->GetViewMatrix();
    const myEngine::Matrix4x4 cameraWorld = myEngine::Inverse(viewMatrix);
    const myEngine::Vector3 cameraRight = myEngine::Normalize({cameraWorld.m[0][0], cameraWorld.m[0][1], cameraWorld.m[0][2]});
    const myEngine::Vector3 cameraUp = myEngine::Normalize({cameraWorld.m[1][0], cameraWorld.m[1][1], cameraWorld.m[1][2]});
    const myEngine::Matrix4x4 vp = myEngine::Object3dCommon::GetInstance()->GetIsDebugCamera()
                                       ? world_.resources.debugCamera->GetViewProjectionMatrix()
                                       : world_.resources.camera->GetViewProjectionMatrix();

    auto directionToRotation = [&](const myEngine::Vector3& worldDirection) {
        myEngine::Vector3 direction = worldDirection;
        if (myEngine::Length(direction) < 0.001f) {
            direction = {0.0f, -1.0f, 0.0f};
        }
        direction = myEngine::Normalize(direction);
        return std::atan2(myEngine::Dot(direction, cameraRight), -myEngine::Dot(direction, cameraUp));
    };
    // このパスの本体は、現在の視点から照らされた光沢のある黒い立体になる。
    const myEngine::Vector3 eye{cameraWorld.m[3][0], cameraWorld.m[3][1], cameraWorld.m[3][2]};
    world_.resources.neonGridRenderer_->SetBodyShadingEye(&eye);
    auto queueRoundBody = [&](const myEngine::Vector3& center, float radius, const myEngine::Vector4& tint) {
        constexpr int kSegments = 32;
        myEngine::Vector3 points[kSegments]{};
        for (int i = 0; i < kSegments; ++i) {
            const float angle = 6.28318530718f * static_cast<float>(i) / static_cast<float>(kSegments);
            points[i] = center + cameraRight * (std::cos(angle) * radius) + cameraUp * (std::sin(angle) * radius);
        }
        world_.resources.neonGridRenderer_->QueueBeveledPolygonFill(points, kSegments, world_.presentation.actorNeonBodyFillColor_, tint,
                                                                    myEngine::Normalize(cameraUp - cameraRight * 0.5f));
    };
    // ネオンの砲身の輪郭の下に黒い砲のブロックを置く（配置計算は輪郭パスと同じ）。
    auto queueBarrelBlocks = [&](const myEngine::Vector3& center, const myEngine::Vector3& direction, float radius,
                                 const std::vector<Player::NeonBarrelLayout>& layouts, const myEngine::Vector4& tint) {
        myEngine::Vector3 mainDirection =
            myEngine::Length(direction) < 0.001f ? myEngine::Vector3{0.0f, -1.0f, 0.0f} : myEngine::Normalize(direction);
        const float mainRotation = directionToRotation(mainDirection);
        const myEngine::Vector3 mainForward = cameraRight * std::sin(mainRotation) + cameraUp * -std::cos(mainRotation);
        const myEngine::Vector3 mainRight = cameraRight * std::cos(mainRotation) + cameraUp * std::sin(mainRotation);
        for (const Player::NeonBarrelLayout& layout : layouts) {
            if (layout.isMelee) {
                continue;
            }
            const float c = std::cos(layout.angleRad), s = std::sin(layout.angleRad);
            const myEngine::Vector3 barrelDirection = myEngine::Normalize(
                myEngine::Vector3{mainDirection.x * c - mainDirection.y * s, mainDirection.x * s + mainDirection.y * c, 0.0f});
            const float barrelRotation = directionToRotation(barrelDirection);
            const myEngine::Vector3 barrelForward = cameraRight * std::sin(barrelRotation) + cameraUp * -std::cos(barrelRotation);
            const myEngine::Vector3 barrelRight = cameraRight * std::cos(barrelRotation) + cameraUp * std::sin(barrelRotation);
            const myEngine::Vector3 barrelCenter = center + mainForward * ((layout.offset.x - layout.recoilOffset) * radius) +
                                                   mainRight * (layout.offset.y * radius) + myEngine::Vector3{0.0f, 0.0f, layout.offset.z};
            float length = (std::max)(radius * 0.28f, layout.scale.x * radius * 0.72f);
            float half = layout.scale.y * radius * 0.75f;
            if (layout.shape == BarrelShape::Heavy) {
                length *= 1.12f;
                half *= 1.45f;
            } else if (layout.shape == BarrelShape::Short) {
                length *= 0.58f;
                half *= 1.08f;
            } else if (layout.shape == BarrelShape::Wide) {
                length *= 0.86f;
                half *= 1.80f;
            }
            const myEngine::Vector3 base = barrelCenter - barrelForward * (length * 0.20f);
            const myEngine::Vector3 tip = barrelCenter + barrelForward * (length * 0.80f);
            world_.resources.neonGridRenderer_->QueueShadedBox(base, tip, barrelRight, half * 0.92f, radius * 0.34f,
                                                               world_.presentation.actorNeonBodyFillColor_, tint);
        }
    };
    auto queueBodyFill = [&](const myEngine::Vector3& center, const myEngine::Vector3& direction, float radius,
                             const Player::NeonBodyLayout& body, const myEngine::Vector4& fillColor) {
        constexpr float kTwoPi = 6.28318530718f;
        const float mainRotation = directionToRotation(direction);
        int segments = 32;
        float rotation = mainRotation;
        switch (body.shape) {
        case Player::BodyShape::Box:
            segments = 4;
            rotation = mainRotation + kTwoPi * 0.125f;
            break;
        case Player::BodyShape::Triangle:
            segments = 3;
            rotation = mainRotation - kTwoPi * 0.25f;
            break;
        case Player::BodyShape::Pentagon:
            segments = 5;
            rotation = mainRotation - kTwoPi * 0.25f;
            break;
        case Player::BodyShape::Circle:
        default:
            segments = 32;
            break;
        }
        myEngine::Vector3 points[32]{};
        for (int i = 0; i < segments; ++i) {
            const float angle = rotation + kTwoPi * i / segments;
            points[i] =
                center + cameraRight * (std::cos(angle) * radius * body.scale.x) + cameraUp * (std::sin(angle) * radius * body.scale.y);
        }
        const myEngine::Vector4 tint = body.outlineColor.w > 0.001f ? body.outlineColor : world_.presentation.playerGridColor_;
        world_.resources.neonGridRenderer_->QueueBeveledPolygonFill(points, segments, fillColor, tint,
                                                                    myEngine::Normalize(cameraUp - cameraRight * 0.5f));
    };

    const uint32_t fillStart = world_.resources.neonGridRenderer_->GetVertexCount();
    // Bloomをかけた線のキャプチャの後にシーンへ描く。丸い本体はリングの内側に収まり、
    // リングの内側のハローを覆うので、黒い球として見える。
    const float roundBodyScale = bodies == BodySet::RoundActors ? 0.86f / 0.96f : 1.0f;
    if (drawRound && world_.presentation.playerNeonRenderMode_ == 1 && world_.resources.player_ && !world_.resources.player_->IsDead() &&
        !world_.presentation.runNeonLook_.playerTank) {
        const float feedback = world_.resources.player_->GetDamageFeedbackRatio();
        const float pulse = std::sin(feedback * 3.14159265f) * 0.10f;
        // 中の機体（砲のブロックと本体の塗り）も、輪郭と同じディゾルブで消して（現して）いく。
        BeginPlayerSwapDissolve(cameraRight, cameraUp);
        queueBarrelBlocks(world_.resources.player_->GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.345f},
                          world_.resources.player_->GetDirection(), world_.presentation.playerNeonBillboardRadius_ * (1.0f + pulse),
                          world_.resources.player_->GetNeonBarrelLayouts(), world_.presentation.playerGridColor_);
        queueBodyFill(world_.resources.player_->GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.345f},
                      world_.resources.player_->GetDirection(),
                      world_.presentation.playerNeonBillboardRadius_ * (1.0f + pulse) * 0.96f * roundBodyScale,
                      world_.resources.player_->GetNeonBodyLayout(), world_.presentation.actorNeonBodyFillColor_);
        world_.resources.neonGridRenderer_->EndLineDissolve();
    }
    if (drawRound && !world_.bossPresentation->UseNeonBossVisual() && !world_.bossPresentation->UsesBossTank() &&
        world_.presentation.bossNeonRenderMode_ == 1 &&
        world_.resources.enemy_ && (world_.gameplayQueries->IsRunRivalActive() && !world_.resources.enemy_->IsDead())) {
        const float feedback = world_.resources.enemy_->GetDamageFeedbackRatio();
        const float impact = feedback * feedback;
        queueRoundBody(world_.resources.enemy_->GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.345f},
                       world_.presentation.bossNeonBillboardRadius_ * (1.0f + impact * 0.07f) * 0.96f * roundBodyScale,
                       world_.presentation.enemyGridColor_);
    }
    if (drawRound && world_.run.UsesPrototypeRules() && world_.resources.player_ && world_.presentation.playerNeonRenderMode_ == 1) {
        for (PlayerDrone* drone : world_.resources.player_->GetDronePtrs()) {
            if (!drone || !drone->IsVisualVisible()) {
                continue;
            }
            queueRoundBody(drone->GetWorldPosition() + myEngine::Vector3{0.0f, 0.0f, 0.345f}, 0.78f * 0.96f * roundBodyScale,
                           {0.24f, 1.0f, 0.78f, 0.95f});
        }
    }
    if (drawEnemies && world_.resources.enemyManager_ && world_.presentation.expEnemyNeonRenderMode_ == 1) {
        const bool flatBody = world_.presentation.runNeonLook_.enemyFlatBody;
        const myEngine::Vector3 cameraForward = myEngine::Cross(cameraRight, cameraUp);
        for (ExpEnemy* enemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
            if (!enemy || enemy->IsDead() || !enemy->IsShapeNeonRenderTarget() ||
                !world_.resourceNeonRenderer->IsNearCamera2D(enemy->GetWorldPosition(), 38.0f, 24.0f, 3.0f)) {
                continue;
            }
            if (enemy->IsExpeditionCombatRole()) {
                // 遠征の増援で現れる戦闘員は、塗りも線と同じディゾルブで現す。
                const bool dissolving = enemy->GetWarpDissolve() > 0.0f;
                if (dissolving) {
                    myEngine::NeonGridRenderer::LineDissolve dissolve{};
                    dissolve.origin = enemy->GetWorldPosition();
                    dissolve.direction = myEngine::Normalize(cameraRight - cameraUp);
                    dissolve.extent = (std::max)(0.8f, enemy->GetRadius()) * 2.0f;
                    dissolve.progress = enemy->GetWarpDissolve();
                    dissolve.pieceLength = (std::max)(0.05f, enemy->GetRadius() * 0.3f);
                    dissolve.edgeColor = {1.9f, 0.5f, 1.9f, 1.0f};
                    world_.resources.neonGridRenderer_->BeginLineDissolve(dissolve);
                }
                enemy->QueueCombatVisuals(*world_.resources.neonGridRenderer_, cameraRight, cameraUp, cameraForward,
                                          world_.presentation.expEnemyNeonLineWidth_, true);
                if (dissolving) {
                    world_.resources.neonGridRenderer_->EndLineDissolve();
                }
                continue;
            }
            const auto type = enemy->GetType();
            const int sides = type == ExpEnemyType::Triangle   ? 3
                              : type == ExpEnemyType::Pentagon ? 5
                              : type == ExpEnemyType::Shooter  ? 20
                                                               : 4;
            const float size = type == ExpEnemyType::Triangle   ? world_.presentation.expEnemyNeonTriangleRadius_
                               : type == ExpEnemyType::Pentagon ? world_.presentation.expEnemyNeonPentagonRadius_
                               : type == ExpEnemyType::Shooter  ? world_.presentation.expEnemyNeonShooterRadius_
                                                                : world_.presentation.expEnemyNeonSquareSize_ * 0.70710678f;
            const myEngine::Vector3 visual = enemy->GetVisualScale();
            const float scale = (std::max)({visual.x, visual.y, visual.z});
            const float rotation = enemy->GetVisualRotation() + (sides == 4 ? 0.78539816f : -1.57079633f);
            myEngine::Vector3 points[20]{};
            const myEngine::Vector3 center = enemy->GetWorldPosition() + myEngine::Vector3{0, 0, 0.345f};
            for (int i = 0; i < sides; ++i) {
                const float a = rotation + 6.28318530718f * i / sides;
                points[i] = center + (cameraRight * std::cos(a) + cameraUp * std::sin(a)) *
                                         (size * scale * (flatBody ? 1.0f : 0.96f));
            }
            // 育つ戦車の試作のワープする敵は、塗りも線と同じディゾルブで消して（現して）いく。
            if (enemy->GetWarpDissolve() > 0.0f) {
                myEngine::NeonGridRenderer::LineDissolve dissolve{};
                dissolve.origin = enemy->GetWorldPosition();
                dissolve.direction = myEngine::Normalize(cameraRight - cameraUp);
                dissolve.extent = (std::max)(0.5f, size * scale) * 1.4f;
                dissolve.progress = enemy->GetWarpDissolve();
                dissolve.pieceLength = (std::max)(0.05f, size * scale * 0.2f);
                dissolve.edgeColor = {1.9f, 0.5f, 1.9f, 1.0f};
                world_.resources.neonGridRenderer_->BeginLineDissolve(dissolve);
            }
            if (flatBody) {
                // 黒い平面：陰影も反射も付けない。奥の格子を隠すだけにして、光るのは後から描く線だけにする（計画書 p10 の8章）。
                world_.resources.neonGridRenderer_->SetBodyShadingEye(nullptr);
                world_.resources.neonGridRenderer_->QueueBeveledPolygonFill(points, sides, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, cameraUp);
                world_.resources.neonGridRenderer_->SetBodyShadingEye(&eye);
            } else {
                world_.resources.neonGridRenderer_->QueueBeveledPolygonFill(points, sides, world_.presentation.actorNeonBodyFillColor_,
                                                                            enemy->GetVisualColor(),
                                                                            myEngine::Normalize(cameraUp - cameraRight * 0.5f));
            }
            if (enemy->GetWarpDissolve() > 0.0f) {
                world_.resources.neonGridRenderer_->EndLineDissolve();
            }
        }
    }
    world_.resources.neonGridRenderer_->SetBodyShadingEye(nullptr);
    const uint32_t fillCount = world_.resources.neonGridRenderer_->GetVertexCount() - fillStart;
    world_.resources.neonGridRenderer_->DrawRangeSolid(fillStart, fillCount, vp);
    // 履帯戦車（計画書 p10 の16章の M3）：まわりの光が中の黒い面へにじまないよう、光を重ねた後にもう一度描く。
    if (drawRound && world_.presentation.runNeonLook_.tankTopMost) {
        DrawBossTank(myEngine::Cross(cameraRight, cameraUp), vp, false, true);
        DrawPlayerTank(myEngine::Cross(cameraRight, cameraUp), vp, false, true);
    }
    if (!restoreOutlines) {
        return;
    }

    const uint32_t outlineStart = world_.resources.neonGridRenderer_->GetVertexCount();
    QueueActorNeonBillboards(cameraRight, cameraUp, true, false);
    const uint32_t outlineCount = world_.resources.neonGridRenderer_->GetVertexCount() - outlineStart;
    world_.resources.neonGridRenderer_->DrawRange(outlineStart, outlineCount, vp);
}
} // namespace gameplay
