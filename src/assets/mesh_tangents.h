#pragma once

#include "assets/mesh_data.h"

namespace vr
{
// Generate against baked positions/normals and the normal map's final UVs.
// Split shared vertices wherever MikkTSpace produces different per-corner frames.
void generate_mesh_tangents(MeshData& mesh);
}
