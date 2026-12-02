#include "assets/mesh_tangents.h"
#include "mikktspace.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace vr
{
namespace
{
struct TangentContext
{
    MeshData& mesh;
    std::vector<std::array<float, 4>> corners;
};

TangentContext& data(const SMikkTSpaceContext* context)
{
    return *static_cast<TangentContext*>(context->m_pUserData);
}

const Vertex& corner(const SMikkTSpaceContext* context, int face, int vertex)
{
    const auto& mesh = data(context).mesh;
    return mesh.vertices[mesh.indices[std::size_t(face) * 3 + vertex]];
}
}

void generate_mesh_tangents(MeshData& mesh)
{
    if (mesh.indices.size() / 3 > std::size_t((std::numeric_limits<int>::max)()))
        throw std::runtime_error("Too many triangles for tangent generation.");
    TangentContext input{mesh, std::vector<std::array<float, 4>>(mesh.indices.size())};
    SMikkTSpaceInterface callbacks{};
    callbacks.m_getNumFaces = [](const SMikkTSpaceContext* c) {
        return static_cast<int>(data(c).mesh.indices.size() / 3);
    };
    callbacks.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, int) { return 3; };
    callbacks.m_getPosition = [](const SMikkTSpaceContext* c, float out[], int f, int v) {
        std::copy_n(corner(c, f, v).position, 3, out);
    };
    callbacks.m_getNormal = [](const SMikkTSpaceContext* c, float out[], int f, int v) {
        std::copy_n(corner(c, f, v).normal, 3, out);
    };
    callbacks.m_getTexCoord = [](const SMikkTSpaceContext* c, float out[], int f, int v) {
        std::copy_n(corner(c, f, v).normal_uv, 2, out);
    };
    callbacks.m_setTSpaceBasic = [](const SMikkTSpaceContext* c, const float t[], float sign, int f, int v) {
        data(c).corners[std::size_t(f) * 3 + v] = {t[0], t[1], t[2], sign};
    };
    SMikkTSpaceContext context{&callbacks, &input};
    if (!genTangSpaceDefault(&context)) throw std::runtime_error("Cannot generate mesh tangents.");

    // MikkTSpace returns a frame per corner, not per source vertex. Never average
    // incompatible frames (especially mirrored UV signs) back into one vertex.
    const auto source_count = mesh.vertices.size();
    std::vector<std::vector<std::uint32_t>> variants(source_count);
    for (std::size_t corner_index = 0; corner_index < mesh.indices.size(); ++corner_index)
    {
        const auto source = mesh.indices[corner_index];
        auto tangent = input.corners[corner_index];
        const auto& normal = mesh.vertices[source].normal;
        float projection = 0;
        for (int axis = 0; axis < 3; ++axis) projection += normal[axis] * tangent[axis];
        float length_squared = 0;
        for (int axis = 0; axis < 3; ++axis)
        {
            tangent[axis] -= projection * normal[axis];
            length_squared += tangent[axis] * tangent[axis];
        }
        if (!std::isfinite(length_squared) || length_squared < 1e-12f)
        {
            // Completely degenerate UVs cannot encode an orientation. Supply a
            // stable perpendicular basis rather than emitting NaNs into lighting.
            const int helper_axis = std::abs(normal[1]) < 0.9f ? 1 : 0;
            for (int axis = 0; axis < 3; ++axis)
                tangent[axis] = (axis == helper_axis ? 1.0f : 0.0f) - normal[helper_axis] * normal[axis];
            length_squared = tangent[0]*tangent[0] + tangent[1]*tangent[1] + tangent[2]*tangent[2];
        }
        for (int axis = 0; axis < 3; ++axis) tangent[axis] /= std::sqrt(length_squared);
        tangent[3] = tangent[3] < 0 ? -1.0f : 1.0f;
        auto& choices = variants[source];
        auto found = std::find_if(choices.begin(), choices.end(), [&](std::uint32_t index) {
            return std::equal(tangent.begin(), tangent.end(), mesh.vertices[index].tangent);
        });
        if (found != choices.end()) mesh.indices[corner_index] = *found;
        else
        {
            auto destination = source;
            if (!choices.empty())
            {
                if (mesh.vertices.size() >= (std::numeric_limits<std::uint32_t>::max)() / sizeof(Vertex))
                    throw std::runtime_error("Tangent seams exceed the GPU vertex buffer limit.");
                destination = static_cast<std::uint32_t>(mesh.vertices.size());
                const Vertex copy = mesh.vertices[source];
                mesh.vertices.push_back(copy);
            }
            std::copy(tangent.begin(), tangent.end(), mesh.vertices[destination].tangent);
            choices.push_back(destination);
            mesh.indices[corner_index] = destination;
        }
    }
}
}
