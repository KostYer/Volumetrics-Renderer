#include "assets/mesh_tangent_cache.h"
#include "assets/mesh_tangents.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

struct Scratch
{
    std::filesystem::path directory;
    Scratch()
    {
        directory = std::filesystem::temp_directory_path() /
            ("vr-tangent-cache-test-" + std::to_string(std::random_device{}()));
        require(std::filesystem::create_directory(directory), "Cannot create isolated cache test directory");
    }
    ~Scratch()
    {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }
};

vr::MeshData fixture()
{
    vr::MeshData mesh;
    mesh.vertices.resize(4);
    const float positions[4][3]{{0,0,0},{1,0,0},{0,1,0},{-1,0,0}};
    const float uvs[4][2]{{0,0},{1,0},{0,1},{1,0}};
    for (int i = 0; i < 4; ++i)
    {
        std::copy_n(positions[i], 3, mesh.vertices[i].position);
        mesh.vertices[i].normal[2] = 1;
        std::copy_n(uvs[i], 2, mesh.vertices[i].normal_uv);
        mesh.vertices[i].color[0] = float(i) / 4;
    }
    mesh.indices = {0,1,2, 0,2,3};
    return mesh;
}

bool equal(const vr::MeshData& a, const vr::MeshData& b)
{
    return a.indices == b.indices && a.vertices.size() == b.vertices.size() &&
        std::memcmp(a.vertices.data(), b.vertices.data(), a.vertices.size() * sizeof(vr::Vertex)) == 0;
}

void check_miss_then_hit(const vr::MeshData& source, const std::filesystem::path& directory)
{
    auto expected = source;
    vr::generate_mesh_tangents(expected);
    auto cold = source;
    require(!vr::generate_mesh_tangents_cached(cold, directory), "Changed input incorrectly reused a cache entry");
    require(equal(cold, expected), "Cache miss changed tangent generation");
    auto warm = source;
    require(vr::generate_mesh_tangents_cached(warm, directory), "Identical input did not reuse the disk cache");
    require(equal(warm, expected), "Disk hit lost attributes, seam vertices, indices or handedness");
}
}

int main()
{
    try
    {
        Scratch scratch;
        const auto directory = scratch.directory / "tangents";
        const auto source = fixture();
        auto expected = source;
        vr::generate_mesh_tangents(expected);
        require(expected.vertices.size() == 6, "Fixture no longer exercises split mirrored seams");
        check_miss_then_hit(source, directory);
        const auto entry = std::filesystem::directory_iterator(directory)->path();

        // Same counts and filename-independent content key: each relevant change
        // must miss, including attributes copied into the cached seam vertices.
        auto changed = source;
        changed.vertices[1].position[0] = 2;
        check_miss_then_hit(changed, directory);
        changed = source;
        changed.vertices[0].normal[0] = 0.6f;
        changed.vertices[0].normal[2] = 0.8f;
        check_miss_then_hit(changed, directory);
        changed = source;
        changed.vertices[1].normal_uv[0] = -1;
        check_miss_then_hit(changed, directory);
        changed = source;
        std::swap(changed.indices[1], changed.indices[2]);
        check_miss_then_hit(changed, directory);
        changed = source;
        changed.vertices[0].color[0] = 0.75f;
        changed.vertices[0].roughness_uv[1] = 0.25f;
        check_miss_then_hit(changed, directory);

        // Corrupt payload, truncate, stale format, and bogus allocation count.
        // Each bad entry must be regenerated AND replaced with a reusable file.
        {
            std::fstream file(entry, std::ios::binary | std::ios::in | std::ios::out);
            file.seekp(-1, std::ios::end);
            file.put(char{127});
        }
        check_miss_then_hit(source, directory);
        std::filesystem::resize_file(entry, 12);
        check_miss_then_hit(source, directory);
        for (const auto field : {1, 4})
        {
            std::fstream file(entry, std::ios::binary | std::ios::in | std::ios::out);
            const std::uint64_t invalid = (std::numeric_limits<std::uint64_t>::max)();
            file.seekp(field * sizeof(std::uint64_t));
            file.write(reinterpret_cast<const char*>(&invalid), sizeof(invalid));
            file.close();
            check_miss_then_hit(source, directory);
        }
        // A file in place of a directory is an OS-independent storage failure.
        const auto blocked = scratch.directory / "blocked";
        { std::ofstream file(blocked); file << "not a directory"; }
        for (const auto& unavailable : {blocked / "tangents", std::filesystem::path{}})
        {
            auto mesh = source;
            require(!vr::generate_mesh_tangents_cached(mesh, unavailable) && equal(mesh, expected),
                "Unavailable/disabled cache must preserve working import");
        }
        std::cout << "Disk reuse, split seams, content invalidation, corruption recovery and unavailable storage passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
