#include "assets/gltf_import.h"

#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <algorithm>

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
        const auto source = directory / "assets/scenes/scene_0.glb";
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
        require(near(baseline.materials[0].roughness_factor, 1), "Fallback roughness should be one");
        for (std::size_t i = 1; i < baseline.materials.size(); ++i)
            require(near(baseline.materials[i].roughness_factor, 0.5f), "Authored roughness was lost");
        for (const char* value : {"0", "0.25", "1"})
        {
            write_file(scratch, edit_json(original, "\"roughnessFactor\":0.5",
                std::string("\"roughnessFactor\":") + value));
            const auto varied = vr::load_glb_scene(scratch);
            require(near(varied.materials[1].roughness_factor, std::stof(value)) &&
                near(varied.materials[2].roughness_factor, 0.5f),
                "Roughness value or material association changed");
        }
        write_file(scratch, edit_json(original, ",\"roughnessFactor\":0.5", ""));
        require(near(vr::load_glb_scene(scratch).materials[1].roughness_factor, 1),
            "Omitted roughnessFactor should use glTF default one");
        for (const char* value : {"-0.1", "1.1"})
            reject(scratch, edit_json(original, "\"roughnessFactor\":0.5",
                std::string("\"roughnessFactor\":") + value), "Material roughness");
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

        // Exercise the new real scene's 32-bit path and image/material ownership.
        const auto tree_scene = vr::load_glb_scene(directory / "assets/scenes/scene_1.glb");
        require(tree_scene.meshes.size() == 7 && tree_scene.images.size() == 9 &&
            tree_scene.materials.size() == 6, "Representative scene parts/color/roughness image selection changed");
        for (std::size_t i = 1; i < tree_scene.materials.size(); ++i)
        {
            const auto& material = tree_scene.materials[i];
            require(tree_scene.images.at(material.base_color_image).srgb, "Base color lost sRGB role");
            if (i < 5)
                require(material.roughness_image >= 0 && !tree_scene.images.at(material.roughness_image).srgb,
                    "Stone/bark roughness must use a data image");
            else require(material.roughness_image == -1, "Leaves should use roughness fallback");
        }
        std::size_t large_meshes = 0;
        for (const auto& part : tree_scene.meshes)
        {
            const auto& geometry = part.geometry;
            const auto max_index = *std::max_element(geometry.indices.begin(), geometry.indices.end());
            require(max_index < geometry.vertices.size(), "Imported index is out of range");
            if (geometry.vertices.size() > 65536)
            {
                require(max_index > 65535, "32-bit mesh indices were truncated");
                ++large_meshes;
            }
            require(tree_scene.materials.at(part.material_index).base_color_image >= 0,
                "Representative scene lost a base-color texture assignment");
        }
        require(large_meshes == 2, "Expected large bark and leaf parts");
        for (const auto& part : tree_scene.meshes)
            if (tree_scene.materials[part.material_index].roughness_image >= 0)
                for (const auto& vertex : part.geometry.vertices)
                    require(near(vertex.uv[0], vertex.roughness_uv[0]) &&
                        near(vertex.uv[1], vertex.roughness_uv[1]),
                        "Matching authored color/roughness transforms diverged");

        // Synthetic UV selection/rotation fixture: TEXCOORD_0 deliberately uses
        // normal data (valid VEC3 when unused); the texture must select set1.
        auto textured_bytes = edit_json(original,
            "\"asset\":", "\"extensionsRequired\":[\"KHR_texture_transform\"],"
            "\"images\":[{\"bufferView\":0,\"mimeType\":\"image/png\"}],"
            "\"textures\":[{\"source\":0}],\"asset\":");
        textured_bytes = edit_json(textured_bytes, "\"TEXCOORD_0\":2",
            "\"TEXCOORD_0\":1,\"TEXCOORD_1\":2");
        textured_bytes = edit_json(textured_bytes, "\"pbrMetallicRoughness\":{",
            "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0,\"texCoord\":1,"
            "\"extensions\":{\"KHR_texture_transform\":{\"offset\":[0.25,0.75],"
            "\"scale\":[2,3],\"rotation\":1.5707963267948966}}},");
        write_file(scratch, textured_bytes);
        const auto textured = vr::load_glb_scene(scratch);
        require(textured.images.size() == 1 && textured.images[0].encoded_bytes.size() == 288 &&
            textured.materials[1].base_color_image == 0, "Embedded image ownership failed");
        for (std::size_t i = 0; i < baseline.meshes[0].geometry.vertices.size(); ++i)
        {
            const auto& before = baseline.meshes[0].geometry.vertices[i];
            const auto& after = textured.meshes[0].geometry.vertices[i];
            require(near(after.uv[0], 0.25f - before.uv[1] * 3) &&
                near(after.uv[1], 0.75f + before.uv[0] * 2), "UV set1/rotation/scale/offset failed");
        }
        // One source image used as color and data requires different mip/view treatment.
        // Roughness has its own sampler and transform; transform.texCoord overrides the missing set5.
        auto roughness_bytes = edit_json(textured_bytes, "\"textures\":[{\"source\":0}]",
            "\"textures\":[{\"source\":0},{\"source\":0,\"sampler\":0}],"
            "\"samplers\":[{\"wrapS\":33071,\"wrapT\":33648}]");
        roughness_bytes = edit_json(roughness_bytes, "\"pbrMetallicRoughness\":{",
            "\"pbrMetallicRoughness\":{\"metallicRoughnessTexture\":{\"index\":1,\"texCoord\":5,"
            "\"extensions\":{\"KHR_texture_transform\":{\"texCoord\":1,\"offset\":[0.1,0.2],"
            "\"scale\":[0.5,0.75],\"rotation\":-1.5707963267948966}}},");
        write_file(scratch, roughness_bytes);
        const auto roughness_scene = vr::load_glb_scene(scratch);
        const auto& roughness_material = roughness_scene.materials[1];
        require(roughness_scene.images.size() == 2 && roughness_material.base_color_image == 0 &&
            roughness_material.roughness_image == 1 && roughness_scene.images[0].srgb &&
            !roughness_scene.images[1].srgb &&
            roughness_scene.images[0].encoded_bytes == roughness_scene.images[1].encoded_bytes,
            "Shared image must preserve distinct color/data roles");
        require(roughness_material.wrap_u == 10497 && roughness_material.wrap_v == 10497 &&
            roughness_material.roughness_wrap_u == 33071 && roughness_material.roughness_wrap_v == 33648,
            "Color and roughness sampler wrapping must remain independent");
        for (std::size_t i = 0; i < baseline.meshes[0].geometry.vertices.size(); ++i)
        {
            const auto& before = baseline.meshes[0].geometry.vertices[i];
            const auto& after = roughness_scene.meshes[0].geometry.vertices[i];
            require(near(after.roughness_uv[0], 0.1f + before.uv[1] * 0.75f) &&
                near(after.roughness_uv[1], 0.2f - before.uv[0] * 0.5f) &&
                near(after.uv[0], textured.meshes[0].geometry.vertices[i].uv[0]) &&
                near(after.uv[1], textured.meshes[0].geometry.vertices[i].uv[1]),
                "Roughness transform/UV override changed base-color coordinates");
        }
        reject(scratch, edit_json(roughness_bytes, "\"texCoord\":1,\"offset\":[0.1,0.2]",
            "\"texCoord\":5,\"offset\":[0.1,0.2]"), "Roughness texture references a missing TEXCOORD");
        auto roughness_only = edit_json(original, "\"asset\":",
            "\"images\":[{\"bufferView\":0,\"mimeType\":\"image/png\"}],"
            "\"textures\":[{\"source\":0}],\"asset\":");
        roughness_only = edit_json(roughness_only, "\"pbrMetallicRoughness\":{",
            "\"pbrMetallicRoughness\":{\"metallicRoughnessTexture\":{\"index\":0},");
        write_file(scratch, roughness_only);
        const auto data_only = vr::load_glb_scene(scratch);
        require(data_only.images.size() == 1 && !data_only.images[0].srgb &&
            data_only.materials[1].roughness_image == 0 && data_only.materials[1].base_color_image == -1 &&
            baseline.materials[1].roughness_image == -1,
            "Roughness-only import and missing-map fallback failed");
        const auto masked_bytes = edit_json(textured_bytes, "\"doubleSided\":true",
            "\"doubleSided\":true,\"alphaMode\":\"MASK\",\"alphaCutoff\":0.35");
        write_file(scratch, masked_bytes);
        const auto masked = vr::load_glb_scene(scratch);
        require(masked.materials[1].double_sided && near(masked.materials[1].alpha_cutoff, 0.35f),
            "MASK/double-sided material properties lost");
        require(textured.materials[1].alpha_cutoff < 0, "OPAQUE must not infer alpha cutout from its image");
        reject(scratch, edit_json(textured_bytes, "\"texCoord\":1", "\"texCoord\":5"), "missing TEXCOORD");
        reject(scratch, edit_json(original, "\"asset\":",
            "\"extensionsRequired\":[\"KHR_unknown_test\"],\"asset\":"), "Required glTF extension");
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
