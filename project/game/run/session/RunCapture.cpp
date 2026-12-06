#include "game/run/session/RunCapture.h"
#include "game/session/GameplaySystems.h"
#include "externals/DirectXTex/DirectXTex.h"
#include <filesystem>

namespace gameplay {

void RunCapture::Request(const std::string& name)
{
    if (!world_.run.tankRunCapturePath_.empty()) {
        return;
    }
    const std::string directory = "generated/tank_run";
    std::filesystem::create_directories(directory);
    world_.run.tankRunCapturePath_ = directory + "/" + name + ".png";
}

void RunCapture::Copy()
{
    if (world_.run.tankRunCapturePath_.empty() || world_.run.tankRunCaptureCopied_) {
        return;
    }
    auto dx = myEngine::Object3dCommon::GetInstance()->GetDxCommon();
    Microsoft::WRL::ComPtr<ID3D12Resource> source;
    if (FAILED(dx->GetCurrentBackBuffer(source))) {
        return;
    }
    auto desc = source->GetDesc();
    UINT64 size = 0;
    dx->GetDevice()->GetCopyableFootprints(&desc, 0, 1, 0, &world_.run.tankRunCaptureLayout_, nullptr, nullptr, &size);
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC buffer{};
    buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    buffer.Width = size;
    buffer.Height = 1;
    buffer.DepthOrArraySize = 1;
    buffer.MipLevels = 1;
    buffer.SampleDesc.Count = 1;
    buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(dx->GetDevice()->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                        IID_PPV_ARGS(&world_.run.tankRunCaptureReadback_)))) {
        world_.run.tankRunCapturePath_.clear();
        return;
    }
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = source.Get();
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
    auto list = dx->GetList();
    list->ResourceBarrier(1, &barrier);
    D3D12_TEXTURE_COPY_LOCATION from{}, to{};
    from.pResource = source.Get();
    from.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    to.pResource = world_.run.tankRunCaptureReadback_.Get();
    to.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    to.PlacedFootprint = world_.run.tankRunCaptureLayout_;
    list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
    std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
    list->ResourceBarrier(1, &barrier);
    world_.run.tankRunCaptureCopied_ = true;
}

void RunCapture::Finish()
{
    if (!world_.run.tankRunCaptureCopied_) {
        return;
    }
    void* pixels = nullptr;
    if (SUCCEEDED(world_.run.tankRunCaptureReadback_->Map(0, nullptr, &pixels))) {
        const auto& layout = world_.run.tankRunCaptureLayout_.Footprint;
        DirectX::Image photo{};
        photo.width = layout.Width;
        photo.height = layout.Height;
        photo.format = layout.Format;
        photo.rowPitch = layout.RowPitch;
        photo.slicePitch = photo.rowPitch * photo.height;
        photo.pixels = static_cast<uint8_t*>(pixels) + world_.run.tankRunCaptureLayout_.Offset;
        const auto path = std::filesystem::path(world_.run.tankRunCapturePath_);
        if (FAILED(DirectX::SaveToWICFile(photo, DirectX::WIC_FLAGS_NONE, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), path.c_str()))) {
            OutputDebugStringA("[TankRun] capture failed\n");
        }
        D3D12_RANGE writes{0, 0};
        world_.run.tankRunCaptureReadback_->Unmap(0, &writes);
    }
    world_.run.tankRunCaptureReadback_.Reset();
    world_.run.tankRunCapturePath_.clear();
    world_.run.tankRunCaptureCopied_ = false;
}

} // namespace gameplay
