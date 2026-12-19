#include "game/ui/session/TankOutline.h"
#include "game/render/session/PlayerTankShape.h"
#include <cmath>

namespace gameplay {
namespace {
const std::string kCore = "resources/endless_ui/tube_core.png";
const std::string kGlow = "resources/endless_ui/tube_glow.png";
} // namespace

void QueueGlowLine(SurvivorQuadBatch& batch, const myEngine::Vector2& from, const myEngine::Vector2& to, float width, float reach,
                   const myEngine::Vector4& color)
{
    const float dx = to.x - from.x, dy = to.y - from.y;
    const float length = std::hypot(dx, dy);
    if (length < 0.1f) {
        return;
    }
    const float angle = std::atan2(dy, dx);
    const myEngine::Vector2 middle{(from.x + to.x) * 0.5f, (from.y + to.y) * 0.5f};
    const float glow = 0.5f;
    batch.Quad(SurvivorQuadBatch::PreviewGlow, kGlow, middle, {length, width + reach * 2.0f}, angle,
               {color.x * glow, color.y * glow, color.z * glow, 1.0f}, 0.5f, 0.5f);
    // 芯は少し白く寄せる。
    const float white = (color.x + color.y + color.z) / 6.0f;
    batch.Quad(SurvivorQuadBatch::PreviewGlow, kCore, middle, {length + width * 0.6f, width}, angle,
               {color.x * 0.7f + white, color.y * 0.7f + white, color.z * 0.7f + white, 1.0f}, 0.5f, 0.5f);
}

void QueueTankOutline(SurvivorQuadBatch& batch, const std::string& shapeName, const myEngine::Vector2& center, float scale, float hull, float aim,
                      const myEngine::Vector4& color)
{
    const playertank::Shape& shape = playertank::Get(shapeName);
    const float width = (std::max)(1.6f, scale * 0.065f), reach = scale * 0.16f;
    const auto place = [&](float x, float y, float angle) {
        const float c = std::cos(angle), s = std::sin(angle);
        return myEngine::Vector2{center.x + (x * c - y * s) * scale, center.y + (x * s + y * c) * scale};
    };
    const auto line = [&](const myEngine::Vector2& a, const myEngine::Vector2& b, float strength) {
        QueueGlowLine(batch, a, b, width, reach, {color.x * strength, color.y * strength, color.z * strength, 1.0f});
    };
    for (const playertank::Part& part : shape.parts) {
        const auto& points = part.top.empty() ? part.bottom : part.top;
        if (part.line <= 0.0f) {
            continue;
        }
        const float angle = part.aims ? aim : hull;
        for (size_t i = 0; i < points.size(); ++i) {
            const auto &a = points[i], &b = points[(i + 1) % points.size()];
            line(place(a.x, a.y, angle), place(b.x, b.y, angle), part.line);
        }
    }
    // 履帯は、左右の帯を区切った短い線。
    const auto& treads = shape.treads;
    for (const float side : {-treads.side, treads.side}) {
        for (int i = 0; i < treads.links; ++i) {
            const float step = treads.half * 2.0f / static_cast<float>(treads.links);
            const float from = -treads.half + step * (static_cast<float>(i) + 0.2f);
            line(place(from, side, hull), place(from + step * 0.6f, side, hull), 0.8f);
        }
    }
    const auto& barrel = shape.barrel;
    if (barrel.visible) {
        line(place(barrel.from, -barrel.halfBase, aim), place(barrel.to, -barrel.halfTip, aim), barrel.line);
        line(place(barrel.from, barrel.halfBase, aim), place(barrel.to, barrel.halfTip, aim), barrel.line);
        line(place(barrel.to, -barrel.halfTip, aim), place(barrel.to, barrel.halfTip, aim), barrel.line);
    }
}

} // namespace gameplay
