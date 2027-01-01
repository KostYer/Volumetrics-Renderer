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
        // Orbit recovers pivots from baked vertices. Scene 1 filters individual nodes by name.
        const bool needs_nodes = path.filename() == "scene_4.glb" || path.filename() == "scene_1.glb";
        imported = load_glb_scene(path, needs_nodes ? MeshPlacement::bake_all : MeshPlacement::share_repeated);
    }
    // Temporarily hide both concrete structures, including their shadows.
    constexpr bool show_scene_1_blocks = false;
    if (!show_scene_1_blocks && path.filename() == "scene_1.glb")
    {
        std::erase_if(imported.meshes, [](const ImportedMesh& mesh) {
            return mesh.name == "Cube.009" || mesh.name == "Cube.026" || mesh.name == "Cube.038";
        });
    }
    std::memcpy(scene_bounds_min_, imported.bounds_min, sizeof(scene_bounds_min_));
    const bool is_orbit = path.filename() == "scene_4.glb";
    canopy_available_ = path.filename() == "scene_1.glb";
    constexpr bool use_global_fog = true; // Temporary shaft comparison; keep authored markers intact.
    if (use_global_fog && !is_orbit)
        fog_box_constants_.density_profile = 3.0f;
    else if (!imported.fog_boxes.empty())
    {
        if (imported.fog_boxes.size() > 1)
            throw std::runtime_error("This renderer currently supports one fog_box marker per scene.");
        const auto& box = imported.fog_boxes.front();
        fog_depth_available_ = path.filename() == "scene_5.glb";
        std::memcpy(fog_box_constants_.world_to_local, box.world_to_local, sizeof(box.world_to_local));
        std::memcpy(fog_box_constants_.bounds_min, box.bounds_min, sizeof(box.bounds_min));
        std::memcpy(fog_box_constants_.bounds_max, box.bounds_max, sizeof(box.bounds_max));
        fog_box_constants_.density_profile = 1.0f;
    }
    else if (is_orbit)
    {
        // Extend the medium beyond the blockers so their shadows cross real fog.
        for (int axis = 0; axis < 3; ++axis)
        {
            fog_box_constants_.world_to_local[axis][axis] = 1.0f / 6.0f;
            fog_box_constants_.bounds_min[axis] = -1.0f;
            fog_box_constants_.bounds_max[axis] = 1.0f;
        }
        fog_box_constants_.density_profile = 2.0f;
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
    if (defaults.fog_extinction)
        default_fog_optics_.extinction_per_world_unit = *defaults.fog_extinction;
    fog_optics_ = default_fog_optics_;
    if (is_orbit)
        scene_.configure_orbit(imported);
    if (defaults.background_color)
        std::copy(defaults.background_color->begin(), defaults.background_color->end(), clear_color_);
    pending_images_ = std::move(imported.images);
}

void Renderer::create_scene_draw_items()
{
    if (scene_.objects().size() > (std::numeric_limits<UINT>::max)())
        throw std::length_error("Too many draw items.");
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
    auto volume_srv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    volume_srv.ptr += volumetric_srv_index_ * device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    device_->CreateShaderResourceView(volumetrics_.Get(), &srv_desc, volume_srv);
    srv_desc.Format = DXGI_FORMAT_R32_FLOAT;
    auto depth_srv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    depth_srv.ptr += 2 * device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    device_->CreateShaderResourceView(depth_stencil_.Get(), &srv_desc, depth_srv);
}

void Renderer::create_srv_heap()
{
    D3D12_DESCRIPTOR_HEAP_DESC srv_heap_desc{};
    // Scene color, shadow depth, camera depth, white, imported images, density, volumetrics.
    density_srv_index_ = static_cast<UINT>(4 + pending_images_.size());
    volumetric_srv_index_ = density_srv_index_ + 1;
    orbit_srv_index_ = volumetric_srv_index_ + 1;
    srv_heap_desc.NumDescriptors = orbit_srv_index_ + 1;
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
        const UINT views = orbit_depth_ ? 8 : 2; // Camera, sun, optional six cube faces.
        create_mapped_constant_buffer(views * frame_constant_stride, frame.frame_constant_buffer, frame.frame_constants);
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
