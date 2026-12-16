#include "renderer/renderer.h"
#include "renderer/dx12_helpers.h"

#include <cstring>

namespace vr
{
void Renderer::create_density_texture()
{
    // Reuse the shared texture so camera rays, light rays and N all see the same field.
    // Raw1 also remains1 after the existing density threshold/remapping.
    const auto density = density_uniform_
        ? std::vector<float>(std::size_t(density_texture_size) * density_texture_size * density_texture_size, 1.0f)
        : generate_density_volume(density_noise_seed, density_frequency_, density_octave_count_);
    // A density mode/setting change replaces the resource and its SRV: finish all readers first.
    if (density_texture_) wait_for_gpu();
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE3D;
    desc.Width = desc.Height = density_texture_size;
    desc.DepthOrArraySize = static_cast<UINT16>(density_texture_size);
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_R32_FLOAT; // Scalar data, no sRGB conversion.
    desc.SampleDesc.Count = 1;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    throw_if_failed(device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&density_texture_)),
        "Cannot create density texture.");

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT64 upload_bytes = 0;
    device_->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, nullptr, nullptr, &upload_bytes);
    D3D12_RESOURCE_DESC upload_desc{};
    upload_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    upload_desc.Width = upload_bytes;
    upload_desc.Height = upload_desc.DepthOrArraySize = upload_desc.MipLevels = 1;
    upload_desc.SampleDesc.Count = 1;
    upload_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    heap.Type = D3D12_HEAP_TYPE_UPLOAD;
    ComPtr<ID3D12Resource> upload;
    throw_if_failed(device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &upload_desc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&upload)),
        "Cannot create density upload buffer.");
    void* bytes = nullptr;
    const D3D12_RANGE no_reads{0, 0};
    throw_if_failed(upload->Map(0, &no_reads, &bytes), "Cannot map density upload.");
    // One 3D mip is one subresource. Each Z slice contains Height padded rows.
    const std::size_t slice_pitch = std::size_t(footprint.Footprint.RowPitch) * footprint.Footprint.Height;
    for (UINT z = 0; z < density_texture_size; ++z)
    for (UINT y = 0; y < density_texture_size; ++y)
        std::memcpy(static_cast<std::uint8_t*>(bytes) + footprint.Offset + z * slice_pitch +
                std::size_t(y) * footprint.Footprint.RowPitch,
            density.data() + (std::size_t(z) * density_texture_size + y) * density_texture_size,
            density_texture_size * sizeof(float));
    upload->Unmap(0, nullptr);

    throw_if_failed(current_frame_resources().command_allocator->Reset(), "Cannot reset density allocator.");
    throw_if_failed(command_list_->Reset(current_frame_resources().command_allocator.Get(), nullptr),
        "Cannot reset density upload list.");
    D3D12_TEXTURE_COPY_LOCATION source{};
    source.pResource = upload.Get();
    source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    source.PlacedFootprint = footprint;
    D3D12_TEXTURE_COPY_LOCATION target{};
    target.pResource = density_texture_.Get();
    target.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    command_list_->CopyTextureRegion(&target, 0, 0, 0, &source, nullptr);
    auto barrier = transition_barrier(density_texture_.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    command_list_->ResourceBarrier(1, &barrier);
    throw_if_failed(command_list_->Close(), "Cannot close density upload list.");
    ID3D12CommandList* lists[]{command_list_.Get()};
    command_queue_->ExecuteCommandLists(1, lists);
    wait_for_gpu(); // The upload buffer must survive until the copy completes.

    auto handle = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += density_srv_index_ *
        device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Format = desc.Format;
    view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    view.Texture3D.MipLevels = 1;
    device_->CreateShaderResourceView(density_texture_.Get(), &view, handle);
}
}
