#include "assets/gltf_import.h"

#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
bool near(float a, float b) { return std::abs(a - b) < 0.0001f; }

std::uint32_t read_u32(const std::vector<char>& bytes, std::size_t offset)
{
    std::uint32_t result;
    std::memcpy(&result, bytes.data() + offset, 4);
    return result;
}
void append_u32(std::vector<char>& bytes, std::uint32_t value)
{
    const auto* begin = reinterpret_cast<const char*>(&value);
    bytes.insert(bytes.end(), begin, begin + 4);
}
// Mutate only temporary test copies of the user's real GLB, never the source asset.
std::vector<char> edit_json(const std::vector<char>& bytes, const std::string& before, const std::string& after)
{
    const auto old_size = read_u32(bytes, 12);
    std::string json(bytes.data() + 20, old_size);
    const auto pos = json.find(before);
    require(pos != std::string::npos, "Fixture JSON pattern changed");
    json.replace(pos, before.size(), after);
    while (json.size() % 4) json.push_back(' ');
    std::vector<char> result;
    append_u32(result, 0x46546c67);
    append_u32(result, 2);
    append_u32(result, static_cast<std::uint32_t>(bytes.size() - old_size + json.size()));
    append_u32(result, static_cast<std::uint32_t>(json.size()));
    append_u32(result, 0x4e4f534a);
    result.insert(result.end(), json.begin(), json.end());
    result.insert(result.end(), bytes.begin() + 20 + old_size, bytes.end());
    return result;
}
void write_file(const std::filesystem::path& path, const std::vector<char>& bytes)
{
    std::ofstream output(path, std::ios::binary);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    require(output.good(), "Cannot write test fixture");
}
void reject(const std::filesystem::path& path, const std::vector<char>& bytes, const char* expected)
{
    write_file(path, bytes);
    try { (void)vr::load_glb_scene(path); }
    catch (const std::runtime_error& error)
    {
        require(std::string(error.what()).find(expected) != std::string::npos, "Unexpected import error");
        return;
    }
    throw std::runtime_error("Invalid GLB was accepted");
}
}

int main(int argc, char** argv)
{
    try
    {
        require(argc > 0, "Missing executable path");
        const auto directory = std::filesystem::absolute(argv[0]).parent_path();
        const auto source = directory / "assets/scenes/ObjectsSet1.glb";
        const auto scratch = directory / "import-test-fixture.glb";
        std::ifstream input(source, std::ios::binary);
        const std::vector<char> original{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
        require(original.size() > 1000, "Missing source scene");
        const auto baseline = vr::load_glb_scene(source);
        require(baseline.materials.size() == 4 && baseline.materials[0].name == "Default" &&
            baseline.materials[1].name == "Material" && baseline.materials[2].name == "Material.002" &&
            baseline.materials[3].name == "Material.003", "Authored material table / fallback changed");
        constexpr std::size_t expected_materials[]{1, 0, 2, 3};
        for (std::size_t i = 0; i < baseline.meshes.size(); ++i)
            require(baseline.meshes[i].material_index == expected_materials[i], "Material assignment changed");
        for (float channel : baseline.materials[0].base_color)
            require(near(channel, 1), "Missing material fallback should be white");
        write_file(scratch, edit_json(original, "\"material\":1", "\"material\":0"));
        const auto shared = vr::load_glb_scene(scratch);
        require(shared.meshes[0].material_index == shared.meshes[2].material_index &&
            shared.materials.size() == baseline.materials.size(),
            "Shared authored material was duplicated per mesh");

        reject(scratch, std::vector<char>(original.begin(), original.begin() + 16), "Invalid GLB size");
        reject(scratch, edit_json(original, "\"NORMAL\":1", "\"_IGNORED\":1"), "POSITION/NORMAL");
        reject(scratch, edit_json(original, "\"name\":\"Cube\"", "\"name\":\"Cube\",\"scale\":[0,1,1]"), "singular");
        reject(scratch, edit_json(original, "\"byteOffset\":0", "\"byteOffset\":99999999"), "Buffer view exceeds");
        auto bad_index = original;
        // First mesh's index buffer is at embedded-buffer byte 768 in this fixture.
        const auto binary_start = 20 + read_u32(original, 12) + 8;
        bad_index[binary_start + 768] = static_cast<char>(255);
        bad_index[binary_start + 769] = static_cast<char>(255);
        reject(scratch, bad_index, "Invalid glTF accessors");

        const auto transformed_bytes = edit_json(original, "\"name\":\"Icosphere\"",
            "\"name\":\"Icosphere\",\"scale\":[-1,2,0.5],\"translation\":[2,3,4]");
        write_file(scratch, transformed_bytes);
        const auto transformed = vr::load_glb_scene(scratch);
        const auto& base = baseline.meshes[2].geometry;
        const auto& moved = transformed.meshes[2].geometry;
        for (std::size_t i = 0; i < base.vertices.size(); ++i)
        {
            const auto& a = base.vertices[i];
            const auto& b = moved.vertices[i];
            require(near(b.position[0], -a.position[0]+2) && near(b.position[1], a.position[1]*2+3) &&
                near(b.position[2], a.position[2]*0.5f-4), "Node TRS / handedness conversion failed");
            const float n[]{-a.normal[0], a.normal[1]*0.5f, a.normal[2]*2};
            const float length = std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
            for (int axis = 0; axis < 3; ++axis)
                require(near(b.normal[axis], n[axis]/length), "Nonuniform normal transform failed");
        }
        require(moved.indices[1] == base.indices[2] && moved.indices[2] == base.indices[1],
            "Mirrored node winding failed");

        auto parent_bytes = edit_json(original, "\"nodes\":[0,1,2,3]", "\"nodes\":[0,1,3]");
        parent_bytes = edit_json(parent_bytes, "\"name\":\"Cube\"",
            "\"name\":\"Cube\",\"translation\":[2,3,4],\"children\":[2]");
        write_file(scratch, parent_bytes);
        const auto parented = vr::load_glb_scene(scratch);
        require(parented.meshes[1].name == "Icosphere", "Selected scene traversal order failed");
        require(near(parented.meshes[1].geometry.vertices[0].position[0], base.vertices[0].position[0]+2) &&
            near(parented.meshes[1].geometry.vertices[0].position[2], base.vertices[0].position[2]-4),
            "Parent transform was not applied");
        std::filesystem::remove(scratch);
        std::cout << "GLB errors, node hierarchy, mirrored/nonuniform transforms and normals passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
