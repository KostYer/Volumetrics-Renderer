#pragma once

#include "assets/mesh_data.h"
#include <filesystem>
#include <string>

namespace vr
{
struct ImportedMesh
{
    std::string name;
    MeshData geometry;
    // Linear glTF base color, kept per primitive for the existing draw tint.
    float base_color[4] = {1, 1, 1, 1};
};

struct ImportedScene
{
    // Static node transforms are baked into these meshes; no runtime hierarchy yet.
    std::vector<ImportedMesh> meshes;
    float bounds_min[3]{};
    float bounds_max[3]{};
};

// Embedded, uncompressed GLB triangles with material base-color factors.
// Textures, other material properties, and animation are not imported.
// Converts right-handed glTF positions/normals to our left-handed world (negate Z).
ImportedScene load_glb_scene(const std::filesystem::path& path);
}
