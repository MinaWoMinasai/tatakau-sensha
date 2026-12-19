#pragma once
#include <cstddef>
#include "externals/DirectXTex/DirectXTex.h"

/// @brief 環境の光を受ける材質で使う画像を、計算で作る。作った画像はファイルに残し、次からは読むだけにする。
namespace myEngine::environmentLight {

/// @brief 反射の強さの表（横：見る向き、縦：粗さ）を作る。
bool BuildBrdfLut(DirectX::ScratchImage& image);
/// @brief 拡散の環境光のキューブマップを作る。
bool BuildIrradiance(DirectX::ScratchImage& image);
/// @brief 粗さごとにぼかした、反射の環境のキューブマップを作る。
bool BuildPrefiltered(DirectX::ScratchImage& image);
/// @brief 計算で作った空のキューブマップを作る。
bool BuildSkyCube(size_t cubeSize, DirectX::ScratchImage& outCube);

} // namespace myEngine::environmentLight
