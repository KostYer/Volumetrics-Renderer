#include "assets/gltf_import.h"
#include "assets/gltf_extras.h"
#include "assets/mesh_tangent_cache.h"
#include "cgltf.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <memory>
#include <unordered_map>
#include <stdexcept>
#include <cstring>

namespace vr
{
namespace
{
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

const cgltf_accessor* attribute(const cgltf_primitive& primitive, cgltf_attribute_type type, int index = 0)
{
    for (cgltf_size i = 0; i < primitive.attributes_count; ++i)
        if (primitive.attributes[i].type == type && primitive.attributes[i].index == index)
            return primitive.attributes[i].data;
    return nullptr;
}

void check_attribute(const cgltf_accessor* accessor, cgltf_type type, cgltf_size count)
{
    require(accessor && accessor->type == type && accessor->count == count &&
        accessor->component_type == cgltf_component_type_r_32f && !accessor->normalized &&
        !accessor->is_sparse && accessor->buffer_view && accessor->buffer_view->buffer->data,
        "Expected dense float POSITION/NORMAL/TEXCOORD/TANGENT arrays with matching counts.");
}

// Column-major glTF matrix. Cofactors / determinant form the inverse transpose.
struct StaticTransform
{
    float world[16]{};
    float normal[3][3]{};
    bool reverse_winding = false;

    StaticTransform() // Local geometry still needs glTF -> renderer Z reflection.
    {
        world[0] = world[5] = world[10] = world[15] = 1;
        normal[0][0] = normal[1][1] = normal[2][2] = 1;
        reverse_winding = true;
    }

    explicit StaticTransform(const cgltf_node& node)
    {
        cgltf_node_transform_world(&node, world);
        for (float value : world) require(std::isfinite(value), "Non-finite node transform.");
        require(world[3] == 0 && world[7] == 0 && world[11] == 0 && world[15] == 1,
            "Node transform must be affine.");
        const float a = world[0], b = world[4], c = world[8];
        const float d = world[1], e = world[5], f = world[9];
        const float g = world[2], h = world[6], i = world[10];
        normal[0][0] = e*i-f*h; normal[0][1] = f*g-d*i; normal[0][2] = d*h-e*g;
        normal[1][0] = c*h-b*i; normal[1][1] = a*i-c*g; normal[1][2] = b*g-a*h;
        normal[2][0] = b*f-c*e; normal[2][1] = c*d-a*f; normal[2][2] = a*e-b*d;
        const float determinant = a*normal[0][0] + b*normal[0][1] + c*normal[0][2];
        require(std::isfinite(determinant) && std::abs(determinant) > 1e-12f,
            "Node transform is singular; cannot transform normals.");
        for (auto& row : normal)
            for (float& value : row) value /= determinant;
        // Z reflection changes orientation. A mirrored node cancels that reflection.
        reverse_winding = determinant > 0;
    }

    bool can_share() const
    {
        // The shader transforms normals with the model matrix, so only allow
        // proper rotations with uniform scale. Check the full parent chain.
        if (!reverse_winding) return false;
        const float scale2 = world[0]*world[0] + world[1]*world[1] + world[2]*world[2];
        if (!(scale2 > 0) || !std::isfinite(scale2)) return false;
        for (int i = 0; i < 3; ++i)
            for (int j = i; j < 3; ++j)
            {
                float dot = 0;
                for (int k = 0; k < 3; ++k) dot += world[4*i+k] * world[4*j+k];
                if (std::abs(dot - (i == j ? scale2 : 0)) > 1e-5f * scale2) return false;
            }
        return true;
    }

    Mat4 renderer_model() const
    {
        // F * world * F: both local and world coordinates now use reflected Z.
        Mat4 model{};
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c)
                model.m[r][c] = (r == 2) != (c == 2) ? -world[4*c+r] : world[4*c+r];
        return model;
    }

    void apply(Vertex& vertex) const
    {
        float position[3]{}, direction[3]{};
        for (int row = 0; row < 3; ++row)
        {
            position[row] = world[12 + row];
            for (int col = 0; col < 3; ++col)
            {
                position[row] += world[col * 4 + row] * vertex.position[col];
                direction[row] += normal[row][col] * vertex.normal[col];
            }
        }
        position[2] = -position[2];
        direction[2] = -direction[2];
        const float length = std::sqrt(direction[0]*direction[0] +
            direction[1]*direction[1] + direction[2]*direction[2]);
        require(std::isfinite(length) && length > 0, "Invalid or zero vertex normal.");
        for (int axis = 0; axis < 3; ++axis)
        {
            require(std::isfinite(position[axis]), "Non-finite vertex position.");
            vertex.position[axis] = position[axis];
            vertex.normal[axis] = direction[axis] / length;
        }
    }

    void apply_tangent(Vertex& vertex) const
    {
        float direction[3]{};
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col)
                direction[row] += world[col * 4 + row] * vertex.tangent[col];
        direction[2] = -direction[2];
        float projection = 0;
        for (int axis = 0; axis < 3; ++axis) projection += direction[axis] * vertex.normal[axis];
        float length_squared = 0;
        for (int axis = 0; axis < 3; ++axis)
        {
            direction[axis] -= projection * vertex.normal[axis];
            length_squared += direction[axis] * direction[axis];
        }
        require(std::isfinite(length_squared) && length_squared > 1e-12f,
            "Invalid or zero vertex tangent.");
        for (int axis = 0; axis < 3; ++axis)
            vertex.tangent[axis] = direction[axis] / std::sqrt(length_squared);
        // Z reflection and mirrored nodes also change the frame's handedness.
        vertex.tangent[3] *= reverse_winding ? -1.0f : 1.0f;
    }
};

ImportedFogBox decode_fog_box(const cgltf_node& node)
{
    require(node.mesh != nullptr, "Fog box marker requires a mesh defining its local bounds.");
    const StaticTransform transform(node);
    ImportedFogBox box;
    box.name = node.name ? node.name : "FogBox";
    std::fill(std::begin(box.bounds_min), std::end(box.bounds_min),
        (std::numeric_limits<float>::max)());
    std::fill(std::begin(box.bounds_max), std::end(box.bounds_max),
        (std::numeric_limits<float>::lowest)());
    for (cgltf_size part = 0; part < node.mesh->primitives_count; ++part)
    {
        const auto& primitive = node.mesh->primitives[part];
        require(primitive.targets_count == 0, "Fog box morph targets are unsupported.");
        const auto* positions = attribute(primitive, cgltf_attribute_type_position);
        require(positions && positions->count > 0, "Fog box has no positions.");
        check_attribute(positions, cgltf_type_vec3, positions->count);
        for (cgltf_size index = 0; index < positions->count; ++index)
        {
            float position[3];
            require(cgltf_accessor_read_float(positions, index, position, 3), "Cannot read fog bounds.");
            for (int axis = 0; axis < 3; ++axis)
            {
                require(std::isfinite(position[axis]), "Non-finite fog bounds.");
                box.bounds_min[axis] = (std::min)(box.bounds_min[axis], position[axis]);
                box.bounds_max[axis] = (std::max)(box.bounds_max[axis], position[axis]);
            }
        }
    }
    for (int row = 0; row < 3; ++row)
    {
        require(box.bounds_max[row] > box.bounds_min[row], "Fog box must have nonzero extent on every axis.");
        for (int col = 0; col < 3; ++col)
        {
            // normal is inverse-transpose: transpose it to obtain the inverse.
            const float inverse = transform.normal[col][row];
            box.world_to_local[row][col] = inverse * (col == 2 ? -1.0f : 1.0f);
            box.world_to_local[row][3] -= inverse * transform.world[12 + col];
        }
        for (float value : box.world_to_local[row])
            require(std::isfinite(value), "Non-finite fog inverse transform.");
    }
    return box;
}

int texture_uv_index(const cgltf_texture_view& texture)
{
    return texture.has_transform && texture.transform.has_texcoord
        ? texture.transform.texcoord : texture.texcoord;
}

void read_texture_uv(const cgltf_accessor* uvs, const cgltf_texture_view* texture,
    cgltf_size index, float (&uv)[2])
{
    if (uvs) require(cgltf_accessor_read_float(uvs, index, uv, 2), "Cannot decode UVs.");
    if (texture && texture->texture && texture->has_transform)
    {
        const auto& t = texture->transform;
        const float u = uv[0] * t.scale[0];
        const float v = uv[1] * t.scale[1];
        const float cosine = std::cos(t.rotation);
        const float sine = std::sin(t.rotation);
        uv[0] = t.offset[0] + cosine * u - sine * v;
        uv[1] = t.offset[1] + sine * u + cosine * v;
    }
    require(std::isfinite(uv[0]) && std::isfinite(uv[1]), "Non-finite UV.");
}

MeshData decode_primitive(const cgltf_primitive& primitive, const StaticTransform& transform,
    const std::filesystem::path& tangent_cache)
{
    require(primitive.type == cgltf_primitive_type_triangles && !primitive.has_draco_mesh_compression &&
        primitive.targets_count == 0, "Only uncompressed static triangles are supported.");
    const auto* positions = attribute(primitive, cgltf_attribute_type_position);
    const auto* normals = attribute(primitive, cgltf_attribute_type_normal);
    const cgltf_texture_view* texture = primitive.material && primitive.material->has_pbr_metallic_roughness
        ? &primitive.material->pbr_metallic_roughness.base_color_texture : nullptr;
    const bool textured = texture && texture->texture;
    // Our simplified autumn material uses one complete leaf image per card.
    // The original Blender graph's rotated/offset mapping clips almost the
    // entire card with this exported image, so use its untransformed UV0.
    const bool autumn_leaves = textured && primitive.material->name &&
        std::strcmp(primitive.material->name, "leaf autumn") == 0;
    const int uv_index = textured && !autumn_leaves ? texture_uv_index(*texture) : 0;
    const auto* uvs = attribute(primitive, cgltf_attribute_type_texcoord, uv_index);
    require(!textured || uvs, "Base-color texture references a missing TEXCOORD set.");
    const cgltf_texture_view* roughness = primitive.material && primitive.material->has_pbr_metallic_roughness
        ? &primitive.material->pbr_metallic_roughness.metallic_roughness_texture : nullptr;
    const bool roughness_textured = roughness && roughness->texture;
    const auto* roughness_uvs = roughness_textured
        ? attribute(primitive, cgltf_attribute_type_texcoord, texture_uv_index(*roughness)) : nullptr;
    require(!roughness_textured || roughness_uvs, "Roughness texture references a missing TEXCOORD set.");
    const cgltf_texture_view* normal_map = primitive.material ? &primitive.material->normal_texture : nullptr;
    const bool normal_textured = normal_map && normal_map->texture;
    const auto* normal_uvs = normal_textured
        ? attribute(primitive, cgltf_attribute_type_texcoord, texture_uv_index(*normal_map)) : nullptr;
    require(!normal_textured || normal_uvs, "Normal texture references a missing TEXCOORD set.");
    const auto* tangents = normal_textured ? attribute(primitive, cgltf_attribute_type_tangent) : nullptr;
    // Authored TANGENT describes TEXCOORD_0. Rebuild if the normal map selects a
    // different set or transformed coordinates; those need their own frame.
    const bool use_authored_tangents = tangents && texture_uv_index(*normal_map) == 0 && !normal_map->has_transform;
    require(positions && positions->count > 0 &&
        positions->count <= (std::numeric_limits<std::uint32_t>::max)() / sizeof(Vertex),
        "Vertex buffer exceeds the 32-bit GPU buffer-view size limit.");
    check_attribute(positions, cgltf_type_vec3, positions->count);
    check_attribute(normals, cgltf_type_vec3, positions->count);
    if (uvs) check_attribute(uvs, cgltf_type_vec2, positions->count);
    if (roughness_uvs) check_attribute(roughness_uvs, cgltf_type_vec2, positions->count);
    if (normal_uvs) check_attribute(normal_uvs, cgltf_type_vec2, positions->count);
    if (tangents) check_attribute(tangents, cgltf_type_vec4, positions->count);

    MeshData mesh;
    mesh.vertices.resize(positions->count);
    for (cgltf_size index = 0; index < positions->count; ++index)
    {
        Vertex& vertex = mesh.vertices[index];
        require(cgltf_accessor_read_float(positions, index, vertex.position, 3) &&
            cgltf_accessor_read_float(normals, index, vertex.normal, 3), "Cannot decode vertex attributes.");
        read_texture_uv(uvs, autumn_leaves ? nullptr : texture, index, vertex.uv);
        read_texture_uv(roughness_uvs, roughness, index, vertex.roughness_uv);
        read_texture_uv(normal_uvs, normal_map, index, vertex.normal_uv);
        if (use_authored_tangents)
        {
            require(cgltf_accessor_read_float(tangents, index, vertex.tangent, 4), "Cannot decode tangent.");
            for (float value : vertex.tangent) require(std::isfinite(value), "Non-finite tangent.");
            require(vertex.tangent[3] == -1 || vertex.tangent[3] == 1, "Tangent W must be -1 or 1.");
        }
        std::fill(std::begin(vertex.color), std::end(vertex.color), 1.0f);
        transform.apply(vertex);
        if (use_authored_tangents) transform.apply_tangent(vertex);
    }

    const cgltf_accessor* indices = primitive.indices;
    if (indices)
    {
        require(indices->type == cgltf_type_scalar && !indices->is_sparse && !indices->normalized &&
            indices->buffer_view && indices->buffer_view->buffer->data &&
            (indices->component_type == cgltf_component_type_r_8u ||
             indices->component_type == cgltf_component_type_r_16u ||
             indices->component_type == cgltf_component_type_r_32u), "Unsupported index accessor.");
    }
    const cgltf_size count = indices ? indices->count : positions->count;
    require(count > 0 && count % 3 == 0 && count <= (std::numeric_limits<std::uint32_t>::max)() / 4,
        "Triangle index count is empty, incomplete, or exceeds GPU buffer limits.");
    mesh.indices.resize(count);
    for (cgltf_size index = 0; index < count; ++index)
    {
        const cgltf_size value = indices ? cgltf_accessor_read_index(indices, index) : index;
        require(value < positions->count, "Mesh index is outside its vertex array.");
        mesh.indices[index] = static_cast<std::uint32_t>(value);
    }
    if (transform.reverse_winding)
        for (cgltf_size index = 0; index < count; index += 3)
            std::swap(mesh.indices[index + 1], mesh.indices[index + 2]);
    if (normal_textured && !use_authored_tangents) generate_mesh_tangents_cached(mesh, tangent_cache);
    return mesh;
}
}

ImportedScene load_glb_scene(const std::filesystem::path& path, MeshPlacement placement)
{
    try
    {
        // Read with filesystem::path so Windows Unicode paths work as well.
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        require(file.good(), "Cannot open scene file.");
        const auto length = file.tellg();
        require(length >= 20 && length <= 256 * 1024 * 1024, "Invalid GLB size (limit: 256 MiB).");
        std::vector<char> bytes(static_cast<std::size_t>(length));
        file.seekg(0);
        require(static_cast<bool>(file.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))),
            "Cannot read complete GLB file.");
        cgltf_options options{};
        options.type = cgltf_file_type_glb;
        cgltf_data* raw = nullptr;
        const cgltf_result parsed = cgltf_parse(&options, bytes.data(), bytes.size(), &raw);
        require(parsed == cgltf_result_success, "Invalid GLB header or scene JSON.");
        const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(raw, cgltf_free);
        for (cgltf_size index = 0; index < data->extensions_required_count; ++index)
            require(std::strcmp(data->extensions_required[index], "KHR_texture_transform") == 0 ||
                    std::strcmp(data->extensions_required[index], "KHR_materials_emissive_strength") == 0,
                "Required glTF extension is not supported.");
        require(data->animations_count == 0 && data->skins_count == 0,
            "Only static scenes are supported; export without animation or skinning.");
        require(data->buffers_count == 1 && !data->buffers[0].uri, "Expected one embedded GLB buffer.");
        for (cgltf_size index = 0; index < data->buffer_views_count; ++index)
            require(!data->buffer_views[index].has_meshopt_compression, "Compressed buffers are not supported.");
        require(cgltf_load_buffers(&options, data.get(), nullptr) == cgltf_result_success,
            "Cannot load embedded GLB data.");
        // Check byte ranges without overflow before validator/accessor helpers touch data.
        for (cgltf_size i = 0; i < data->buffer_views_count; ++i)
        {
            const auto& view = data->buffer_views[i];
            require(view.buffer && view.offset <= view.buffer->size &&
                view.size <= view.buffer->size - view.offset, "Buffer view exceeds embedded data.");
        }
        for (cgltf_size i = 0; i < data->accessors_count; ++i)
        {
            const auto& accessor = data->accessors[i];
            const auto* view = accessor.buffer_view;
            const auto element_size = cgltf_calc_size(accessor.type, accessor.component_type);
            require(!accessor.is_sparse && view && accessor.count > 0 && element_size > 0 &&
                accessor.stride >= element_size && accessor.offset <= view->size &&
                element_size <= view->size - accessor.offset,
                "Unsupported sparse accessor or invalid attribute byte range.");
            require(accessor.count - 1 <= (view->size - accessor.offset - element_size) / accessor.stride,
                "Accessor exceeds its buffer view.");
        }
        require(cgltf_validate(data.get()) == cgltf_result_success, "Invalid glTF accessors, indices or hierarchy.");

        const cgltf_scene* selected = data->scene;
        if (!selected && data->scenes_count == 1) selected = &data->scenes[0];
        require(selected != nullptr, "GLB needs a default scene (or exactly one scene).");
        ImportedScene result;
        std::vector<int> image_mapping(data->images_count, -1);
        std::vector<int> data_image_mapping(data->images_count, -1);
        const auto import_texture = [&](const cgltf_texture* texture, bool srgb,
            int& destination, std::uint32_t& wrap_u, std::uint32_t& wrap_v)
        {
            if (!texture) return;
            const auto* image = texture->image;
            require(image && !image->uri && image->buffer_view && image->buffer_view->size > 0 &&
                image->buffer_view->buffer->data, "Material image must be embedded in the GLB.");
            require(image->mime_type && (std::strcmp(image->mime_type, "image/png") == 0 ||
                std::strcmp(image->mime_type, "image/jpeg") == 0), "Expected PNG/JPEG material image.");
            auto& mapping = srgb ? image_mapping : data_image_mapping;
            const auto image_index = static_cast<std::size_t>(image - data->images);
            if (mapping[image_index] < 0)
            {
                const auto* view = image->buffer_view;
                const auto* begin = static_cast<const std::uint8_t*>(view->buffer->data) + view->offset;
                mapping[image_index] = static_cast<int>(result.images.size());
                result.images.push_back(ImportedImage{image->name ? image->name : "Image",
                    std::vector<std::uint8_t>(begin, begin + view->size), srgb});
            }
            destination = mapping[image_index];
            if (texture->sampler)
            {
                wrap_u = texture->sampler->wrap_s;
                wrap_v = texture->sampler->wrap_t;
            }
            for (auto wrap : {wrap_u, wrap_v})
                require(wrap == 10497 || wrap == 33071 || wrap == 33648, "Unsupported texture wrap mode.");
        };
        result.materials.push_back(Material{"Default"});
        for (cgltf_size i = 0; i < data->materials_count; ++i)
        {
            const auto& source = data->materials[i];
            Material material;
            material.name = source.name ? source.name : "Material";
            // Only uniform emission is supported; don't turn a masked source into a glowing mesh.
            if (!source.emissive_texture.texture)
            {
                const float strength = source.has_emissive_strength
                    ? source.emissive_strength.emissive_strength : 1.0f;
                require(std::isfinite(strength) && strength >= 0, "Invalid emissive strength.");
                for (int channel = 0; channel < 3; ++channel)
                {
                    const float factor = source.emissive_factor[channel];
                    require(factor >= 0 && factor <= 1, "Invalid emissive factor.");
                    material.emission[channel] = factor * strength;
                }
            }
            material.double_sided = source.double_sided != 0;
            require(source.alpha_mode != cgltf_alpha_mode_blend,
                "Alpha BLEND is not supported yet; use OPAQUE or MASK.");
            if (source.alpha_mode == cgltf_alpha_mode_mask)
            {
                require(std::isfinite(source.alpha_cutoff) && source.alpha_cutoff >= 0 && source.alpha_cutoff <= 1,
                    "Invalid alpha cutoff.");
                material.alpha_cutoff = source.alpha_cutoff;
            }
            if (source.has_pbr_metallic_roughness)
            {
                const float roughness = source.pbr_metallic_roughness.roughness_factor;
                require(std::isfinite(roughness) && roughness >= 0 && roughness <= 1,
                    "Material roughness must be finite and within [0, 1].");
                material.roughness_factor = roughness;
                const auto& color = source.pbr_metallic_roughness.base_color_factor;
                for (int channel = 0; channel < 4; ++channel)
                {
                    require(std::isfinite(color[channel]) && color[channel] >= 0 && color[channel] <= 1,
                        "Material base color must be finite and within [0, 1].");
                    material.base_color[channel] = color[channel];
                }
                import_texture(source.pbr_metallic_roughness.base_color_texture.texture, true,
                    material.base_color_image, material.wrap_u, material.wrap_v);
                import_texture(source.pbr_metallic_roughness.metallic_roughness_texture.texture, false,
                    material.roughness_image, material.roughness_wrap_u, material.roughness_wrap_v);
            }
            if (source.normal_texture.texture)
            {
                require(std::isfinite(source.normal_texture.scale), "Normal scale must be finite.");
                material.normal_scale = source.normal_texture.scale;
                import_texture(source.normal_texture.texture, false,
                    material.normal_image, material.normal_wrap_u, material.normal_wrap_v);
            }
            // This asset's procedural Blender graph exports a green image and
            // OPAQUE mode. Supply the requested simplified autumn/cutout material.
            if (material.name == "leaf autumn" && material.base_color_image >= 0)
            {
                material.autumn_leaves = true;
                material.alpha_cutoff = 0.5f;
                material.double_sided = true;
            }
            result.materials.push_back(std::move(material));
        }
        std::fill(std::begin(result.bounds_min), std::end(result.bounds_min),
            (std::numeric_limits<float>::max)());
        std::fill(std::begin(result.bounds_max), std::end(result.bounds_max),
            (std::numeric_limits<float>::lowest)());
        std::unordered_map<const cgltf_mesh*, std::size_t> references;
        if (placement == MeshPlacement::share_repeated)
            for (cgltf_size i = 0; i < data->nodes_count; ++i)
                if (data->nodes[i].mesh) ++references[data->nodes[i].mesh];
        std::unordered_map<const cgltf_primitive*, std::size_t> shared;
        const StaticTransform local;
        std::vector<const cgltf_node*> pending;
        for (cgltf_size i = selected->nodes_count; i > 0; --i) pending.push_back(selected->nodes[i - 1]);
        std::vector<bool> visited(data->nodes_count, false);
        while (!pending.empty())
        {
            const cgltf_node* node = pending.back();
            pending.pop_back();
            const auto node_index = static_cast<std::size_t>(node - data->nodes);
            require(!visited[node_index], "Scene hierarchy contains repeated/cyclic nodes.");
            visited[node_index] = true;
            require(!node->skin && !node->has_mesh_gpu_instancing, "Skins/GPU instancing are not supported.");
            // Authoring markers are not surfaces: omit them from camera/shadow
            // draws and scene framing, but still traverse their children.
            const bool fog_box = gltf_extras_has_string(node->extras.data, "vr_type", "fog_box");
            if (fog_box) result.fog_boxes.push_back(decode_fog_box(*node));
            if (node->mesh && !fog_box)
            {
                const StaticTransform transform(*node);
                const bool share = references[node->mesh] > 1 && transform.can_share();
                for (cgltf_size i = 0; i < node->mesh->primitives_count; ++i)
                {
                    const auto& primitive = node->mesh->primitives[i];
                    auto index = result.meshes.size();
                    if (share) index = shared.try_emplace(&primitive, index).first->second;
                    if (index == result.meshes.size())
                    {
                        auto& mesh = result.meshes.emplace_back();
                        mesh.name = node->name ? node->name : "Mesh";
                        mesh.geometry = decode_primitive(primitive, share ? local : transform,
                            path.parent_path() / ".renderer-cache" / "tangents");
                        if (primitive.material)
                            mesh.material_index = static_cast<std::size_t>(primitive.material - data->materials) + 1;
                    }
                    auto& mesh = result.meshes[index];
                    if (share) mesh.placements.push_back(transform.renderer_model());
                    if (!share || mesh.placements.size() == 1)
                    {
                        std::fill_n(mesh.local_min, 3, (std::numeric_limits<float>::max)());
                        std::fill_n(mesh.local_max, 3, (std::numeric_limits<float>::lowest)());
                        for (const Vertex& vertex : mesh.geometry.vertices)
                            for (int axis = 0; axis < 3; ++axis)
                            {
                                mesh.local_min[axis] = (std::min)(mesh.local_min[axis], vertex.position[axis]);
                                mesh.local_max[axis] = (std::max)(mesh.local_max[axis], vertex.position[axis]);
                            }
                    }
                    // Transform the eight bounds corners, not millions of vertices per placement.
                    for (int corner = 0; corner < 8; ++corner)
                        for (int axis = 0; axis < 3; ++axis)
                        {
                            float p = (corner & (1 << axis)) ? mesh.local_max[axis] : mesh.local_min[axis];
                            if (share)
                            {
                                const auto& row = mesh.placements.back().m[axis];
                                p = row[3];
                                for (int c = 0; c < 3; ++c)
                                    p += row[c] * ((corner & (1 << c)) ? mesh.local_max[c] : mesh.local_min[c]);
                            }
                            require(std::isfinite(p), "Non-finite vertex position.");
                            result.bounds_min[axis] = (std::min)(result.bounds_min[axis], p);
                            result.bounds_max[axis] = (std::max)(result.bounds_max[axis], p);
                        }
                }
            }
            for (cgltf_size i = node->children_count; i > 0; --i) pending.push_back(node->children[i - 1]);
        }
        require(!result.meshes.empty(), "Selected scene contains no triangle meshes.");
        return result;
    }
    catch (const std::exception& error)
    {
        throw std::runtime_error("GLB import '" + path.string() + "': " + error.what());
    }
}
}
