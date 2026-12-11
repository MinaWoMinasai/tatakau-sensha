#pragma once
#include <d3d12.h>

namespace myEngine {

// パイプラインを作るときに渡す、頂点の並び。中身はプログラムの終わりまで有効。

/// @brief 3Dモデルの頂点（位置・UV・法線・接線）。
D3D12_INPUT_LAYOUT_DESC ModelInputLayout();
/// @brief スキニングするモデルの頂点（モデルの頂点に、重みと骨の番号を足した物）。
D3D12_INPUT_LAYOUT_DESC SkinnedModelInputLayout();
/// @brief 軌跡の頂点（位置・色・UV）。
D3D12_INPUT_LAYOUT_DESC TrailInputLayout();

} // namespace myEngine
