#pragma once

#include "assets/mesh_data.h"
#include "scene/scene.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

namespace vr
{
using Microsoft::WRL::ComPtr;

constexpr UINT frame_count = 2;
constexpr UINT draw_count = static_cast<UINT>(Scene::object_count);
constexpr UINT checker_texture_width = 64;
constexpr UINT checker_texture_height = 64;
constexpr UINT window_width = 960;
constexpr UINT window_height = 540;
constexpr DXGI_FORMAT back_buffer_format = DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr DXGI_FORMAT depth_buffer_format = DXGI_FORMAT_D32_FLOAT;
constexpr DXGI_FORMAT checker_texture_format = DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr DXGI_FORMAT desaturate_texture_format = DXGI_FORMAT_R8G8B8A8_UNORM;

struct DrawConstants
{
    float model[4][4];
    float color_tint[4];
    float uv_scale_offset[4]; // XY: scale, ZW: offset, matching the HLSL float4.
    std::uint32_t use_clamp_sampler;
    std::uint32_t use_linear_filter;
    std::uint32_t sampler_padding[2]; // Complete the matching HLSL 16-byte row.
};

static_assert(std::is_standard_layout_v<DrawConstants>);
static_assert(offsetof(DrawConstants, uv_scale_offset) == 80);
static_assert(offsetof(DrawConstants, use_clamp_sampler) == 96);
static_assert(offsetof(DrawConstants, use_linear_filter) == 100);
static_assert(sizeof(DrawConstants) == 112);

struct FrameShaderConstants
{
    float view_projection[4][4];
    float light_direction[4];
    float ambient_light[4];
    float direct_light[4];
};

struct MeshGeometry
{
    ComPtr<ID3D12Resource> vertex_buffer;
    ComPtr<ID3D12Resource> index_buffer;
    D3D12_VERTEX_BUFFER_VIEW vertex_buffer_view{};
    D3D12_INDEX_BUFFER_VIEW index_buffer_view{};
    UINT index_count = 0;
};

struct DrawItem
{
    const MeshGeometry* mesh = nullptr;
    UINT draw_constant_index = 0;
};

struct FrameResources
{
    ComPtr<ID3D12CommandAllocator> command_allocator;
    ComPtr<ID3D12Resource> frame_constant_buffer;
    ComPtr<ID3D12Resource> draw_constant_buffer;
    std::uint8_t* frame_constants = nullptr;
    std::uint8_t* draw_constants = nullptr;
    std::uint64_t fence_value = 0;
};

constexpr UINT align_to_constant_buffer_size(UINT byte_count)
{
    return (byte_count + 255U) & ~255U;
}

constexpr UINT draw_constant_stride = align_to_constant_buffer_size(sizeof(DrawConstants));
constexpr UINT frame_constant_stride = align_to_constant_buffer_size(sizeof(FrameShaderConstants));
}
