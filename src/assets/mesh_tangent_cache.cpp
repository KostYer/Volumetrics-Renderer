#include "assets/mesh_tangent_cache.h"
#include "assets/mesh_tangents.h"
#include "assets/asset_cache.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>

namespace vr
{
namespace
{
// Local disposable format, not an interchange format. Bump version when the
// generator, MikkTSpace version, or interpretation/layout of Vertex changes.
constexpr std::uint64_t cache_magic = 0x565254414e47454e;
constexpr std::uint64_t cache_version = 2;
using Header = std::array<std::uint64_t, 8>;
static_assert(std::is_trivially_copyable_v<Vertex>);

std::uint64_t mesh_hash(const MeshData& mesh)
{
    const std::uint64_t counts[]{mesh.vertices.size(), mesh.indices.size()};
    auto hash = cache_hash_bytes(14695981039346656037ull, counts, sizeof(counts));
    // Include all attributes, not just N/UV: cached split vertices must retain
    // current positions, color and other texture coordinates as well.
    hash = cache_hash_bytes(hash, mesh.vertices.data(), mesh.vertices.size() * sizeof(Vertex));
    return cache_hash_bytes(hash, mesh.indices.data(), mesh.indices.size() * sizeof(std::uint32_t));
}

bool load_cache(const std::filesystem::path& path, std::uint64_t key, MeshData& mesh)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return false;
    const auto size = file.tellg();
    file.seekg(0);
    Header header{};
    if (!file.read(reinterpret_cast<char*>(header.data()), sizeof(header))) return false;
    const auto vertex_count = header[4];
    const auto index_count = header[5];
    if (header[0] != cache_magic || header[1] != cache_version ||
        header[2] != sizeof(Vertex) || header[3] != key || header[7] != mesh.vertices.size() ||
        vertex_count < mesh.vertices.size() || vertex_count > mesh.vertices.size() + mesh.indices.size() ||
        vertex_count > (std::numeric_limits<std::uint32_t>::max)() / sizeof(Vertex) ||
        index_count != mesh.indices.size()) return false;
    const auto vertex_bytes = vertex_count * sizeof(Vertex);
    const auto index_bytes = index_count * sizeof(std::uint32_t);
    if (size != static_cast<std::streamoff>(sizeof(header) + vertex_bytes + index_bytes)) return false;

    MeshData cached;
    cached.vertices.resize(static_cast<std::size_t>(vertex_count));
    cached.indices.resize(static_cast<std::size_t>(index_count));
    if (!file.read(reinterpret_cast<char*>(cached.vertices.data()), static_cast<std::streamsize>(vertex_bytes)) ||
        !file.read(reinterpret_cast<char*>(cached.indices.data()), static_cast<std::streamsize>(index_bytes)) ||
        mesh_hash(cached) != header[6]) return false;
    if (std::any_of(cached.indices.begin(), cached.indices.end(),
        [vertex_count](std::uint32_t index) { return index >= vertex_count; })) return false;
    mesh = std::move(cached);
    return true;
}

void save_cache(const std::filesystem::path& path, std::uint64_t key,
    std::size_t source_vertices, const MeshData& mesh)
{
    write_cache_file(path, [&](std::ostream& file) {
        const Header header{cache_magic, cache_version, sizeof(Vertex), key,
            mesh.vertices.size(), mesh.indices.size(), mesh_hash(mesh), source_vertices};
        file.write(reinterpret_cast<const char*>(header.data()), sizeof(header));
        file.write(reinterpret_cast<const char*>(mesh.vertices.data()),
            static_cast<std::streamsize>(mesh.vertices.size() * sizeof(Vertex)));
        file.write(reinterpret_cast<const char*>(mesh.indices.data()),
            static_cast<std::streamsize>(mesh.indices.size() * sizeof(std::uint32_t)));
    });
}
}

bool generate_mesh_tangents_cached(MeshData& mesh, const std::filesystem::path& directory)
{
    std::filesystem::path path;
    std::uint64_t key = 0;
    try
    {
        if (!directory.empty())
        {
            key = mesh_hash(mesh);
            path = cache_file_path(directory, cache_version, key);
            if (load_cache(path, key, mesh)) return true;
        }
    }
    catch (const std::exception&) { /* Missing/unusable cache must not block import. */ }
    const auto source_vertices = mesh.vertices.size();
    generate_mesh_tangents(mesh);
    if (!path.empty()) save_cache(path, key, source_vertices, mesh);
    return false;
}
}
