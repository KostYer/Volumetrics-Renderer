#pragma once

#include "assets/mesh_data.h"
#include "math/transforms.h"
#include "scene/material.h"
#include <cstddef>
#include <filesystem>
#include <string>

namespace vr
{
struct ImportedImage
{
    std::string name;
    std::vector<std::uint8_t> encoded_bytes;
    bool srgb = true; // Color images decode sRGB; roughness/normal images contain linear data.
};

struct ImportedMesh
{
    std::string name;
    MeshData geometry;
    std::size_t material_index = 0;
    // Empty for a single baked draw. Otherwise one model matrix per placement.
    std::vector<Mat4> placements;
    float local_min[3]{}, local_max[3]{};
};

struct ImportedFogBox
{
    std::string name;
    // Bounds stay in authored mesh coordinates; transform accepts renderer world coordinates.
    float bounds_min[3]{};
    float bounds_max[3]{};
    float world_to_local[3][4]{};
};

struct ImportedScene
{
    // One entry per decoded primitive, not necessarily per draw.
    std::vector<ImportedMesh> meshes;
    // Slot 0 is the white fallback; authored material i occupies slot i + 1.
    std::vector<Material> materials;
    // Base-color, roughness and normal images, deduplicated by source and color/data role.
    std::vector<ImportedImage> images;
    std::vector<ImportedFogBox> fog_boxes;
    float bounds_min[3]{};
    float bounds_max[3]{};
};

// Embedded static GLB triangles, color/roughness/normal images and independent UV transforms.
// Non-PBR: metallic channel and specular/IOR maps are unused.
// Converts right-handed glTF positions/normals to our left-handed world (negate Z).
enum class MeshPlacement { share_repeated, bake_all };
ImportedScene load_glb_scene(const std::filesystem::path& path,
    MeshPlacement placement = MeshPlacement::share_repeated);
}
