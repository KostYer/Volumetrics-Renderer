#pragma once

#include "assets/mesh_data.h"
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
    bool srgb = true; // Color images decode sRGB; roughness images contain linear data.
};

struct ImportedMesh
{
    std::string name;
    MeshData geometry;
    std::size_t material_index = 0;
};

struct ImportedScene
{
    // Static node transforms are baked into these meshes; no runtime hierarchy yet.
    std::vector<ImportedMesh> meshes;
    // Slot 0 is the white fallback; authored material i occupies slot i + 1.
    std::vector<Material> materials;
    // Base-color and roughness images, deduplicated by source image and color/data role.
    std::vector<ImportedImage> images;
    float bounds_min[3]{};
    float bounds_max[3]{};
};

// Embedded static GLB triangles, base-color/roughness images and independent UV transforms.
// Non-PBR: metallic channel is unused; normal/specular/IOR maps are not imported.
// Converts right-handed glTF positions/normals to our left-handed world (negate Z).
ImportedScene load_glb_scene(const std::filesystem::path& path);
}
