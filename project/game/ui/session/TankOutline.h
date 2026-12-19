#pragma once
#include <string>
#include "game/ui/session/SurvivorQuadBatch.h"

// 画面（機体を選ぶ画面・強化の試し見せ）に描く、機体の形と光る線。場の中の機体と同じ形のファイルを読むので、機体を足しても絵を用意しなくてよい。
namespace gameplay {

/// @brief 光を足す線。color は光の量（0〜1。明るさを掛けた物）、width は芯の太さ、reach は光の届く幅。
void QueueGlowLine(SurvivorQuadBatch& batch, const myEngine::Vector2& from, const myEngine::Vector2& to, float width, float reach,
                   const myEngine::Vector4& color);

/// @brief 機体の輪郭を描く。shape は形の名前（HeroLook::shape）、scale は1ワールド単位の大きさ、hull と aim は車体と砲塔の向き（ラジアン）。
void QueueTankOutline(SurvivorQuadBatch& batch, const std::string& shape, const myEngine::Vector2& center, float scale, float hull, float aim,
                      const myEngine::Vector4& color);

} // namespace gameplay
