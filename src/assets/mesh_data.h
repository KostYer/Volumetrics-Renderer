#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace vr
{
struct Vertex
{
    float position[3];
    float normal[3];
    float uv[2];
    float color[4];
    float roughness_uv[2]{};
    float normal_uv[2]{};
    float tangent[4]{1, 0, 0, 1}; // XYZ tangent; W sign reconstructs B = W * cross(N, T).
};

static_assert(std::is_standard_layout_v<Vertex>, "Vertex must keep a predictable memory layout.");
static_assert(offsetof(Vertex, position) == 0);
static_assert(offsetof(Vertex, normal) == sizeof(float) * 3);
static_assert(offsetof(Vertex, uv) == sizeof(float) * 6);
static_assert(offsetof(Vertex, color) == sizeof(float) * 8);
static_assert(offsetof(Vertex, roughness_uv) == sizeof(float) * 12);
static_assert(offsetof(Vertex, normal_uv) == sizeof(float) * 14);
static_assert(offsetof(Vertex, tangent) == sizeof(float) * 16);
static_assert(sizeof(Vertex) == sizeof(float) * 20);

// CPU-owned data. GPU resources are created separately by Renderer.
struct MeshData
{
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};

MeshData make_cube_mesh();
MeshData make_pyramid_mesh();
std::vector<std::uint32_t> make_checker_pixels(std::uint32_t width, std::uint32_t height);
}
