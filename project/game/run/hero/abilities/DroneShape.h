#pragma once
#include "game/run/hero/abilities/AbilityCommon.h"

// 機体のドローンの形（計画書 p16 の A2）。編隊と全方位の掃射で使う。副武器の随伴機（黄色の小さい矢じり）より大きく、両脇に腕がある。
namespace gameplay::ability {

/// @brief ドローン1機を、敵の線の上に描く。facing は撃つ向き、flash は撃った直後の光り方（0〜1）。
inline void DrawDrone(const HeroFrontDraw& draw, const myEngine::Vector3& position, const myEngine::Vector3& facing, const myEngine::Vector4& color,
                      float scale, float flash)
{
    const myEngine::Vector3 out = facing * scale, side{-out.y, out.x, 0.0f};
    const myEngine::Vector3 c = position + myEngine::Vector3{0.0f, 0.0f, HeroPartDraw::kFloorOffset};
    // 胴体：前がとがった六角。中を黒く塗り、敵と重なっても形が分かるようにする。
    const std::array<myEngine::Vector3, 6> body{c + out * 0.62f, c + out * 0.1f + side * 0.3f,  c - out * 0.42f + side * 0.22f,
                                                c - out * 0.42f - side * 0.22f, c + out * 0.1f - side * 0.3f, c + out * 0.62f};
    const myEngine::Vector4 plate{0.0f, 0.0f, 0.0f, 0.85f * color.w};
    draw.Lines();
    draw.renderer.QueueGradientQuad(body[0], body[1], body[0], body[4], plate, plate);
    draw.renderer.QueueGradientQuad(body[1], body[2], body[4], body[3], plate, plate);
    draw.Solid();
    const float bright = 0.75f + 0.6f * flash;
    for (size_t i = 0; i < 5; ++i) {
        tubefx::Line(draw.renderer, draw.look, body[i], body[i + 1], 0.045f, color, draw.cameraForward, bright);
    }
    // 両脇の腕と、その先の推進器。
    for (const float sign : {-1.0f, 1.0f}) {
        const myEngine::Vector3 root = c + side * (0.28f * sign), end = c + side * (0.58f * sign) - out * 0.1f;
        tubefx::Line(draw.renderer, draw.look, root, end, 0.035f, color, draw.cameraForward, bright * 0.8f);
        tubefx::Line(draw.renderer, draw.look, end + out * 0.26f, end - out * 0.26f, 0.05f, color, draw.cameraForward, bright);
    }
    draw.Lines();
}

} // namespace gameplay::ability
