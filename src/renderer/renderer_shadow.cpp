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

    // Fixed-size companion target, independent of the window-size RTV heap.
    heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    throw_if_failed(device_->CreateDescriptorHeap(&heap_desc, IID_PPV_ARGS(&shaft_rtv_heap_)),
        "Failed to create shaft depth RTV heap.");
    desc.Format = DXGI_FORMAT_R32_FLOAT;
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    D3D12_CLEAR_VALUE empty{};
    empty.Format = desc.Format;
    empty.Color[0] = 1.0f;
    throw_if_failed(device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &empty, IID_PPV_ARGS(&shaft_depth_)),
        "Failed to create shaft blocker texture.");
    device_->CreateRenderTargetView(shaft_depth_.Get(), nullptr, shaft_rtv_heap_->GetCPUDescriptorHandleForHeapStart());
    handle = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += shaft_depth_srv_index_ * device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    device_->CreateShaderResourceView(shaft_depth_.Get(), &srv, handle);
}

void Renderer::render_shadow_depth()
{
    auto barrier = transition_barrier(shadow_depth_.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    command_list_->ResourceBarrier(1, &barrier);
    const auto dsv = shadow_dsv_heap_->GetCPUDescriptorHandleForHeapStart();
    auto shaft_barrier = transition_barrier(shaft_depth_.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    command_list_->ResourceBarrier(1, &shaft_barrier);
    const auto rtv = shaft_rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    command_list_->OMSetRenderTargets(1, &rtv, FALSE, &dsv);
    constexpr float empty[] = {1.0f, 0.0f, 0.0f, 0.0f};
    command_list_->ClearRenderTargetView(rtv, empty, 0, nullptr);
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
    shaft_barrier = transition_barrier(shaft_depth_.Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    command_list_->ResourceBarrier(1, &shaft_barrier);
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

}
