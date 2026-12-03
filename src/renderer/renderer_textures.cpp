#include "renderer/renderer.h"
#include "renderer/dx12_helpers.h"
#include "platform/startup_trace.h"

#include "assets/texture_mips.h"
#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace vr
{
namespace
{
D3D12_TEXTURE_ADDRESS_MODE address_mode(std::uint32_t wrap)
{
    if (wrap == 33071) return D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    if (wrap == 33648) return D3D12_TEXTURE_ADDRESS_MODE_MIRROR;
    return D3D12_TEXTURE_ADDRESS_MODE_WRAP;
}
}

ComPtr<ID3D12Resource> Renderer::upload_material_texture(const ImportedImage& image)
{
    StartupTimer timer("Texture total: " + image.name);
    const auto levels = load_image_mips_cached(image, texture_cache_directory_);
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = levels[0].width;
    desc.Height = levels[0].height;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = static_cast<UINT16>(levels.size());
    desc.Format = DXGI_FORMAT_R8G8B8A8_TYPELESS;
    desc.SampleDesc.Count = 1;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    ComPtr<ID3D12Resource> texture;
    throw_if_failed(device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&texture)), "Cannot create material texture.");

    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> footprints(levels.size());
    UINT64 upload_bytes = 0;
    device_->GetCopyableFootprints(&desc, 0, desc.MipLevels, 0, footprints.data(), nullptr, nullptr, &upload_bytes);
    D3D12_RESOURCE_DESC upload_desc{};
    upload_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    upload_desc.Width = upload_bytes;
    upload_desc.Height = upload_desc.DepthOrArraySize = upload_desc.MipLevels = 1;
    upload_desc.SampleDesc.Count = 1;
    upload_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    heap.Type = D3D12_HEAP_TYPE_UPLOAD;
    ComPtr<ID3D12Resource> upload;
    throw_if_failed(device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &upload_desc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&upload)), "Cannot create texture upload buffer.");
    void* data = nullptr;
    const D3D12_RANGE read_range{0, 0};
    throw_if_failed(upload->Map(0, &read_range, &data), "Cannot map texture upload buffer.");
    for (std::size_t mip = 0; mip < levels.size(); ++mip)
        for (UINT row = 0; row < levels[mip].height; ++row)
            std::memcpy(static_cast<std::uint8_t*>(data) + footprints[mip].Offset +
                std::size_t(row) * footprints[mip].Footprint.RowPitch,
                levels[mip].pixels.data() + std::size_t(row) * levels[mip].width * 4, levels[mip].width * 4);
    upload->Unmap(0, nullptr);
    throw_if_failed(current_frame_resources().command_allocator->Reset(), "Cannot reset texture upload allocator.");
    throw_if_failed(command_list_->Reset(current_frame_resources().command_allocator.Get(), nullptr),
        "Cannot reset texture upload list.");
    for (UINT mip = 0; mip < levels.size(); ++mip)
    {
        D3D12_TEXTURE_COPY_LOCATION source{};
        source.pResource = upload.Get();
        source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        source.PlacedFootprint = footprints[mip];
        D3D12_TEXTURE_COPY_LOCATION target{};
        target.pResource = texture.Get();
        target.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        target.SubresourceIndex = mip;
        command_list_->CopyTextureRegion(&target, 0, 0, 0, &source, nullptr);
    }
    auto barrier = transition_barrier(texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    command_list_->ResourceBarrier(1, &barrier);
    throw_if_failed(command_list_->Close(), "Cannot close texture upload list.");
    ID3D12CommandList* lists[]{command_list_.Get()};
    command_queue_->ExecuteCommandLists(1, lists);
    wait_for_gpu(); // Keep upload alive until every mip copy completes.
    return texture;
}

void Renderer::create_material_textures()
{
    // White is neutral for color and for factor * roughness; UNORM keeps it a data-safe fallback.
    material_textures_.push_back(upload_material_texture(ImportedImage{"White", {}, false}));
    for (const auto& image : pending_images_)
    {
        try { material_textures_.push_back(upload_material_texture(image)); }
        catch (const std::exception& error)
        { throw std::runtime_error("Texture '" + image.name + "': " + error.what()); }
    }
    const UINT descriptor_size = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    auto srv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    srv.ptr += 3 * descriptor_size;
    for (std::size_t index = 0; index < material_textures_.size(); ++index)
    {
        const auto& texture = material_textures_[index];
        D3D12_SHADER_RESOURCE_VIEW_DESC view{};
        const bool srgb = index > 0 && pending_images_[index - 1].srgb;
        view.Format = srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
        view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        view.Texture2D.MipLevels = texture->GetDesc().MipLevels;
        device_->CreateShaderResourceView(texture.Get(), &view, srv);
        srv.ptr += descriptor_size;
    }
    pending_images_.clear();
    pending_images_.shrink_to_fit();
    D3D12_DESCRIPTOR_HEAP_DESC heap{};
    heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER;
    if (scene_.materials().size() > D3D12_MAX_SHADER_VISIBLE_SAMPLER_HEAP_SIZE / 3)
        throw std::runtime_error("Too many materials for the color/roughness/normal sampler heap.");
    heap.NumDescriptors = static_cast<UINT>(scene_.materials().size() * 3);
    heap.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    throw_if_failed(device_->CreateDescriptorHeap(&heap, IID_PPV_ARGS(&material_sampler_heap_)),
        "Cannot create material sampler heap.");
    auto sampler = material_sampler_heap_->GetCPUDescriptorHandleForHeapStart();
    const UINT sampler_size = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
    for (const auto& material : scene_.materials())
    {
        D3D12_SAMPLER_DESC desc{};
        desc.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        desc.AddressU = address_mode(material.wrap_u);
        desc.AddressV = address_mode(material.wrap_v);
        desc.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        desc.MaxAnisotropy = 1;
        desc.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        // Previous: allow all mip levels for every base-color material.
        // desc.MaxLOD = D3D12_FLOAT32_MAX;
        // Leaves use mip 0 only, preserving the original alpha-cutout mask.
        // Linear filtering within that level remains enabled.
        desc.MaxLOD = material.autumn_leaves ? 0.0f : D3D12_FLOAT32_MAX;
        device_->CreateSampler(&desc, sampler);
        sampler.ptr += sampler_size;
        // The leaf override applies only to base color/alpha, not data maps.
        desc.MaxLOD = D3D12_FLOAT32_MAX;
        desc.AddressU = address_mode(material.roughness_wrap_u);
        desc.AddressV = address_mode(material.roughness_wrap_v);
        device_->CreateSampler(&desc, sampler);
        sampler.ptr += sampler_size;
        desc.AddressU = address_mode(material.normal_wrap_u);
        desc.AddressV = address_mode(material.normal_wrap_v);
        device_->CreateSampler(&desc, sampler);
        sampler.ptr += sampler_size;
    }
}

void Renderer::bind_material(UINT draw_index)
{
    const auto material_index = scene_.objects().at(draw_index).material_index;
    const auto& material = scene_.materials().at(material_index);
    const auto image_index = material.base_color_image < 0 ? 0 : std::size_t(material.base_color_image) + 1;
    auto srv = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    srv.ptr += (3 + image_index) *
        device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    command_list_->SetGraphicsRootDescriptorTable(3, srv);
    auto sampler = material_sampler_heap_->GetGPUDescriptorHandleForHeapStart();
    sampler.ptr += (3 * material_index) * device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
    command_list_->SetGraphicsRootDescriptorTable(4, sampler);

    const auto roughness_index = material.roughness_image < 0 ? 0 : std::size_t(material.roughness_image) + 1;
    auto roughness_srv = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    roughness_srv.ptr += (3 + roughness_index) *
        device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    command_list_->SetGraphicsRootDescriptorTable(7, roughness_srv);
    auto roughness_sampler = material_sampler_heap_->GetGPUDescriptorHandleForHeapStart();
    roughness_sampler.ptr += (3 * material_index + 1) *
        device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
    command_list_->SetGraphicsRootDescriptorTable(8, roughness_sampler);
    const auto normal_index = material.normal_image < 0 ? 0 : std::size_t(material.normal_image) + 1;
    auto normal_srv = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    normal_srv.ptr += (3 + normal_index) *
        device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    command_list_->SetGraphicsRootDescriptorTable(9, normal_srv);
    auto normal_sampler = material_sampler_heap_->GetGPUDescriptorHandleForHeapStart();
    normal_sampler.ptr += (3 * material_index + 2) *
        device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
    command_list_->SetGraphicsRootDescriptorTable(10, normal_sampler);
    (void)normal_srv;
    (void)normal_sampler;
}
}
