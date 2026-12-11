#include "game/ui/SolidSprite.h"
#include "SpriteCommon.h"

namespace gameplay {

namespace {
constexpr float kSmallestVisibleSize = 0.01f;
}

std::unique_ptr<myEngine::Sprite> MakeSolidSprite(const myEngine::Vector2& position, const myEngine::Vector2& size,
                                                  const myEngine::Vector4& color)
{
    auto sprite = std::make_unique<myEngine::Sprite>();
    sprite->Initialize(myEngine::SpriteCommon::GetInstance(), kSolidTexture);
    sprite->SetPosition(position);
    sprite->SetSize(size);
    sprite->SetColor(color);
    sprite->Update();
    return sprite;
}

void SetSolidSprite(myEngine::Sprite* sprite, const myEngine::Vector2& position, const myEngine::Vector2& size,
                    const myEngine::Vector4& color)
{
    if (!sprite) {
        return;
    }
    const bool visible = size.x > kSmallestVisibleSize && size.y > kSmallestVisibleSize;
    sprite->SetPosition(position);
    sprite->SetSize(size);
    sprite->SetColor({color.x, color.y, color.z, visible ? color.w : 0.0f});
    sprite->Update();
}

} // namespace gameplay
