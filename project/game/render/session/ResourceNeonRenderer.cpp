#include "game/render/session/ResourceNeonRenderer.h"
#include "game/session/GameplaySystems.h"
#include "game/weapon/CombatTypes.h"
#include "RuntimeProfiler.h"
#include "StartupTrace.h"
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

void ResourceNeonRenderer::QueueExpEnemyNeonShapes(const myEngine::Vector3& cameraRight, const myEngine::Vector3& cameraUp,
                                                   const myEngine::Vector3& cameraForward)
{
    if (!world_.resources.enemyManager_ || !world_.resources.neonGridRenderer_) {
        return;
    }

    auto maxScaleComponent = [](const myEngine::Vector3& scale) {
        return (std::max)({scale.x, scale.y, scale.z});
    };

    auto transformLocalPoint = [](const myEngine::Vector3& local, const myEngine::Vector3& center, const myEngine::Vector3& rotate,
                                  const myEngine::Vector3& scale) {
        const myEngine::Matrix4x4 transform = myEngine::MakeAffineMatrix(scale, rotate, center);
        return myEngine::TransformMatrix(local, transform);
    };

    myEngine::NeonContourStyle wireContour = myEngine::ActorNeonContourStyle();
    wireContour.roundCaps = false;
    auto queueWireLine = [&](const myEngine::Vector3& a, const myEngine::Vector3& b, float width, const myEngine::Vector4& color) {
        world_.resources.neonGridRenderer_->QueueContourLine(a, b, width, color, cameraForward, wireContour);
    };

    // low と high を向かい合う角とする箱を、12本の線で描く。
    auto queueBox = [&](const myEngine::Vector3& low, const myEngine::Vector3& high, const myEngine::Vector3& center,
                        const myEngine::Vector3& rotate, const myEngine::Vector3& scale, float lineWidth, const myEngine::Vector4& color) {
        myEngine::Vector3 corners[8] = {{low.x, low.y, low.z},  {high.x, low.y, low.z},  {high.x, high.y, low.z},  {low.x, high.y, low.z},
                                        {low.x, low.y, high.z}, {high.x, low.y, high.z}, {high.x, high.y, high.z}, {low.x, high.y, high.z}};
        for (myEngine::Vector3& corner : corners) {
            corner = transformLocalPoint(corner, center, rotate, scale);
        }
        constexpr int kEdges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
        for (const auto& edge : kEdges) {
            queueWireLine(corners[edge[0]], corners[edge[1]], lineWidth, color);
        }
    };
    auto queueCube = [&](const myEngine::Vector3& center, float size, const myEngine::Vector3& rotate, const myEngine::Vector3& scale,
                         float lineWidth, const myEngine::Vector4& color) {
        const float h = size * 0.5f;
        queueBox({-h, -h, -h}, {h, h, h}, center, rotate, scale, lineWidth, color);
    };

    auto queueTriangularPyramid = [&](const myEngine::Vector3& center, float radius, const myEngine::Vector3& rotate,
                                      const myEngine::Vector3& scale, float lineWidth, const myEngine::Vector4& color) {
        const float depth = radius * 0.75f;
        myEngine::Vector3 points[4]{};
        for (int i = 0; i < 3; ++i) {
            const float angle = -myEngine::kTwoPi * 0.25f + static_cast<float>(i) * (myEngine::kTwoPi / 3.0f);
            points[i] = transformLocalPoint({std::cos(angle) * radius, std::sin(angle) * radius, -depth * 0.35f}, center, rotate, scale);
        }
        points[3] = transformLocalPoint({0.0f, 0.0f, depth * 0.65f}, center, rotate, scale);
        queueWireLine(points[0], points[1], lineWidth, color);
        queueWireLine(points[1], points[2], lineWidth, color);
        queueWireLine(points[2], points[0], lineWidth, color);
        queueWireLine(points[0], points[3], lineWidth, color);
        queueWireLine(points[1], points[3], lineWidth, color);
        queueWireLine(points[2], points[3], lineWidth, color);
    };

    auto queuePentagonalPrism = [&](const myEngine::Vector3& center, float radius, const myEngine::Vector3& rotate,
                                    const myEngine::Vector3& scale, float lineWidth, const myEngine::Vector4& color) {
        const float depth = radius * 0.85f;
        myEngine::Vector3 points[10]{};
        for (int i = 0; i < 5; ++i) {
            const float angle = -myEngine::kTwoPi * 0.25f + static_cast<float>(i) * (myEngine::kTwoPi / 5.0f);
            const myEngine::Vector3 front = {std::cos(angle) * radius, std::sin(angle) * radius, -depth * 0.5f};
            const myEngine::Vector3 back = {front.x, front.y, depth * 0.5f};
            points[i] = transformLocalPoint(front, center, rotate, scale);
            points[i + 5] = transformLocalPoint(back, center, rotate, scale);
        }
        for (int i = 0; i < 5; ++i) {
            const int next = (i + 1) % 5;
            queueWireLine(points[i], points[next], lineWidth, color);
            queueWireLine(points[i + 5], points[next + 5], lineWidth, color);
            queueWireLine(points[i], points[i + 5], lineWidth, color);
        }
    };

    auto queueCircle3D = [&](const myEngine::Vector3& center, float radius, const myEngine::Vector3& rotate, const myEngine::Vector3& scale,
                             int axis, float lineWidth, const myEngine::Vector4& color) {
        constexpr int kSegments = 20;
        myEngine::Vector3 previous{};
        for (int i = 0; i <= kSegments; ++i) {
            const float angle = static_cast<float>(i) * (myEngine::kTwoPi / static_cast<float>(kSegments));
            myEngine::Vector3 local{};
            if (axis == 0) {
                local = {0.0f, std::cos(angle) * radius, std::sin(angle) * radius};
            } else if (axis == 1) {
                local = {std::cos(angle) * radius, 0.0f, std::sin(angle) * radius};
            } else {
                local = {std::cos(angle) * radius, std::sin(angle) * radius, 0.0f};
            }
            const myEngine::Vector3 current = transformLocalPoint(local, center, rotate, scale);
            if (i > 0) {
                queueWireLine(previous, current, lineWidth, color);
            }
            previous = current;
        }
    };

    auto queueShooter = [&](const myEngine::Vector3& center, float radius, const myEngine::Vector3& rotate, const myEngine::Vector3& scale,
                            float lineWidth, const myEngine::Vector4& color) {
        queueCircle3D(center, radius, rotate, scale, 0, lineWidth, color);
        queueCircle3D(center, radius, rotate, scale, 1, lineWidth, color);
        queueCircle3D(center, radius, rotate, scale, 2, lineWidth, color);

        const float barrelLength = radius * 0.9f;
        const float barrelHalf = radius * 0.22f;
        const float barrelOffset = radius * 0.72f;
        queueBox({-barrelHalf, -barrelOffset - barrelLength, -barrelHalf}, {barrelHalf, -barrelOffset, barrelHalf}, center, rotate, scale,
                 lineWidth, color);
    };

    auto queueBillboardPolygon = [&](const myEngine::Vector3& center, int sides, float radius, float rotation, float lineWidth,
                                     const myEngine::Vector4& color, bool luminous = true, const myEngine::NeonContourStyle* style = nullptr) {
        if (sides < 3 || sides > 48) {
            return;
        }
        myEngine::Vector3 points[48]{};
        for (int i = 0; i < sides; ++i) {
            const float angle =
                rotation - myEngine::kTwoPi * 0.25f + static_cast<float>(i) * (myEngine::kTwoPi / static_cast<float>(sides));
            points[i] = center + cameraRight * (std::cos(angle) * radius) + cameraUp * (std::sin(angle) * radius);
        }
        if (luminous) {
            world_.resources.neonGridRenderer_->QueueContourPolygon(points, static_cast<uint32_t>(sides), lineWidth, color, cameraForward,
                                                                    style ? *style : myEngine::ActorNeonContourStyle());
        } else {
            for (int i = 0; i < sides; ++i) {
                world_.resources.neonGridRenderer_->QueueCameraFacingLine(points[i], points[(i + 1) % sides], lineWidth, color,
                                                                          cameraForward);
            }
        }
    };

    auto queueBillboardShooter = [&](const myEngine::Vector3& center, float radius, float rotation, float lineWidth,
                                     const myEngine::Vector4& color, float warningRatio, float muzzleFlashRatio) {
        warningRatio = (std::clamp)(warningRatio, 0.0f, 1.0f);
        muzzleFlashRatio = (std::clamp)(muzzleFlashRatio, 0.0f, 1.0f);
        const float warningImpact = warningRatio * warningRatio;
        if (warningRatio > 0.0f) {
            const float warningRadiusScale = 1.50f - warningRatio * 0.42f;
            const myEngine::Vector4 warningColor{1.80f + warningImpact * 0.60f, 0.25f + warningImpact * 1.20f,
                                                 0.08f + warningImpact * 0.55f, 0.28f + warningRatio * 0.72f};
            queueBillboardPolygon(center, 20, radius * warningRadiusScale, rotation, lineWidth * (0.75f + warningRatio * 0.55f),
                                  warningColor, false);
        }

        const myEngine::Vector4 bodyColor{color.x + warningImpact * 0.65f, color.y + warningImpact * 0.85f, color.z + warningImpact * 0.32f,
                                          color.w};
        const myEngine::Vector4 barrelColor{bodyColor.x + warningImpact * 0.35f, bodyColor.y + warningImpact * 0.30f,
                                            bodyColor.z + warningImpact * 0.12f, bodyColor.w};
        queueBillboardPolygon(center, 20, radius, rotation, lineWidth, bodyColor);
        const float c = std::cos(rotation);
        const float s = std::sin(rotation);
        const myEngine::Vector3 down = cameraRight * s + cameraUp * -c;
        const myEngine::Vector3 side = cameraRight * c + cameraUp * s;
        const myEngine::Vector3 base = center + down * (radius * 0.65f);
        const myEngine::Vector3 tip = center + down * (radius * 1.45f);
        const float half = radius * 0.18f;
        const myEngine::Vector3 barrelPoints[]{base - side * half, tip - side * half, tip + side * half, base + side * half};
        world_.resources.neonGridRenderer_->QueueContourPolygon(barrelPoints, 4, lineWidth, barrelColor, cameraForward,
                                                                myEngine::ActorNeonContourStyle());

        if (muzzleFlashRatio > 0.0f) {
            const float flashRadius = radius * (0.10f + muzzleFlashRatio * 0.18f);
            const myEngine::Vector4 flashColor{2.60f, 1.85f, 0.65f, muzzleFlashRatio};
            queueBillboardPolygon(tip, 12, flashRadius, rotation, lineWidth * 1.40f, flashColor);
            queueWireLine(tip - side * flashRadius, tip + side * flashRadius, lineWidth * 1.20f, flashColor);
            queueWireLine(tip - down * flashRadius, tip + down * flashRadius, lineWidth * 1.20f, flashColor);
        }
    };

    for (ExpEnemy* expEnemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (!expEnemy || expEnemy->IsDead() || !expEnemy->IsShapeNeonRenderTarget()) {
            continue;
        }
        if (expEnemy->IsCombatRole()) {
            // ランの増援で現れる戦闘員も、ワープ機と同じディゾルブで現す。
            const bool dissolving = expEnemy->GetWarpDissolve() > 0.0f;
            if (dissolving) {
                myEngine::NeonGridRenderer::LineDissolve dissolve{};
                dissolve.origin = expEnemy->GetWorldPosition();
                dissolve.direction = myEngine::Normalize(cameraRight - cameraUp);
                dissolve.extent = (std::max)(0.8f, expEnemy->GetRadius()) * 2.0f;
                dissolve.progress = expEnemy->GetWarpDissolve();
                dissolve.pieceLength = (std::max)(0.05f, expEnemy->GetRadius() * 0.3f);
                dissolve.edgeColor = {1.9f, 0.5f, 1.9f, 1.0f};
                world_.resources.neonGridRenderer_->BeginLineDissolve(dissolve);
            }
            expEnemy->QueueCombatVisuals(*world_.resources.neonGridRenderer_, cameraRight, cameraUp, cameraForward,
                                         world_.visuals->expEnemyNeonLineWidth);
            if (dissolving) {
                world_.resources.neonGridRenderer_->EndLineDissolve();
            }
            continue;
        }
        const myEngine::Vector3 visualScale = expEnemy->GetVisualTransform().scale;
        const float scalePulse = maxScaleComponent(visualScale);
        const float shapeRadius = NeonShapeRadius(expEnemy->GetType());
        if (world_.visuals->cullActorLocalGrid && !IsNearCamera2D(expEnemy->GetWorldPosition(), shapeRadius * scalePulse + 1.0f)) {
            continue;
        }

        const myEngine::Vector3 center =
            expEnemy->GetWorldPosition() +
            (world_.visuals->expEnemyNeonRenderMode >= 2 ? myEngine::Vector3{} : myEngine::Vector3{0.0f, 0.0f, 0.35f});
        // ランごとのネオン管の見た目（計画書 p9 の H1）：色の明るさと、輪郭の芯・にじみ。
        const auto& look = world_.runLook.Get();
        myEngine::Vector4 color = expEnemy->GetVisualColor();
        color = myEngine::ScaleRgb(color, look.enemyColor);
        myEngine::NeonContourStyle enemyStyle = myEngine::ActorNeonContourStyle();
        if (look.enemyCoreWhite >= 0.0f) {
            enemyStyle.coreWhiteMix = look.enemyCoreWhite;
            enemyStyle.coreIntensity = look.enemyCoreIntensity;
            enemyStyle.haloIntensity = look.enemyHaloIntensity;
            enemyStyle.haloWidthScale = look.enemyHaloWidth;
        }
        const float enemyLineWidth = world_.visuals->expEnemyNeonLineWidth * look.enemyLine;
        // 近いにじみ：線の太さとは別に、広さと強さを決めた光の帯を、線と同じ形で先に描く（線のにじみは太さに比例し、細い線では届かない）。
        // 色は種類の色を濃くする（外ほど色が濃く見えるように。計画書 p10 の8章・13章）。
        if (look.nearGlow > 0.0f && world_.visuals->expEnemyNeonRenderMode == 1 && expEnemy->GetType() != ExpEnemyType::Shooter) {
            const float peak = (std::max)({color.x, color.y, color.z, 0.0001f});
            const myEngine::Vector4 glowColor{peak * std::pow(color.x / peak, 1.7f), peak * std::pow(color.y / peak, 1.7f),
                                              peak * std::pow(color.z / peak, 1.7f), color.w};
            myEngine::NeonContourStyle glow = myEngine::ActorNeonContourStyle();
            glow.coreWidthRatio = 0.08f;
            glow.coreIntensity = look.nearGlow;
            glow.coreWhiteMix = 0.0f;
            glow.shoulderIntensity = look.nearGlow * 0.42f;
            glow.haloWidthScale = 1.4f;
            glow.haloIntensity = look.nearGlow * 0.3f;
            glow.haloAlpha = 0.4f;
            const float glowWidth = look.nearGlowRadius / 0.7f;
            if (expEnemy->GetType() == ExpEnemyType::Triangle) {
                world_.resources.neonGridRenderer_->QueueBillboardContourTriangle(
                    center, world_.visuals->expEnemyNeonTriangleRadius * scalePulse, expEnemy->GetVisualTransform().rotate.z, glowWidth,
                    glowColor, cameraRight, cameraUp, cameraForward, glow);
            } else if (expEnemy->GetType() == ExpEnemyType::Pentagon) {
                queueBillboardPolygon(center, 5, world_.visuals->expEnemyNeonPentagonRadius * scalePulse,
                                      expEnemy->GetVisualTransform().rotate.z, glowWidth, glowColor, true, &glow);
            } else {
                world_.resources.neonGridRenderer_->QueueBillboardContourRectangle(
                    center, {world_.visuals->expEnemyNeonSquareSize * scalePulse, world_.visuals->expEnemyNeonSquareSize * scalePulse},
                    expEnemy->GetVisualTransform().rotate.z, glowWidth, glowColor, cameraRight, cameraUp, cameraForward, glow);
            }
        }
        // 育つ戦車の試作のワープする敵は、線をディゾルブで消して（現して）いく。
        if (expEnemy->GetWarpDissolve() > 0.0f) {
            myEngine::NeonGridRenderer::LineDissolve dissolve{};
            dissolve.origin = expEnemy->GetWorldPosition();
            dissolve.direction = myEngine::Normalize(cameraRight - cameraUp);
            dissolve.extent = (std::max)(0.5f, shapeRadius * scalePulse) * 1.4f;
            dissolve.progress = expEnemy->GetWarpDissolve();
            dissolve.pieceLength = (std::max)(0.05f, shapeRadius * 0.2f);
            dissolve.edgeColor = {1.9f, 0.5f, 1.9f, 1.0f};
            world_.resources.neonGridRenderer_->BeginLineDissolve(dissolve);
        }
        if (world_.visuals->expEnemyNeonRenderMode >= 2) {
            if (expEnemy->GetType() == ExpEnemyType::Triangle) {
                queueTriangularPyramid(center, world_.visuals->expEnemyNeonTriangleRadius, expEnemy->GetVisualTransform().rotate,
                                       visualScale, world_.visuals->expEnemyNeonLineWidth, color);
            } else if (expEnemy->GetType() == ExpEnemyType::Pentagon) {
                queuePentagonalPrism(center, world_.visuals->expEnemyNeonPentagonRadius, expEnemy->GetVisualTransform().rotate, visualScale,
                                     world_.visuals->expEnemyNeonLineWidth, color);
            } else if (expEnemy->GetType() == ExpEnemyType::Shooter) {
                queueShooter(center, world_.visuals->expEnemyNeonShooterRadius, expEnemy->GetVisualTransform().rotate, visualScale,
                             world_.visuals->expEnemyNeonLineWidth, color);
            } else {
                queueCube(center, world_.visuals->expEnemyNeonSquareSize, expEnemy->GetVisualTransform().rotate, visualScale,
                          world_.visuals->expEnemyNeonLineWidth, color);
            }
        } else if (expEnemy->GetType() == ExpEnemyType::Triangle) {
            world_.resources.neonGridRenderer_->QueueBillboardContourTriangle(
                center, world_.visuals->expEnemyNeonTriangleRadius * scalePulse, expEnemy->GetVisualTransform().rotate.z, enemyLineWidth,
                color, cameraRight, cameraUp, cameraForward, enemyStyle);
        } else if (expEnemy->GetType() == ExpEnemyType::Pentagon) {
            queueBillboardPolygon(center, 5, world_.visuals->expEnemyNeonPentagonRadius * scalePulse,
                                  expEnemy->GetVisualTransform().rotate.z, enemyLineWidth, color, true, &enemyStyle);
        } else if (expEnemy->GetType() == ExpEnemyType::Shooter) {
            queueBillboardShooter(center, world_.visuals->expEnemyNeonShooterRadius * scalePulse, expEnemy->GetVisualTransform().rotate.z,
                                  world_.visuals->expEnemyNeonLineWidth, color, expEnemy->GetShooterCue().warning,
                                  expEnemy->GetShooterCue().muzzleFlash);
        } else {
            world_.resources.neonGridRenderer_->QueueBillboardContourRectangle(
                center, {world_.visuals->expEnemyNeonSquareSize * scalePulse, world_.visuals->expEnemyNeonSquareSize * scalePulse},
                expEnemy->GetVisualTransform().rotate.z, enemyLineWidth, color, cameraRight, cameraUp, cameraForward, enemyStyle);
        }
        if (expEnemy->GetWarpDissolve() > 0.0f) {
            world_.resources.neonGridRenderer_->EndLineDissolve();
        }
    }
}

float ResourceNeonRenderer::NeonShapeRadius(ExpEnemyType type) const
{
    constexpr float kShooterWithBarrel = 1.5f; // 砲が外へ出る分
    switch (type) {
    case ExpEnemyType::Triangle:
        return world_.visuals->expEnemyNeonTriangleRadius;
    case ExpEnemyType::Pentagon:
        return world_.visuals->expEnemyNeonPentagonRadius;
    case ExpEnemyType::Shooter:
        return world_.visuals->expEnemyNeonShooterRadius * kShooterWithBarrel;
    default:
        return world_.visuals->expEnemyNeonSquareSize * 0.5f;
    }
}

void ResourceNeonRenderer::DrawExpEnemyNeonFillModels()
{
    if (!world_.resources.enemyManager_) {
        return;
    }

    for (ExpEnemy* expEnemy : world_.resources.enemyManager_->GetEnemyPtrs()) {
        if (!expEnemy || expEnemy->IsDead() || !expEnemy->IsShapeNeonRenderTarget()) {
            continue;
        }
        const float shapeRadius = NeonShapeRadius(expEnemy->GetType());
        const myEngine::Vector3 visualScale = expEnemy->GetVisualTransform().scale;
        const float scalePulse = (std::max)({visualScale.x, visualScale.y, visualScale.z});
        if (world_.visuals->cullActorLocalGrid && !IsNearCamera2D(expEnemy->GetWorldPosition(), shapeRadius * scalePulse + 1.0f)) {
            continue;
        }
        expEnemy->DrawNeonFillBodyOnly();
    }
}

void ResourceNeonRenderer::DrawExpEnemyNeonDepthLines()
{
    if (!world_.resources.neonGridRenderer_) {
        return;
    }

    const myEngine::CameraAxes axes = myEngine::GetCameraAxes(world_.resources.GetViewMatrix());

    world_.resources.neonGridRenderer_->BeginFrame();
    world_.resources.neonGridRenderer_->SetLineStyle(world_.visuals->neonLineSoftEdgeRatio, world_.visuals->neonLineCoreIntensity);
    QueueExpEnemyNeonShapes(axes.right, axes.up, axes.forward);

    myEngine::Matrix4x4 vp = world_.resources.GetViewProjectionMatrix();
    world_.resources.neonGridRenderer_->DrawAll(vp);
}

myEngine::Vector3 ResourceNeonRenderer::GetFloorVisibilityCenter() const
{
#if MYENGINE_DEVELOPER_TOOLS && !defined(NDEBUG)
    if (world_.combatFramePipeline->IsStageTilted()) {
        return world_.combatFramePipeline->GetStageBaseCamera();
    }
#endif
    return world_.resources.GetEyePosition();
}

bool ResourceNeonRenderer::IsNearCamera2D(const myEngine::Vector3& worldPos, float margin, const myEngine::Vector2& extent) const
{
    // 画面に入る範囲より広めに取る（揺れや傾きで端が欠けないように）。
    constexpr float kHalfWidth = 38.0f, kHalfHeight = 24.0f;
    const myEngine::Vector3 cameraPos = GetFloorVisibilityCenter();
    return std::abs(worldPos.x - cameraPos.x) <= kHalfWidth + extent.x + margin &&
           std::abs(worldPos.y - cameraPos.y) <= kHalfHeight + extent.y + margin;
}
} // namespace gameplay
