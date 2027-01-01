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
constexpr UINT window_width = 960;
constexpr UINT window_height = 540;
constexpr DXGI_FORMAT back_buffer_format = DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr DXGI_FORMAT depth_buffer_format = DXGI_FORMAT_D32_FLOAT;
constexpr DXGI_FORMAT scene_color_format = DXGI_FORMAT_R16G16B16A16_FLOAT;

// Fullscreen ray inputs, packed as five HLSL 16-byte constant rows.
struct CameraRayConstants
{
    float camera_world_position[3];
    float ray_preview_enabled;
    float camera_world_right[3];
    float ray_half_width;
    float camera_world_up[3];
    float ray_half_height;
    float camera_world_forward[3];
    float padding;
    float depth_projection_a;
    float depth_projection_b;
    float far_plane;
    float depth_padding;
};
static_assert(std::is_standard_layout_v<CameraRayConstants>);
static_assert(sizeof(CameraRayConstants) == 80);
static_assert(offsetof(CameraRayConstants, depth_projection_a) == 64);
static_assert(offsetof(CameraRayConstants, camera_world_right) == 16);
static_assert(offsetof(CameraRayConstants, camera_world_up) == 32);
static_assert(offsetof(CameraRayConstants, camera_world_forward) == 48);

struct FogBoxConstants
{
    float world_to_local[3][4]{};
    float bounds_min[3]{};
    float density_profile = 0; // 0 absent, 1 authored box, 2 continuous Orbit disk, 3 global uniform
    float bounds_max[3]{};
    float preview_enabled = 0;
};
static_assert(sizeof(FogBoxConstants) == 80);
static_assert(offsetof(FogBoxConstants, bounds_min) == 48);
static_assert(offsetof(FogBoxConstants, bounds_max) == 64);

// Shared by CPU animation and shader mapping; one full repeating density tile.
inline constexpr float fog_tile_length_world = 40.0f;

// Artistic conversion from the non-PBR surface light's relative units to fog illumination.
// Keep the normalized phase function intact; tune incident light instead.
inline constexpr float default_fog_light_multiplier =  1.0f;//12.0f;

struct FogOpticsConstants
{
    float extinction_per_world_unit = 0.08f; // At density1: absorption + out-scattering.
    float scattering_albedo = 0.9f; // Scattering / extinction; the rest is absorption.
    float phase_g = 0.0f; // -0.8..0.8: backward / isotropic / forward scattering.
};
static_assert(sizeof(FogOpticsConstants) == 12);
static_assert(offsetof(FogOpticsConstants, scattering_albedo) == 4);
static_assert(offsetof(FogOpticsConstants, phase_g) == 8);

struct DensitySliceConstants
{
    std::uint32_t slice_index;
    std::uint32_t texture_depth;
    float fog_scroll_offset;
    float tile_length_world = fog_tile_length_world;
};
static_assert(sizeof(DensitySliceConstants) == 16);
static_assert(offsetof(DensitySliceConstants, fog_scroll_offset) == 8);
static_assert(offsetof(DensitySliceConstants, tile_length_world) == 12);

struct DrawConstants
{
    float model[4][4];
    float color_tint[4];
    float material_params[4]; // X=alpha cutoff, Y=double-sided, Z=roughness, W=normal scale (0 if absent).
    float leaf_params[2]; // X=autumn recolor enabled; Y=world-space noise scale.
    float point_specular_limit;
    float foliage_phase; // Negative disables wind for this draw.
    float emission[3]; // Linear HDR RGB.
    float specular_strength;
};

static_assert(std::is_standard_layout_v<DrawConstants>);
static_assert(offsetof(DrawConstants, color_tint) == 64);
static_assert(offsetof(DrawConstants, material_params) == 80);
static_assert(offsetof(DrawConstants, leaf_params) == 96);
static_assert(offsetof(DrawConstants, point_specular_limit) == 104);
static_assert(offsetof(DrawConstants, foliage_phase) == 108);
static_assert(offsetof(DrawConstants, emission) == 112);
static_assert(sizeof(DrawConstants) == 128);

struct FrameShaderConstants
{
    float view_projection[4][4];
    float light_direction[4];
    float ambient_light[4];
    float direct_light[4];
    float camera_position_world[4];
    float point_position_world[4];
    float point_light[4];
    float spot_position_world[4];
    float spot_direction_world[4];
    float spot_light[4];
    float spot_cone[4];
    float light_view_projection[4][4];
    float fog_direct_light[4]; // RGB = directional color, A = intensity * fog light multiplier.
    std::uint32_t additive_shafts_enabled;
    std::uint32_t adaptive_shafts_enabled;
    float shaft_softness;
    std::uint32_t orbit_shadows;
    float orbit_shadow_near_plane;
    float orbit_tilt_degrees;
    std::uint32_t fine_fog_shadows;
    std::uint32_t shadow_suppression;
};

static_assert(std::is_standard_layout_v<FrameShaderConstants>);
static_assert(offsetof(FrameShaderConstants, camera_position_world) == 112);
static_assert(offsetof(FrameShaderConstants, point_position_world) == 128);
static_assert(offsetof(FrameShaderConstants, point_light) == 144);
static_assert(offsetof(FrameShaderConstants, spot_position_world) == 160);
static_assert(offsetof(FrameShaderConstants, spot_direction_world) == 176);
static_assert(offsetof(FrameShaderConstants, spot_light) == 192);
static_assert(offsetof(FrameShaderConstants, spot_cone) == 208);
static_assert(offsetof(FrameShaderConstants, light_view_projection) == 224);
static_assert(offsetof(FrameShaderConstants, fog_direct_light) == 288);
static_assert(offsetof(FrameShaderConstants, additive_shafts_enabled) == 304);
static_assert(offsetof(FrameShaderConstants, adaptive_shafts_enabled) == 308);
static_assert(offsetof(FrameShaderConstants, shaft_softness) == 312);
static_assert(offsetof(FrameShaderConstants, orbit_shadow_near_plane) == 320);
static_assert(offsetof(FrameShaderConstants, orbit_tilt_degrees) == 324);
static_assert(offsetof(FrameShaderConstants, fine_fog_shadows) == 328);
static_assert(offsetof(FrameShaderConstants, shadow_suppression) == 332);
static_assert(sizeof(FrameShaderConstants) == 336);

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
