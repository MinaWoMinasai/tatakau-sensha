#include "game/exp/role/ExpEnemyRolePainter.h"
#include "Calculation.h"
#include "game/render/neon/NeonGridRenderer.h"
#include <algorithm>
#include <cmath>

namespace expenemy {
namespace {
constexpr uint32_t kMaxBodyPoints = 6;
constexpr float kMinLineWidth = 0.045f;
} // namespace

RolePainter::RolePainter(myEngine::NeonGridRenderer& renderer, const Camera& camera, const Pose& pose, float lineWidth, bool fillOnly)
    : renderer_(renderer), camera_(camera), pose_(pose), side_{-pose.facing.y, pose.facing.x, 0.0f},
      width_((std::max)(kMinLineWidth, lineWidth)), fillOnly_(fillOnly)
{
}

void RolePainter::Body(const myEngine::Vector3* points, uint32_t count, const myEngine::Vector4& color) const
{
    if (!fillOnly_) {
        renderer_.QueueContourPolygon(points, count, width_, color, camera_.forward, myEngine::ActorNeonContourStyle());
        return;
    }
    myEngine::Vector3 fill[kMaxBodyPoints]{};
    const uint32_t used = (std::min)(count, kMaxBodyPoints);
    for (uint32_t i = 0; i < used; ++i) {
        fill[i] = points[i] - myEngine::Vector3{0, 0, 0.005f};
    }
    renderer_.QueueBeveledPolygonFill(fill, used, {0.006f, 0.010f, 0.016f, 0.96f}, color,
                                      myEngine::Normalize(camera_.up - camera_.right * 0.5f));
}

void RolePainter::Line(const myEngine::Vector3& from, const myEngine::Vector3& to, float thickness, const myEngine::Vector4& color) const
{
    renderer_.QueueCameraFacingLine(from, to, thickness, color, camera_.forward);
}

void RolePainter::Contour(const myEngine::Vector3& from, const myEngine::Vector3& to, float thickness, const myEngine::Vector4& color) const
{
    renderer_.QueueContourLine(from, to, thickness, color, camera_.forward, myEngine::ActorNeonContourStyle());
}

myEngine::Vector3 RolePainter::ArcPoint(float angle, float radius) const
{
    return pose_.center + (pose_.facing * std::cos(angle) + side_ * std::sin(angle)) * radius;
}

void DrawRecoveryBars(const RolePainter& painter, float ratio)
{
    const RolePainter::Camera& camera = painter.GetCamera();
    const float radius = 1.15f + ratio * 0.15f;
    const myEngine::Vector3 right = painter.Center() + camera.right * radius;
    const myEngine::Vector3 left = painter.Center() - camera.right * radius;
    painter.Line(right - camera.up * 0.25f, right + camera.up * 0.25f, painter.Width(), kRecoveryColor);
    painter.Line(left - camera.up * 0.25f, left + camera.up * 0.25f, painter.Width(), kRecoveryColor);
}

void DrawTelegraphStop(const RolePainter& painter, float distance, const myEngine::Vector4& color)
{
    const myEngine::Vector3 end = painter.Center() + painter.Forward() * distance;
    painter.Line(end - painter.Side() * 0.55f, end + painter.Side() * 0.55f, painter.Width(), color);
}

myEngine::Vector4 TelegraphColor(bool locked, const myEngine::Vector4& tracking)
{
    return locked ? myEngine::Vector4{2.1f, 1.45f, 0.75f, 0.95f} : tracking;
}
} // namespace expenemy
