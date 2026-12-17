#include "renderer/renderer.h"
#include "renderer/dx12_helpers.h"
#include "assets/gltf_import.h"
#include "scene/startup_settings.h"
#include "platform/startup_trace.h"

#include <cstring>
#include <stdexcept>
#include <limits>
#include <iterator>
#include <filesystem>
#include <algorithm>
#include <cmath>

namespace vr
{
void Renderer::create_scene_mesh_resources()
{
    // Resolve beside the executable, independent of Rider/terminal working directory.
    std::wstring executable(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (length == 0 || length >= executable.size())
        throw std::runtime_error("Cannot resolve executable path for the scene asset.");
    executable.resize(length);
    const auto path = resolve_startup_scene(std::filesystem::path(executable).parent_path());
    texture_cache_directory_ = path.parent_path() / ".renderer-cache" / "textures";
    ImportedScene imported;
    {
        StartupTimer timer("GLB import: " + path.string());
        imported = load_glb_scene(path);
    }
    std::memcpy(scene_bounds_min_, imported.bounds_min, sizeof(scene_bounds_min_));
    if (imported.fog_boxes.size() > 1)
        throw std::runtime_error("This renderer currently supports one fog_box marker per scene.");
    if (!imported.fog_boxes.empty())
    {
        const auto& box = imported.fog_boxes.front();
        std::memcpy(fog_box_constants_.world_to_local, box.world_to_local, sizeof(box.world_to_local));
        std::memcpy(fog_box_constants_.bounds_min, box.bounds_min, sizeof(box.bounds_min));
        std::memcpy(fog_box_constants_.bounds_max, box.bounds_max, sizeof(box.bounds_max));
        fog_box_constants_.present = 1.0f;
    }
    std::memcpy(scene_bounds_max_, imported.bounds_max, sizeof(scene_bounds_max_));
    if (imported.meshes.size() > (std::numeric_limits<UINT>::max)())
        throw std::length_error("Too many imported draw items.");
    scene_meshes_.reserve(imported.meshes.size());
    for (const ImportedMesh& mesh : imported.meshes)
    {
        StartupTimer timer("Mesh upload: " + mesh.name);
        scene_meshes_.push_back(upload_mesh_geometry(mesh.geometry));
    }
    scene_.set_imported_geometry(imported,
        static_cast<float>(current_width_) / static_cast<float>(current_height_));
    auto defaults_path = path;
    defaults_path.replace_extension(".ini");
    const auto defaults = load_scene_defaults(defaults_path);
    scene_.apply_defaults(defaults);
    if (defaults.ray_color) ray_color_ = *defaults.ray_color;
    ray_softness_ = defaults.ray_softness.value_or(0.0f);
    ray_width_ = defaults.ray_width.value_or(1.0f);
    if (defaults.ray_falloff) ray_falloff_ = *defaults.ray_falloff;
    if (defaults.ray_glow) ray_glow_ = *defaults.ray_glow;
    // Only a scene with an authored spotlight preset opts into the experiment.
    if (use_scene_lighting_ && defaults.spotlight)
    {
        shaft_experiment_mode_ = 8;
    }
    else if (use_scene_lighting_ && path.filename() == "scene_1.glb")
    {
        shaft_experiment_mode_ = 9;
    }
    // A bounded source aimed at the imported scene; authored presets can override it.
    experiment_spot_.enabled = true;
    experiment_spot_.intensity = 220.0f;
    const auto& toward_light = scene_.directional_light().direction_to_light;
    const float diagonal = std::hypot(imported.bounds_max[0] - imported.bounds_min[0],
        imported.bounds_max[1] - imported.bounds_min[1], imported.bounds_max[2] - imported.bounds_min[2]);
    const float source_distance = (std::max)(diagonal * 0.45f, 10.0f);
    for (int axis = 0; axis < 3; ++axis)
    {
        experiment_spot_.position_world[axis] = (imported.bounds_min[axis] + imported.bounds_max[axis]) * 0.5f
            + toward_light[axis] * source_distance;
        experiment_spot_.direction_world[axis] = -toward_light[axis];
        experiment_spot_.color[axis] = 1.0f;
    }
    experiment_spot_.range = source_distance + diagonal;
    if (defaults.spotlight) experiment_spot_ = *defaults.spotlight;
    default_experiment_spot_ = experiment_spot_;
    if (defaults.background_color)
        std::copy(defaults.background_color->begin(), defaults.background_color->end(), clear_color_);
    pending_images_ = std::move(imported.images);
}

void Renderer::create_scene_draw_items()
{
    draw_items_.resize(scene_.objects().size());
    for (std::size_t index = 0; index < draw_items_.size(); ++index)
    {
        const SceneObject& object = scene_.objects()[index];
        const MeshGeometry* mesh = &scene_meshes_.at(object.mesh_index);
        draw_items_[index] = DrawItem{mesh, static_cast<UINT>(index)};
    }
}

void Renderer::create_scene_texture_resources()
{
    create_srv_heap();
    create_scene_target_srvs();
    create_shadow_resources();
    create_material_textures();
    create_density_texture();
}

void Renderer::create_scene_constant_buffers()
{
    create_frame_constant_buffers();
    create_draw_constant_buffers();
}

MeshGeometry Renderer::upload_mesh_geometry(const MeshData& data)
{
    const Vertex* vertices = data.vertices.data();
    const std::uint32_t* indices = data.indices.data();
    const std::size_t vertex_count = data.vertices.size();
    const std::size_t index_count = data.indices.size();
    if (vertex_count == 0 || index_count == 0)
    {
        throw std::invalid_argument("Cannot upload an empty mesh.");
    }
    if (vertex_count > (std::numeric_limits<UINT>::max)() / sizeof(Vertex) ||
        index_count > (std::numeric_limits<UINT>::max)() / sizeof(std::uint32_t))
    {
        throw std::length_error("Mesh exceeds D3D12 buffer-view size limits.");
    }
    for (std::uint32_t index : data.indices)
    {
        if (index >= vertex_count)
        {
            throw std::invalid_argument("Mesh index is outside the vertex array.");
        }
    }
    const UINT64 vertex_bytes = static_cast<UINT64>(vertex_count * sizeof(Vertex));
    const UINT64 index_bytes = static_cast<UINT64>(index_count * sizeof(std::uint32_t));

    MeshGeometry mesh{};

    D3D12_HEAP_PROPERTIES default_heap_properties{};
    default_heap_properties.Type = D3D12_HEAP_TYPE_DEFAULT;
    default_heap_properties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    default_heap_properties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    default_heap_properties.CreationNodeMask = 1;
    default_heap_properties.VisibleNodeMask = 1;

    D3D12_HEAP_PROPERTIES upload_heap_properties{};
    upload_heap_properties.Type = D3D12_HEAP_TYPE_UPLOAD;
    upload_heap_properties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    upload_heap_properties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    upload_heap_properties.CreationNodeMask = 1;
    upload_heap_properties.VisibleNodeMask = 1;

    D3D12_RESOURCE_DESC buffer_desc{};
    buffer_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    buffer_desc.Alignment = 0;
    buffer_desc.Width = vertex_bytes;
    buffer_desc.Height = 1;
    buffer_desc.DepthOrArraySize = 1;
    buffer_desc.MipLevels = 1;
    buffer_desc.Format = DXGI_FORMAT_UNKNOWN;
    buffer_desc.SampleDesc.Count = 1;
    buffer_desc.SampleDesc.Quality = 0;
    buffer_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    buffer_desc.Flags = D3D12_RESOURCE_FLAG_NONE;

    throw_if_failed(
        device_->CreateCommittedResource(
            &default_heap_properties,
            D3D12_HEAP_FLAG_NONE,
            &buffer_desc,
            D3D12_RESOURCE_STATE_COPY_DEST,
            nullptr,
            IID_PPV_ARGS(&mesh.vertex_buffer)),
        "Failed to create indexed geometry vertex buffer.");

    ComPtr<ID3D12Resource> vertex_upload_buffer;
    throw_if_failed(
        device_->CreateCommittedResource(
            &upload_heap_properties,
            D3D12_HEAP_FLAG_NONE,
            &buffer_desc,
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&vertex_upload_buffer)),
        "Failed to create indexed geometry vertex upload buffer.");

    void* mapped_data = nullptr;
    constexpr D3D12_RANGE read_range{0, 0};
    throw_if_failed(vertex_upload_buffer->Map(0, &read_range, &mapped_data), "Failed to map indexed geometry vertex upload buffer.");
    std::memcpy(mapped_data, vertices, vertex_bytes);
    vertex_upload_buffer->Unmap(0, nullptr);

    mesh.vertex_buffer_view.BufferLocation = mesh.vertex_buffer->GetGPUVirtualAddress();
    mesh.vertex_buffer_view.SizeInBytes = static_cast<UINT>(vertex_bytes);
    mesh.vertex_buffer_view.StrideInBytes = sizeof(Vertex);

    buffer_desc.Width = index_bytes;

    throw_if_failed(
        device_->CreateCommittedResource(
            &default_heap_properties,
            D3D12_HEAP_FLAG_NONE,
            &buffer_desc,
            D3D12_RESOURCE_STATE_COPY_DEST,
            nullptr,
            IID_PPV_ARGS(&mesh.index_buffer)),
        "Failed to create indexed geometry index buffer.");

    ComPtr<ID3D12Resource> index_upload_buffer;
    throw_if_failed(
        device_->CreateCommittedResource(
            &upload_heap_properties,
            D3D12_HEAP_FLAG_NONE,
            &buffer_desc,
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&index_upload_buffer)),
        "Failed to create indexed geometry index upload buffer.");

    mapped_data = nullptr;
    throw_if_failed(index_upload_buffer->Map(0, &read_range, &mapped_data), "Failed to map indexed geometry index upload buffer.");
    std::memcpy(mapped_data, indices, index_bytes);
    index_upload_buffer->Unmap(0, nullptr);

    mesh.index_buffer_view.BufferLocation = mesh.index_buffer->GetGPUVirtualAddress();
    mesh.index_buffer_view.SizeInBytes = static_cast<UINT>(index_bytes);
    mesh.index_buffer_view.Format = DXGI_FORMAT_R32_UINT;
    mesh.index_count = static_cast<UINT>(index_count);

    throw_if_failed(
        current_frame_resources().command_allocator->Reset(),
        "Failed to reset command allocator for geometry upload.");
    throw_if_failed(
        command_list_->Reset(current_frame_resources().command_allocator.Get(), nullptr),
        "Failed to reset command list for geometry upload.");

    command_list_->CopyBufferRegion(mesh.vertex_buffer.Get(), 0, vertex_upload_buffer.Get(), 0, vertex_bytes);
    command_list_->CopyBufferRegion(mesh.index_buffer.Get(), 0, index_upload_buffer.Get(), 0, index_bytes);

    D3D12_RESOURCE_BARRIER upload_barriers[]{
        transition_barrier(
            mesh.vertex_buffer.Get(),
            D3D12_RESOURCE_STATE_COPY_DEST,
            D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER),
        transition_barrier(
            mesh.index_buffer.Get(),
            D3D12_RESOURCE_STATE_COPY_DEST,
            D3D12_RESOURCE_STATE_INDEX_BUFFER),
    };
    command_list_->ResourceBarrier(static_cast<UINT>(std::size(upload_barriers)), upload_barriers);

    throw_if_failed(command_list_->Close(), "Failed to close geometry upload command list.");

    ID3D12CommandList* command_lists[] = {command_list_.Get()};
    command_queue_->ExecuteCommandLists(1, command_lists);
    wait_for_gpu();

    return mesh;
}

void Renderer::create_scene_target_srvs()
{
    D3D12_SHADER_RESOURCE_VIEW_DESC srv_desc{};
    srv_desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srv_desc.Format = scene_color_format;
    srv_desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srv_desc.Texture2D.MostDetailedMip = 0;
    srv_desc.Texture2D.MipLevels = 1;
    srv_desc.Texture2D.PlaneSlice = 0;
    srv_desc.Texture2D.ResourceMinLODClamp = 0.0f;

    device_->CreateShaderResourceView(scene_color_.Get(), &srv_desc, srv_heap_->GetCPUDescriptorHandleForHeapStart());
    srv_desc.Format = DXGI_FORMAT_R32_FLOAT;
    auto depth_srv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    depth_srv.ptr += 2 * device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    device_->CreateShaderResourceView(depth_stencil_.Get(), &srv_desc, depth_srv);
}

void Renderer::create_srv_heap()
{
    D3D12_DESCRIPTOR_HEAP_DESC srv_heap_desc{};
    // Scene color, shadow depth, camera depth, white, imported images, then density.
    density_srv_index_ = static_cast<UINT>(4 + pending_images_.size());
    srv_heap_desc.NumDescriptors = density_srv_index_ + 2; // t5 density and contiguous t6 spot shadow.
    srv_heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srv_heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

    throw_if_failed(
        device_->CreateDescriptorHeap(&srv_heap_desc, IID_PPV_ARGS(&srv_heap_)),
        "Failed to create shader resource descriptor heap.");
}

void Renderer::create_frame_constant_buffers()
{
    for (FrameResources& frame : frame_resources_)
    {
        // Separate camera/light slots: the GPU consumes both after CPU recording finishes.
        create_mapped_constant_buffer(3 * frame_constant_stride, frame.frame_constant_buffer, frame.frame_constants);
    }
}

void Renderer::create_draw_constant_buffers()
{
    for (FrameResources& frame : frame_resources_)
    {
        create_mapped_constant_buffer(draw_constant_stride * draw_items_.size(), frame.draw_constant_buffer, frame.draw_constants);
    }
}

void Renderer::create_mapped_constant_buffer(UINT64 byte_count, ComPtr<ID3D12Resource>& buffer, std::uint8_t*& mapped_bytes)
{
    D3D12_HEAP_PROPERTIES heap_properties{};
    heap_properties.Type = D3D12_HEAP_TYPE_UPLOAD;
    heap_properties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    heap_properties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    heap_properties.CreationNodeMask = 1;
    heap_properties.VisibleNodeMask = 1;

    D3D12_RESOURCE_DESC buffer_desc{};
    buffer_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    buffer_desc.Alignment = 0;
    buffer_desc.Width = byte_count;
    buffer_desc.Height = 1;
    buffer_desc.DepthOrArraySize = 1;
    buffer_desc.MipLevels = 1;
    buffer_desc.Format = DXGI_FORMAT_UNKNOWN;
    buffer_desc.SampleDesc.Count = 1;
    buffer_desc.SampleDesc.Quality = 0;
    buffer_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    buffer_desc.Flags = D3D12_RESOURCE_FLAG_NONE;

    throw_if_failed(
        device_->CreateCommittedResource(
            &heap_properties,
            D3D12_HEAP_FLAG_NONE,
            &buffer_desc,
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&buffer)),
        "Failed to create constant buffer.");

    constexpr D3D12_RANGE read_range{0, 0};
    void* mapped_data = nullptr;
    throw_if_failed(
        buffer->Map(0, &read_range, &mapped_data),
        "Failed to map constant buffer.");
    mapped_bytes = static_cast<std::uint8_t*>(mapped_data);
}
}
