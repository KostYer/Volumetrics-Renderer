#pragma once

#include <string>
#include <cstdint>

namespace vr
{
// CPU material parameters; the renderer packs needed values into GPU constants.
struct Material
{
    std::string name;
    float base_color[4] = {1, 1, 1, 1}; // Linear RGB and alpha.
    float emission[3]{}; // Linear HDR RGB, including authored strength.
    int base_color_image = -1; // Index in ImportedScene::images; -1 uses white.
    bool double_sided = false;
    float alpha_cutoff = -1.0f; // Negative = opaque; otherwise glTF MASK.
    bool autumn_leaves = false; // Requested approximation for the authored "leaf autumn" material.
    std::uint32_t wrap_u = 10497; // glTF REPEAT (CLAMP_TO_EDGE=33071, MIRRORED_REPEAT=33648).
    std::uint32_t wrap_v = 10497;
    float roughness_factor = 1.0f; // glTF default; 0=smooth, 1=rough. Sent as material_params.z.
    int roughness_image = -1; // Green channel of glTF metallicRoughnessTexture; -1 uses white.
    std::uint32_t roughness_wrap_u = 10497;
    std::uint32_t roughness_wrap_v = 10497;
    int normal_image = -1; // Linear RGB direction data; absent map uses mesh normal.
    float normal_scale = 1.0f; // glTF scale: multiply decoded XY, then normalize.
    std::uint32_t normal_wrap_u = 10497;
    std::uint32_t normal_wrap_v = 10497;
    float specular_strength = 0.35f;
    float point_specular_limit = 0.0f; // Positive enables soft, bounded point highlights.
};
}
