#include "InputDesc.h"

namespace myEngine {

namespace {

constexpr UINT kVertexSlot = 0;
constexpr UINT kSkinSlot = 1; // 重みと骨の番号は、頂点とは別のバッファに入っている

/// @brief 頂点の中の1つの値の置き方。前の値のすぐ後ろに並べる。
constexpr D3D12_INPUT_ELEMENT_DESC Element(const char* name, DXGI_FORMAT format, UINT slot = kVertexSlot,
                                           UINT offset = D3D12_APPEND_ALIGNED_ELEMENT)
{
    return {name, 0, format, slot, offset, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0};
}

constexpr D3D12_INPUT_ELEMENT_DESC kModelElements[] = {
    Element("POSITION", DXGI_FORMAT_R32G32B32A32_FLOAT),
    Element("TEXCOORD", DXGI_FORMAT_R32G32_FLOAT),
    Element("NORMAL", DXGI_FORMAT_R32G32B32_FLOAT),
    Element("TANGENT", DXGI_FORMAT_R32G32B32A32_FLOAT),
};

constexpr D3D12_INPUT_ELEMENT_DESC kSkinnedModelElements[] = {
    kModelElements[0],
    kModelElements[1],
    kModelElements[2],
    kModelElements[3],
    Element("WEIGHT", DXGI_FORMAT_R32G32B32A32_FLOAT, kSkinSlot, 0),
    Element("INDEX", DXGI_FORMAT_R32G32B32A32_SINT, kSkinSlot),
};

constexpr D3D12_INPUT_ELEMENT_DESC kTrailElements[] = {
    Element("POSITION", DXGI_FORMAT_R32G32B32_FLOAT),
    Element("COLOR", DXGI_FORMAT_R32G32B32A32_FLOAT),
    Element("TEXCOORD", DXGI_FORMAT_R32G32_FLOAT),
};

} // namespace

D3D12_INPUT_LAYOUT_DESC ModelInputLayout()
{
    return {kModelElements, _countof(kModelElements)};
}

D3D12_INPUT_LAYOUT_DESC SkinnedModelInputLayout()
{
    return {kSkinnedModelElements, _countof(kSkinnedModelElements)};
}

D3D12_INPUT_LAYOUT_DESC TrailInputLayout()
{
    return {kTrailElements, _countof(kTrailElements)};
}

} // namespace myEngine
