#include "renderer/renderer.h"
#include "renderer/dx12_helpers.h"

#include <algorithm>
#include <cstring>

namespace vr
{
void Renderer::create_shadow_resources()
{
    D3D12_DESCRIPTOR_HEAP_DESC heap_desc{};
    heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    heap_desc.NumDescriptors = 1;
    throw_if_failed(device_->CreateDescriptorHeap(&heap_desc, IID_PPV_ARGS(&shadow_dsv_heap_)),
        "Failed to create shadow DSV heap.");

    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = desc.Height = shadow_map_size;
    desc.DepthOrArraySize = desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_R32_TYPELESS;
    desc.SampleDesc.Count = 1;
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = DXGI_FORMAT_D32_FLOAT;
    clear.DepthStencil.Depth = 1.0f;
    throw_if_failed(device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear, IID_PPV_ARGS(&shadow_depth_)),
        "Failed to create shadow depth texture.");

    D3D12_DEPTH_STENCIL_VIEW_DESC dsv{};
    dsv.Format = DXGI_FORMAT_D32_FLOAT;
    dsv.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    device_->CreateDepthStencilView(shadow_depth_.Get(), &dsv,  shadow_dsv_heap_->GetCPUDescriptorHandleForHeapStart());
    
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
    srv.Format = DXGI_FORMAT_R32_FLOAT;
    srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srv.Texture2D.MipLevels = 1;
    auto handle = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    device_->CreateShaderResourceView(shadow_depth_.Get(), &srv, handle);
}

void Renderer::render_shadow_depth()
{
    auto barrier = transition_barrier(shadow_depth_.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    command_list_->ResourceBarrier(1, &barrier);
    const auto dsv = shadow_dsv_heap_->GetCPUDescriptorHandleForHeapStart();
    command_list_->OMSetRenderTargets(0, nullptr, FALSE, &dsv);
    command_list_->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
    const D3D12_VIEWPORT viewport{0, 0, float(shadow_map_size), float(shadow_map_size), 0, 1};
    const D3D12_RECT scissor{0, 0, LONG(shadow_map_size), LONG(shadow_map_size)};
    command_list_->RSSetViewports(1, &viewport);
    command_list_->RSSetScissorRects(1, &scissor);
    command_list_->SetGraphicsRootSignature(root_signature_.Get());
    command_list_->SetPipelineState(shadow_pipeline_state_.Get());
    ID3D12DescriptorHeap* heaps[] = {srv_heap_.Get(), material_sampler_heap_.Get()};
    command_list_->SetDescriptorHeaps(2, heaps);
    command_list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    command_list_->SetGraphicsRootConstantBufferView(1,current_frame_resources().frame_constant_buffer->GetGPUVirtualAddress() + frame_constant_stride);
        
    const auto draw_base = current_frame_resources().draw_constant_buffer->GetGPUVirtualAddress();
    for (const DrawItem& item : draw_items_)
    {
        command_list_->IASetVertexBuffers(0, 1, &item.mesh->vertex_buffer_view);
        command_list_->IASetIndexBuffer(&item.mesh->index_buffer_view);
        command_list_->SetGraphicsRootConstantBufferView(0,
            draw_base + D3D12_GPU_VIRTUAL_ADDRESS(item.draw_constant_index) * draw_constant_stride);
        bind_material(item.draw_constant_index);
        command_list_->DrawIndexedInstanced(item.mesh->index_count, 1, 0, 0, 0);
    }
    command_list_->OMSetRenderTargets(0, nullptr, FALSE, nullptr);
    barrier = transition_barrier(shadow_depth_.Get(),
        D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    command_list_->ResourceBarrier(1, &barrier);
}

void Renderer::draw_shadow_preview(D3D12_CPU_DESCRIPTOR_HANDLE target)
{
    command_list_->OMSetRenderTargets(1, &target, FALSE, nullptr);
    constexpr float border[] = {0.08f, 0.08f, 0.08f, 1.0f};
    command_list_->ClearRenderTargetView(target, border, 0, nullptr);
    // Keep the square light projection square, including on narrow/tall windows.
    const float side = float(std::min(current_width_, current_height_));
    const D3D12_VIEWPORT viewport{
        (current_width_ - side) * 0.5f, (current_height_ - side) * 0.5f, side, side, 0, 1};
    command_list_->RSSetViewports(1, &viewport);
    command_list_->RSSetScissorRects(1, &scissor_rect_);
    command_list_->SetGraphicsRootSignature(root_signature_.Get());
    command_list_->SetPipelineState(shadow_preview_pipeline_state_.Get());
    ID3D12DescriptorHeap* heaps[] = {srv_heap_.Get(), material_sampler_heap_.Get()};
    command_list_->SetDescriptorHeaps(2, heaps);
    auto srv = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    srv.ptr += device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    command_list_->SetGraphicsRootDescriptorTable(2, srv);
    command_list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    command_list_->DrawInstanced(3, 1, 0, 0);
}

std::vector<float> Renderer::read_shadow_depth()
{
    wait_for_gpu();
    const auto desc = shadow_depth_->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT64 byte_count = 0;
    device_->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, nullptr, nullptr, &byte_count);
    D3D12_RESOURCE_DESC buffer_desc{};
    buffer_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    buffer_desc.Width = byte_count;
    buffer_desc.Height = buffer_desc.DepthOrArraySize = buffer_desc.MipLevels = 1;
    buffer_desc.SampleDesc.Count = 1;
    buffer_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_READBACK;
    heap.CreationNodeMask = heap.VisibleNodeMask = 1;
    ComPtr<ID3D12Resource> readback;
    throw_if_failed(device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer_desc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readback)), "Failed to create depth readback.");
    throw_if_failed(current_frame_resources().command_allocator->Reset(), "Failed to reset readback allocator.");
    throw_if_failed(command_list_->Reset(current_frame_resources().command_allocator.Get(), nullptr),
        "Failed to reset readback commands.");
    auto barrier = transition_barrier(shadow_depth_.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_SOURCE);
    command_list_->ResourceBarrier(1, &barrier);
    D3D12_TEXTURE_COPY_LOCATION source{};
    source.pResource = shadow_depth_.Get();
    source.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    D3D12_TEXTURE_COPY_LOCATION destination{};
    destination.pResource = readback.Get();
    destination.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    destination.PlacedFootprint = footprint;
    command_list_->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
    barrier = transition_barrier(shadow_depth_.Get(),
        D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    command_list_->ResourceBarrier(1, &barrier);
    throw_if_failed(command_list_->Close(), "Failed to close depth readback.");
    ID3D12CommandList* lists[] = {command_list_.Get()};
    command_queue_->ExecuteCommandLists(1, lists);
    wait_for_gpu();
    void* bytes = nullptr;
    const D3D12_RANGE range{0, SIZE_T(byte_count)};
    throw_if_failed(readback->Map(0, &range, &bytes), "Failed to map depth readback.");
    std::vector<float> depths(std::size_t(shadow_map_size) * shadow_map_size);
    for (UINT row = 0; row < shadow_map_size; ++row)
        std::memcpy(depths.data() + std::size_t(row) * shadow_map_size,
            static_cast<const std::uint8_t*>(bytes) + footprint.Offset + std::size_t(row) * footprint.Footprint.RowPitch,
            shadow_map_size * sizeof(float));
    const D3D12_RANGE no_writes{0, 0};
    readback->Unmap(0, &no_writes);
    return depths;
}
}
