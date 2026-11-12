#include "renderer/renderer.h"
#include "renderer/dx12_helpers.h"
#include "assets/gltf_import.h"

#include <cstring>
#include <stdexcept>
#include <limits>
#include <iterator>
#include <filesystem>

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
    const auto path = std::filesystem::path(executable).parent_path() / "assets/scenes/ObjectsSet1.glb";
    const ImportedScene imported = load_glb_scene(path);
    if (imported.meshes.size() > (std::numeric_limits<UINT>::max)())
        throw std::length_error("Too many imported draw items.");
    scene_meshes_.reserve(imported.meshes.size());
    for (const ImportedMesh& mesh : imported.meshes)
        scene_meshes_.push_back(upload_mesh_geometry(mesh.geometry));
    scene_.set_imported_geometry(imported.meshes.size(), imported.bounds_min, imported.bounds_max,
        static_cast<float>(current_width_) / static_cast<float>(current_height_));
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
    create_fallback_texture();
    add_desaturate_texture();
}

void Renderer::create_scene_constant_buffers()
{
    create_frame_constant_buffers();
    create_draw_constant_buffers();
}

MeshGeometry Renderer::upload_mesh_geometry(const MeshData& data)
{
    const Vertex* vertices = data.vertices.data();
    const std::uint16_t* indices = data.indices.data();
    const std::size_t vertex_count = data.vertices.size();
    const std::size_t index_count = data.indices.size();
    if (vertex_count == 0 || index_count == 0)
    {
        throw std::invalid_argument("Cannot upload an empty mesh.");
    }
    if (vertex_count > (std::numeric_limits<UINT>::max)() / sizeof(Vertex) ||
        index_count > (std::numeric_limits<UINT>::max)() / sizeof(std::uint16_t))
    {
        throw std::length_error("Mesh exceeds D3D12 buffer-view size limits.");
    }
    for (std::uint16_t index : data.indices)
    {
        if (index >= vertex_count)
        {
            throw std::invalid_argument("Mesh index is outside the vertex array.");
        }
    }
    const UINT64 vertex_bytes = static_cast<UINT64>(vertex_count * sizeof(Vertex));
    const UINT64 index_bytes = static_cast<UINT64>(index_count * sizeof(std::uint16_t));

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
    mesh.index_buffer_view.Format = DXGI_FORMAT_R16_UINT;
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

void Renderer::create_fallback_texture()
{
    constexpr std::uint32_t white = 0xFFFFFFFFU;
    fallback_texture_ = upload_texture_2d(&white, 1, 1, fallback_texture_format);
    create_texture_srv(fallback_texture_.Get());
}
    
    
 void Renderer::add_desaturate_texture()
{
    D3D12_SHADER_RESOURCE_VIEW_DESC srv_desc{};
    srv_desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srv_desc.Format = desaturate_texture_format;
    srv_desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srv_desc.Texture2D.MostDetailedMip = 0;
    srv_desc.Texture2D.MipLevels = 1;
    srv_desc.Texture2D.PlaneSlice = 0;
    srv_desc.Texture2D.ResourceMinLODClamp = 0.0f;

   
    const UINT srv_descriptor_size = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    

    D3D12_CPU_DESCRIPTOR_HANDLE srv_handle =
        srv_heap_->GetCPUDescriptorHandleForHeapStart();

    srv_handle.ptr += static_cast<SIZE_T>(srv_descriptor_size); // Slot 1

    device_->CreateShaderResourceView(desaturate_rt_.Get(), &srv_desc, srv_handle);
}
    
 

ComPtr<ID3D12Resource> Renderer::upload_texture_2d(
    const std::uint32_t* pixels,
    UINT width,
    UINT height,
    DXGI_FORMAT format)
{
    D3D12_HEAP_PROPERTIES default_heap_properties{};
    default_heap_properties.Type = D3D12_HEAP_TYPE_DEFAULT;
    default_heap_properties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    default_heap_properties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    default_heap_properties.CreationNodeMask = 1;
    default_heap_properties.VisibleNodeMask = 1;

    D3D12_RESOURCE_DESC texture_desc{};
    texture_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    texture_desc.Alignment = 0;
    texture_desc.Width = width;
    texture_desc.Height = height;
    texture_desc.DepthOrArraySize = 1;
    texture_desc.MipLevels = 1;
    texture_desc.Format = format;
    texture_desc.SampleDesc.Count = 1;
    texture_desc.SampleDesc.Quality = 0;
    texture_desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    texture_desc.Flags = D3D12_RESOURCE_FLAG_NONE;

    ComPtr<ID3D12Resource> texture;
    throw_if_failed(
        device_->CreateCommittedResource(
            &default_heap_properties,
            D3D12_HEAP_FLAG_NONE,
            &texture_desc,
            D3D12_RESOURCE_STATE_COPY_DEST,
            nullptr,
            IID_PPV_ARGS(&texture)),
        "Failed to create texture.");

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT upload_footprint{};
    UINT upload_row_count = 0;
    UINT64 upload_row_size = 0;
    UINT64 upload_buffer_size = 0;
    device_->GetCopyableFootprints(
        &texture_desc,
        0,
        1,
        0,
        &upload_footprint,
        &upload_row_count,
        &upload_row_size,
        &upload_buffer_size);

    D3D12_HEAP_PROPERTIES upload_heap_properties{};
    upload_heap_properties.Type = D3D12_HEAP_TYPE_UPLOAD;
    upload_heap_properties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    upload_heap_properties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    upload_heap_properties.CreationNodeMask = 1;
    upload_heap_properties.VisibleNodeMask = 1;

    D3D12_RESOURCE_DESC upload_desc{};
    upload_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    upload_desc.Alignment = 0;
    upload_desc.Width = upload_buffer_size;
    upload_desc.Height = 1;
    upload_desc.DepthOrArraySize = 1;
    upload_desc.MipLevels = 1;
    upload_desc.Format = DXGI_FORMAT_UNKNOWN;
    upload_desc.SampleDesc.Count = 1;
    upload_desc.SampleDesc.Quality = 0;
    upload_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    upload_desc.Flags = D3D12_RESOURCE_FLAG_NONE;

    ComPtr<ID3D12Resource> texture_upload_buffer;
    throw_if_failed(
        device_->CreateCommittedResource(
            &upload_heap_properties,
            D3D12_HEAP_FLAG_NONE,
            &upload_desc,
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&texture_upload_buffer)),
        "Failed to create checker texture upload buffer.");

    constexpr D3D12_RANGE read_range{0, 0};
    void* mapped_data = nullptr;
    throw_if_failed(texture_upload_buffer->Map(0, &read_range, &mapped_data), "Failed to map checker texture upload buffer.");

    std::uint8_t* upload_bytes = static_cast<std::uint8_t*>(mapped_data) + upload_footprint.Offset;
    const UINT source_row_bytes = width * sizeof(std::uint32_t);
    for (UINT y = 0; y < height; ++y)
    {
        std::memcpy(
            upload_bytes + (static_cast<std::size_t>(y) * upload_footprint.Footprint.RowPitch),
            pixels + (static_cast<std::size_t>(y) * width),
            source_row_bytes);
    }
    texture_upload_buffer->Unmap(0, nullptr);

    throw_if_failed(
        current_frame_resources().command_allocator->Reset(),
        "Failed to reset command allocator for texture upload.");
    throw_if_failed(
        command_list_->Reset(current_frame_resources().command_allocator.Get(), nullptr),
        "Failed to reset command list for texture upload.");

    D3D12_TEXTURE_COPY_LOCATION destination{};
    destination.pResource = texture.Get();
    destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    destination.SubresourceIndex = 0;

    D3D12_TEXTURE_COPY_LOCATION source{};
    source.pResource = texture_upload_buffer.Get();
    source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    source.PlacedFootprint = upload_footprint;

    command_list_->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);

    D3D12_RESOURCE_BARRIER texture_ready = transition_barrier(
        texture.Get(),
        D3D12_RESOURCE_STATE_COPY_DEST,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    command_list_->ResourceBarrier(1, &texture_ready);

    throw_if_failed(command_list_->Close(), "Failed to close texture upload command list.");

    ID3D12CommandList* command_lists[] = {command_list_.Get()};
    command_queue_->ExecuteCommandLists(1, command_lists);
    wait_for_gpu();

    return texture;
}
    
    
void Renderer::create_srv_heap()
{
    D3D12_DESCRIPTOR_HEAP_DESC srv_heap_desc{};
    srv_heap_desc.NumDescriptors = 2;
    srv_heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srv_heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

    throw_if_failed(
        device_->CreateDescriptorHeap(&srv_heap_desc, IID_PPV_ARGS(&srv_heap_)),
        "Failed to create shader resource descriptor heap.");
}

void Renderer::create_texture_srv(ID3D12Resource* texture)
{
    create_srv_heap();

    D3D12_SHADER_RESOURCE_VIEW_DESC srv_desc{};
    srv_desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srv_desc.Format = fallback_texture_format;
    srv_desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srv_desc.Texture2D.MostDetailedMip = 0;
    srv_desc.Texture2D.MipLevels = 1;
    srv_desc.Texture2D.PlaneSlice = 0;
    srv_desc.Texture2D.ResourceMinLODClamp = 0.0f;

    device_->CreateShaderResourceView(texture, &srv_desc, srv_heap_->GetCPUDescriptorHandleForHeapStart());
}

void Renderer::create_frame_constant_buffers()
{
    for (FrameResources& frame : frame_resources_)
    {
        create_mapped_constant_buffer(frame_constant_stride, frame.frame_constant_buffer, frame.frame_constants);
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
