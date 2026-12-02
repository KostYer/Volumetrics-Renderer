#pragma once

#include "assets/mesh_data.h"
#include <filesystem>

namespace vr
{
// Input must be the validated, transformed mesh before tangent generation.
// Cache the full result because MikkTSpace can split vertices at tangent seams.
// Returns true on a disk hit; any cache failure falls back to normal generation.
bool generate_mesh_tangents_cached(MeshData& mesh, const std::filesystem::path& directory);
}
