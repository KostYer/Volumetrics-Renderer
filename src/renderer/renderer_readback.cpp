#include "renderer/renderer.h"
#include "renderer/dx12_helpers.h"
#include <cstring>
#include <DirectXPackedVector.h>
#include <stdexcept>

namespace vr
{
namespace
{
std::vector<float> depth_values(const std::vector<std::uint8_t>& bytes)
{
    std::vector<float> result(bytes.size() / sizeof(float));
    std::memcpy(result.data(), bytes.data(), bytes.size());
    return result;
}
}

std::vector<float> Renderer::read_shadow_depth()
{
    return depth_values(read_texture(shadow_depth_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE));
}

std::vector<float> Renderer::read_shaft_depth()
{
    return depth_values(read_texture(shaft_depth_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE));
}

std::vector<float> Renderer::read_camera_depth()
{
    return depth_values(read_texture(depth_stencil_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE));
}

std::vector<float> Renderer::read_density_volume()
{
    return depth_values(read_texture(density_texture_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE));
}

static std::vector<float> decode_hdr(const std::vector<std::uint8_t>& bytes)
{
    std::vector<float> channels(bytes.size() / sizeof(std::uint16_t));
    for (std::size_t channel = 0; channel < channels.size(); ++channel)
    {
        std::uint16_t half = 0;
        std::memcpy(&half, bytes.data() + channel * sizeof(half), sizeof(half));
        channels[channel] = DirectX::PackedVector::XMConvertHalfToFloat(half);
    }
    return channels;
}

std::vector<float> Renderer::read_scene_color()
{
    return decode_hdr(read_texture(scene_color_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE));
}

std::vector<float> Renderer::read_volumetrics()
{
    return decode_hdr(read_texture(volumetrics_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE));
}

std::vector<std::uint8_t> Renderer::read_presented_color()
{
    return read_texture(render_targets_[last_presented_buffer_].Get(), D3D12_RESOURCE_STATE_PRESENT);
}

std::vector<std::uint8_t> Renderer::read_texture(ID3D12Resource* texture, D3D12_RESOURCE_STATES state)
{
    wait_for_gpu();
    const auto desc = texture->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT64 byte_count = 0;
    device_->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, nullptr, nullptr, &byte_count);
    D3D12_RESOURCE_DESC buffer_desc{};
    buffer_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    buffer_desc.Width = byte_count;
    buffer_desc.Height = buffer_desc.DepthOrArraySize = buffer_desc.MipLevels = 1;
    buffer_desc.SampleDesc.Count = 1;
    buffer_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_READBACK;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    ComPtr<ID3D12Resource> readback;
    throw_if_failed(device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer_desc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readback)), "Failed to create depth readback.");
    throw_if_failed(current_frame_resources().command_allocator->Reset(), "Failed to reset readback allocator.");
    throw_if_failed(command_list_->Reset(current_frame_resources().command_allocator.Get(), nullptr),
        "Failed to reset readback commands.");
    auto barrier = transition_barrier(texture,
        state, D3D12_RESOURCE_STATE_COPY_SOURCE);
    command_list_->ResourceBarrier(1, &barrier);
    D3D12_TEXTURE_COPY_LOCATION source{};
    source.pResource = texture;
    source.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    D3D12_TEXTURE_COPY_LOCATION destination{};
    destination.pResource = readback.Get();
    destination.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    destination.PlacedFootprint = footprint;
    command_list_->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
    barrier = transition_barrier(texture,
        D3D12_RESOURCE_STATE_COPY_SOURCE, state);
    command_list_->ResourceBarrier(1, &barrier);
    throw_if_failed(command_list_->Close(), "Failed to close depth readback.");
    ID3D12CommandList* lists[] = {command_list_.Get()};
    command_queue_->ExecuteCommandLists(1, lists);
    wait_for_gpu();
    void* bytes = nullptr;
    const D3D12_RANGE range{0, SIZE_T(byte_count)};
    throw_if_failed(readback->Map(0, &range, &bytes), "Failed to map depth readback.");
    UINT bytes_per_pixel = 0;
    switch (desc.Format)
    {
    case DXGI_FORMAT_R16G16B16A16_FLOAT: bytes_per_pixel = 8; break;
    case DXGI_FORMAT_R32_TYPELESS:
    case DXGI_FORMAT_R32_FLOAT:
    case DXGI_FORMAT_R8G8B8A8_UNORM: bytes_per_pixel = 4; break;
    default: throw std::runtime_error("Unsupported diagnostic texture format.");
    }
    const auto row_bytes = std::size_t(desc.Width) * bytes_per_pixel;
    const UINT depth = footprint.Footprint.Depth;
    const std::size_t slice_pitch = std::size_t(footprint.Footprint.RowPitch) * footprint.Footprint.Height;
    std::vector<std::uint8_t> pixels(row_bytes * desc.Height * depth);
    for (UINT z = 0; z < depth; ++z)
        for (UINT row = 0; row < desc.Height; ++row)
            std::memcpy(pixels.data() + (std::size_t(z) * desc.Height + row) * row_bytes,
                static_cast<const std::uint8_t*>(bytes) + footprint.Offset + z * slice_pitch +
                    std::size_t(row) * footprint.Footprint.RowPitch, row_bytes);
    const D3D12_RANGE no_writes{0, 0};
    readback->Unmap(0, &no_writes);
    return pixels;
}
}
