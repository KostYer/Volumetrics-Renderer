#include "assets/gltf_import.h"
#include "assets/mesh_tangents.h"
#include "scene/scene.h"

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

// Small import-only fixture: authored tangent, two UV sets and a normal-only
// material. Image bytes are retained by the importer, not decoded in CPU tests.
std::vector<char> normal_fixture()
{
    const float arrays[]{
        0,0,0, 1,0,0, 0,1,0, // position
        0,0,1, 0,0,1, 0,0,1, // normal
        0,0, 1,0, 0,1, // UV0
        1,0,0,1, 1,0,0,1, 1,0,0,1, // tangent
        0,0, -1,0, 0,1 // UV1 mirrors U
    };
    std::vector<char> binary(reinterpret_cast<const char*>(arrays),
        reinterpret_cast<const char*>(arrays) + sizeof(arrays));
    const std::uint16_t indices[]{0,1,2};
    binary.insert(binary.end(), reinterpret_cast<const char*>(indices),
        reinterpret_cast<const char*>(indices) + sizeof(indices));
    binary.resize(180, 0);
    std::string json = R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],
"nodes":[{"mesh":0}],"meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2,"TANGENT":3,"TEXCOORD_1":4},"indices":5,"material":0}]}],
"materials":[{"normalTexture":{"index":0,"texCoord":0,"scale":0.7}}],
"textures":[{"source":0,"sampler":0}],"samplers":[{"wrapS":33071,"wrapT":33648}],
"images":[{"bufferView":6,"mimeType":"image/png"}],"buffers":[{"byteLength":180}],
"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":36},{"buffer":0,"byteOffset":72,"byteLength":24},{"buffer":0,"byteOffset":96,"byteLength":48},{"buffer":0,"byteOffset":144,"byteLength":24},{"buffer":0,"byteOffset":168,"byteLength":6},{"buffer":0,"byteOffset":176,"byteLength":4}],
"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},{"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":2,"componentType":5126,"count":3,"type":"VEC2"},{"bufferView":3,"componentType":5126,"count":3,"type":"VEC4"},{"bufferView":4,"componentType":5126,"count":3,"type":"VEC2"},{"bufferView":5,"componentType":5123,"count":3,"type":"SCALAR"}]})";
    while (json.size() % 4) json.push_back(' ');
    std::vector<char> result;
    append_u32(result, 0x46546c67); append_u32(result, 2);
    append_u32(result, static_cast<std::uint32_t>(28 + json.size() + binary.size()));
    append_u32(result, static_cast<std::uint32_t>(json.size())); append_u32(result, 0x4e4f534a);
    result.insert(result.end(), json.begin(), json.end());
    append_u32(result, static_cast<std::uint32_t>(binary.size())); append_u32(result, 0x004e4942);
    result.insert(result.end(), binary.begin(), binary.end());
    return result;
}

void check_frame(const vr::Vertex& vertex)
{
    float tangent_length = 0, perpendicularity = 0;
    for (int axis = 0; axis < 3; ++axis)
    {
        tangent_length += vertex.tangent[axis] * vertex.tangent[axis];
        perpendicularity += vertex.normal[axis] * vertex.tangent[axis];
    }
    require(near(tangent_length, 1) && near(perpendicularity, 0) &&
        std::abs(vertex.tangent[3]) == 1, "Invalid tangent frame");
}

void check_normal_import(const std::filesystem::path& scratch)
{
    const auto fixture = normal_fixture();
    write_file(scratch, fixture);
    const auto authored = vr::load_glb_scene(scratch);
    require(authored.images.size() == 1 && !authored.images[0].srgb &&
        authored.materials[1].normal_image == 0 && authored.materials[1].roughness_image == -1 &&
        authored.materials[1].base_color_image == -1 && near(authored.materials[1].normal_scale, 0.7f) &&
        authored.materials[1].normal_wrap_u == 33071 && authored.materials[1].normal_wrap_v == 33648,
        "Normal-only data image/scale/sampler import failed");
    for (const auto& vertex : authored.meshes[0].geometry.vertices)
    {
        check_frame(vertex);
        require(near(vertex.normal[2], -1) && near(vertex.tangent[0], 1) && vertex.tangent[3] == -1,
            "Z reflection did not transform authored tangent/sign");
    }
    write_file(scratch, edit_json(fixture, "\"mesh\":0", "\"mesh\":0,\"scale\":[-2,3,0.5]"));
    const auto mirrored = vr::load_glb_scene(scratch);
    for (const auto& vertex : mirrored.meshes[0].geometry.vertices)
    {
        check_frame(vertex);
        require(near(vertex.tangent[0], -1) && vertex.tangent[3] == 1,
            "Mirrored/nonuniform node lost authored tangent orientation");
    }
    write_file(scratch, edit_json(fixture, ",\"TANGENT\":3", ""));
    const auto generated = vr::load_glb_scene(scratch);
    for (const auto& vertex : generated.meshes[0].geometry.vertices)
    {
        check_frame(vertex);
        require(near(vertex.tangent[0], 1) && vertex.tangent[3] == -1,
            "Generated frame differs from authored planar frame");
    }
    write_file(scratch, edit_json(fixture, "\"texCoord\":0", "\"texCoord\":1"));
    const auto other_uv = vr::load_glb_scene(scratch);
    for (const auto& vertex : other_uv.meshes[0].geometry.vertices)
    {
        check_frame(vertex);
        require(near(vertex.tangent[0], -1) && vertex.tangent[3] == 1,
            "Normal UV1 did not replace UV0 authored tangent/mirror sign");
    }
    auto rotated = edit_json(fixture, "\"texCoord\":0", "\"texCoord\":0,\"extensions\":{"
        "\"KHR_texture_transform\":{\"rotation\":1.5707963267948966,\"offset\":[0.3,0.2]}}");
    write_file(scratch, rotated);
    const auto transformed_uv = vr::load_glb_scene(scratch);
    for (const auto& vertex : transformed_uv.meshes[0].geometry.vertices)
    {
        check_frame(vertex);
        require(near(vertex.tangent[0], 0) && near(vertex.tangent[1], -1) &&
            vertex.tangent[3] == -1, "Normal texture rotation did not rotate tangent frame");
    }
    write_file(scratch, edit_json(fixture, ",\"scale\":0.7", ""));
    require(near(vr::load_glb_scene(scratch).materials[1].normal_scale, 1), "Normal scale default lost");
    write_file(scratch, edit_json(fixture, "\"scale\":0.7", "\"scale\":0"));
    require(near(vr::load_glb_scene(scratch).materials[1].normal_scale, 0), "Normal scale zero lost");
    reject(scratch, edit_json(fixture, "\"texCoord\":0", "\"texCoord\":5"),
        "Normal texture references a missing TEXCOORD");
    auto bad_tangent = fixture;
    const auto binary = 28 + read_u32(fixture, 12);
    const float invalid_sign = 0;
    std::memcpy(bad_tangent.data() + binary + 96 + 12, &invalid_sign, 4);
    reject(scratch, bad_tangent, "Tangent W");
    auto zero_tangent = fixture;
    std::fill_n(zero_tangent.data() + binary + 96, 12, char{0});
    reject(scratch, zero_tangent, "Invalid or zero vertex tangent");

    // Mirrored UV triangles sharing vertices need different corner frames, not averaging.
    vr::MeshData seam;
    seam.vertices.resize(4);
    const float positions[4][3]{{0,0,0},{1,0,0},{0,1,0},{-1,0,0}};
    const float uvs[4][2]{{0,0},{1,0},{0,1},{1,0}};
    for (int i = 0; i < 4; ++i)
    {
        std::copy_n(positions[i], 3, seam.vertices[i].position);
        seam.vertices[i].normal[2] = 1;
        std::copy_n(uvs[i], 2, seam.vertices[i].normal_uv);
    }
    seam.indices = {0,1,2, 0,2,3};
    vr::generate_mesh_tangents(seam);
    require(seam.vertices.size() == 6 && seam.indices[0] != seam.indices[3] &&
        seam.indices[2] != seam.indices[4], "Mirrored UV seam was not split");
    require(seam.vertices[seam.indices[0]].tangent[3] == 1 &&
        seam.vertices[seam.indices[3]].tangent[3] == -1, "Mirrored UV signs were averaged");
    for (const auto& vertex : seam.vertices) check_frame(vertex);
    for (auto& vertex : seam.vertices) vertex.normal_uv[0] = vertex.normal_uv[1] = 0;
    vr::generate_mesh_tangents(seam);
    for (const auto& vertex : seam.vertices) check_frame(vertex);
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
        auto repeated = edit_json(original, "\"mesh\":1", "\"mesh\":0");
        repeated = edit_json(repeated, "\"name\":\"Cube_tall\"",
            "\"name\":\"Cube_tall\",\"translation\":[20,3,4],\"scale\":[2,2,2],\"rotation\":[0,0.70710678,0,0.70710678]");
        write_file(scratch, repeated);
        const auto linked = vr::load_glb_scene(scratch);
        const auto baked = vr::load_glb_scene(scratch, vr::MeshPlacement::bake_all);
        vr::Scene placed;
        placed.set_imported_geometry(linked, 1.0f);
        require(linked.meshes.size() == 3 && baked.meshes.size() == 4 && placed.objects().size() == 4 &&
            placed.objects()[0].mesh_index == placed.objects()[1].mesh_index &&
            placed.objects()[1].material_index == baked.meshes[1].material_index,
            "Repeated primitive did not share geometry across separate draws");
        for (int draw = 0; draw < 2; ++draw)
        {
            const auto model = placed.objects()[draw].model_matrix();
            const auto& vertices = linked.meshes[0].geometry.vertices;
            for (std::size_t v = 0; v < vertices.size(); ++v)
                for (int axis = 0; axis < 3; ++axis)
                {
                    float p = model.m[axis][3];
                    for (int col = 0; col < 3; ++col) p += model.m[axis][col] * vertices[v].position[col];
                    require(near(p, baked.meshes[draw].geometry.vertices[v].position[axis]) &&
                        p >= linked.bounds_min[axis] - 1e-4f && p <= linked.bounds_max[axis] + 1e-4f,
                        "Shared placement or world bounds differ from baked geometry");
                }
        }
        write_file(scratch, edit_json(repeated, "\"scale\":[2,2,2]", "\"scale\":[2,1,2]"));
        require(vr::load_glb_scene(scratch).meshes.size() == 4, "Nonuniform instance must retain baked normals");
        check_normal_import(scratch);
        for (const auto& material : baseline.materials)
            require(material.normal_image == -1, "Missing normal map fallback changed");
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

        // A tagged parent hides only its own surface, not its ordinary children.
        const auto fog_parent = edit_json(parent_bytes, "\"name\":\"Cube\"",
            R"("name":"Cube","extras":{"nested":{"vr_type":"other"},"vr_type":"fog_box"})");
        write_file(scratch, fog_parent);
        const auto hidden = vr::load_glb_scene(scratch);
        require(baseline.fog_boxes.empty() && hidden.fog_boxes.size() == 1,
            "Fog marker metadata was lost or invented");
        // Compare against the existing baked surface path under a rotated,
        // mirrored, nonuniform transform and translation.
        auto rotated_parent = edit_json(parent_bytes, "\"name\":\"Cube\"",
            R"("name":"Cube","scale":[-2,3,0.5],"rotation":[0,0.7071067812,0,0.7071067812])");
        write_file(scratch, rotated_parent);
        const auto rotated_surfaces = vr::load_glb_scene(scratch);
        auto rotated_marker = edit_json(rotated_parent, "\"name\":\"Cube\"",
            R"("name":"Cube","extras":{"vr_type":"fog_box"})");
        write_file(scratch, rotated_marker);
        const auto rotated_fog = vr::load_glb_scene(scratch);
        const auto& inverse_box = rotated_fog.fog_boxes.at(0);
        for (std::size_t index = 0; index < baseline.meshes[0].geometry.vertices.size(); ++index)
        {
            const auto& world = rotated_surfaces.meshes[0].geometry.vertices[index];
            const auto& local = baseline.meshes[0].geometry.vertices[index];
            for (int row = 0; row < 3; ++row)
            {
                float recovered = inverse_box.world_to_local[row][3];
                for (int col = 0; col < 3; ++col)
                    recovered += inverse_box.world_to_local[row][col] * world.position[col];
                require(near(recovered, local.position[row] * (row == 2 ? -1.0f : 1.0f)),
                    "Fog inverse disagrees with baked geometry transform");
                require(recovered >= inverse_box.bounds_min[row] - 0.0001f &&
                    recovered <= inverse_box.bounds_max[row] + 0.0001f,
                    "Fog bounds ignored authored mesh positions");
            }
        }
        reject(scratch, edit_json(fog_parent, "\"name\":\"Cube\"",
            R"("name":"Cube","scale":[0,1,1])"), "singular");
        require(hidden.meshes.size() + 1 == parented.meshes.size() &&
            hidden.meshes[0].name == "Icosphere", "Fog marker hid ordinary child geometry");
        for (const auto& mesh : hidden.meshes)
            require(mesh.name != "Cube", "Fog marker reached surface/shadow draw geometry");
        for (const std::string extras : {
            R"({"nested":{"vr_type":"fog_box"}})",
            R"({"vr_type":"fog_box_extra"})", R"({"vr_type":42})"})
        {
            write_file(scratch, edit_json(original, "\"name\":\"Cube\"",
                "\"name\":\"Cube\",\"extras\":" + extras));
            require(vr::load_glb_scene(scratch).meshes.size() == baseline.meshes.size(),
                "Unrelated metadata hid an ordinary mesh");
        }
        write_file(scratch, edit_json(original, "\"name\":\"Cube\"",
            R"("name":"Cube","extras": { "vr_type" : "fog_\u0062ox" })"));
        require(vr::load_glb_scene(scratch).meshes.size() + 1 == baseline.meshes.size(),
            "Escaped fog marker was not recognized");

        const auto simple = vr::load_glb_scene(directory / "assets/scenes/scene_5.glb");
        require(simple.fog_boxes.size() == 1 && simple.fog_boxes.front().name == "fogVolume1",
            "Simple shafts must use only the wide fog volume");
        require(simple.meshes.size() == 3, "Simple shafts must have three active surfaces");
        for (const auto& mesh : simple.meshes)
        {
            require(mesh.name != "Cube.003", "Disabled vertical wall reached surface/shadow geometry");
            require(mesh.name != "fogVolume1" && mesh.name != "fogVolume2",
                "Simple shafts fog marker reached surface/shadow geometry");
        }

        // Exercise the new real scene's 32-bit path and image/material ownership.
        const auto shafts_scene = vr::load_glb_scene(directory / "assets/scenes/scene_2.glb");
        require(shafts_scene.meshes.size() == 7 && shafts_scene.fog_boxes.size() == 1,
            "Shafts scene must contain seven surface meshes and one fog box");
        require(shafts_scene.fog_boxes[0].name == "Cube.004",
            "Shafts scene enclosing cube was not recognized as fog");
        for (const auto& mesh : shafts_scene.meshes)
            require(mesh.name != "Cube.004", "Shafts fog box reached surface/shadow geometry");
        require(shafts_scene.bounds_min[0] > -20 && shafts_scene.bounds_max[0] < 20,
            "Shafts fog marker must not expand geometry framing/shadow bounds");
        const auto import_start = std::chrono::steady_clock::now();
        const auto tree_scene = vr::load_glb_scene(directory / "assets/scenes/scene_1.glb");
        const auto import_end = std::chrono::steady_clock::now();
        {
            const auto reloaded = vr::load_glb_scene(directory / "assets/scenes/scene_1.glb");
            const auto reload_end = std::chrono::steady_clock::now();
            require(reloaded.meshes.size() == tree_scene.meshes.size(), "Cached scene lost meshes");
            for (std::size_t i = 0; i < tree_scene.meshes.size(); ++i)
            {
                const auto& before = tree_scene.meshes[i].geometry;
                const auto& after = reloaded.meshes[i].geometry;
                require(before.indices == after.indices && before.vertices.size() == after.vertices.size() &&
                    std::memcmp(before.vertices.data(), after.vertices.data(), before.vertices.size() * sizeof(vr::Vertex)) == 0,
                    "Repeated real-scene import changed geometry/tangent data");
            }
            std::cout << "Scene1 import " << std::chrono::duration<double>(import_end - import_start).count()
                << "s; cached reload " << std::chrono::duration<double>(reload_end - import_end).count() << "s.\n";
        }
        require(tree_scene.meshes.size() == 7 && tree_scene.images.size() == 13 &&
            tree_scene.materials.size() == 6, "Representative scene parts/color/roughness/normal images changed");
        for (const auto& mesh : tree_scene.meshes)
            require(mesh.name != "VolumeMain", "Real fog box was imported as a surface");
        require(tree_scene.fog_boxes.size() == 1 && tree_scene.fog_boxes[0].name == "VolumeMain",
            "Real fog region was not retained");
        const auto& real_box = tree_scene.fog_boxes[0];
        const float center[]{0.0f, 6.019477f, -5.313734f};
        for (int row = 0; row < 3; ++row)
        {
            require(near(real_box.bounds_min[row], -1) && near(real_box.bounds_max[row], 1),
                "Real fog local bounds changed");
            float local_center = real_box.world_to_local[row][3];
            for (int col = 0; col < 3; ++col)
                local_center += real_box.world_to_local[row][col] * center[col];
            require(near(local_center, 0), "Real fog center/handedness is incorrect");
        }
        for (const auto& mesh : tree_scene.meshes)
            if (tree_scene.materials.at(mesh.material_index).autumn_leaves)
                for (const auto& vertex : mesh.geometry.vertices)
                    require((near(vertex.uv[0], 0) || near(vertex.uv[0], 1)) &&
                        (near(vertex.uv[1], 0) || near(vertex.uv[1], 1)),
                        "Simplified leaf cards must span the whole image without the Blender mapping transform");
        for (const auto& material : tree_scene.materials)
        {
            const bool leaves = material.name == "leaf autumn";
            require(material.autumn_leaves == leaves, "Autumn override reached an unrelated material");
            if (leaves)
                require(near(material.alpha_cutoff, 0.5f) && material.double_sided,
                    "Autumn leaves lost cutout/two-sided rendering");
        }
        for (std::size_t i = 1; i < tree_scene.materials.size(); ++i)
        {
            const auto& material = tree_scene.materials[i];
            require(tree_scene.images.at(material.base_color_image).srgb, "Base color lost sRGB role");
            if (i < 5)
            {
                require(material.roughness_image >= 0 && !tree_scene.images.at(material.roughness_image).srgb,
                    "Stone/bark roughness must use a data image");
                require(material.normal_image >= 0 && !tree_scene.images.at(material.normal_image).srgb &&
                    near(material.normal_scale, i == 3 ? 2.0f : 1.0f), "Normal image/scale lost");
            }
            else require(material.roughness_image == -1 && material.normal_image == -1,
                "Leaves should use roughness/normal fallback");
        }
        std::size_t large_meshes = 0;
        for (const auto& part : tree_scene.meshes)
        {
            const auto& geometry = part.geometry;
            if (tree_scene.materials.at(part.material_index).normal_image >= 0)
                for (const auto& vertex : geometry.vertices) check_frame(vertex);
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
        // Normal and roughness can reuse one linear-data image while retaining
        // separate coordinates; its color use must still have a distinct view.
        const auto shared_normal_bytes = edit_json(roughness_bytes, "\"doubleSided\":true",
            "\"doubleSided\":true,\"normalTexture\":{\"index\":1,\"texCoord\":1}");
        write_file(scratch, shared_normal_bytes);
        const auto shared_normal = vr::load_glb_scene(scratch);
        require(shared_normal.images.size() == 2 && shared_normal.materials[1].normal_image ==
            shared_normal.materials[1].roughness_image, "Normal/roughness data image was duplicated");
        for (std::size_t i = 0; i < baseline.meshes[0].geometry.vertices.size(); ++i)
        {
            const auto& before = baseline.meshes[0].geometry.vertices[i];
            const auto& after = shared_normal.meshes[0].geometry.vertices[i];
            require(near(after.normal_uv[0], before.uv[0]) && near(after.normal_uv[1], before.uv[1]),
                "Normal coordinates inherited another map's transform");
        }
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
