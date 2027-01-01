#include "renderer/renderer.h"
#include "renderer/dx12_helpers.h"
#include "platform/startup_trace.h"
#include <d3d12sdklayers.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace vr
{
bool Renderer::validate_debug_layer()
{
    wait_for_gpu();
    ComPtr<ID3D12InfoQueue> messages;
    if (FAILED(device_.As(&messages))) return false;
    const UINT64 count = messages->GetNumStoredMessagesAllowedByRetrievalFilter();
    for (UINT64 index = 0; index < count; ++index)
    {
        SIZE_T byte_count = 0;
        throw_if_failed(messages->GetMessage(index, nullptr, &byte_count), "Failed to read debug message size.");
        std::vector<std::uint8_t> storage(byte_count);
        auto* message = reinterpret_cast<D3D12_MESSAGE*>(storage.data());
        throw_if_failed(messages->GetMessage(index, message, &byte_count), "Failed to read debug message.");
        if (message->Severity == D3D12_MESSAGE_SEVERITY_ERROR ||
            message->Severity == D3D12_MESSAGE_SEVERITY_CORRUPTION)
        {
            throw std::runtime_error(message->pDescription);
        }
    }
    return true;
}

Renderer::~Renderer()
{
    if (fence_event_ != nullptr)
    {
        try
        {
            wait_for_gpu();
        }
        catch (const std::exception& error)
        {
            OutputDebugStringA(error.what());
        }
        CloseHandle(fence_event_);
    }
}

void Renderer::initialize(HWND window)
{
    StartupTimer total("Renderer initialization total");
    const auto timed = [](const char* label, auto&& work) {
        StartupTimer timer(label);
        work();
    };
    read_initial_window_size(window);
    ComPtr<IDXGIFactory4> factory;
    timed("DXGI factory", [&] { factory = create_dxgi_factory_with_optional_debug_layer(); });
    timed("D3D12 device", [&] { create_d3d12_device(); });
    create_direct_command_queue();
    timed("Swap chain", [&] { create_swap_chain_for_window(factory.Get(), window); });
    frame_index_ = swap_chain_->GetCurrentBackBufferIndex();

    create_command_recording_objects();
    timed("Shaders and pipelines", [&] { create_lit_mesh_pipeline(); });
    create_gpu_synchronization_objects();
    timed("Scene meshes", [&] { create_scene_mesh_resources(); });
    // Scene defaults choose the clear color before target creation (and on resize).
    create_window_size_dependent_resources();
    create_scene_draw_items();
    timed("Scene textures", [&] { create_scene_texture_resources(); }); // Color/depth must already exist.
    create_scene_constant_buffers();
}

void Renderer::read_initial_window_size(HWND window)
{
    RECT client_rect{};
    if (GetClientRect(window, &client_rect) == FALSE)
    {
        throw std::runtime_error("Failed to query window client size.");
    }

    const LONG client_width = client_rect.right - client_rect.left;
    const LONG client_height = client_rect.bottom - client_rect.top;
    current_width_ = client_width > 0 ? static_cast<UINT>(client_width) : window_width;
    current_height_ = client_height > 0 ? static_cast<UINT>(client_height) : window_height;
}

ComPtr<IDXGIFactory4> Renderer::create_dxgi_factory_with_optional_debug_layer()
{
    UINT factory_flags = 0;

#if defined(_DEBUG)
    ComPtr<ID3D12Debug> debug_controller;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug_controller))))
    {
        debug_controller->EnableDebugLayer();
        factory_flags |= DXGI_CREATE_FACTORY_DEBUG;
    }
#endif

    ComPtr<IDXGIFactory4> factory;
    throw_if_failed(
        CreateDXGIFactory2(factory_flags, IID_PPV_ARGS(&factory)),
        "Failed to create DXGI factory.");

    return factory;
}

void Renderer::create_d3d12_device()
{
    throw_if_failed(
        D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device_)),
        "Failed to create DirectX 12 device.");
}

void Renderer::create_direct_command_queue()
{
    D3D12_COMMAND_QUEUE_DESC queue_desc{};
    queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    queue_desc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;

    throw_if_failed(
        device_->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&command_queue_)),
        "Failed to create command queue.");
}

void Renderer::create_swap_chain_for_window(IDXGIFactory4* factory, HWND window)
{
    DXGI_SWAP_CHAIN_DESC1 swap_chain_desc{};
    swap_chain_desc.Width = current_width_;
    swap_chain_desc.Height = current_height_;
    swap_chain_desc.Format = back_buffer_format;
    swap_chain_desc.SampleDesc.Count = 1;
    swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swap_chain_desc.BufferCount = frame_count;
    swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    ComPtr<IDXGISwapChain1> swap_chain;
    throw_if_failed(
        factory->CreateSwapChainForHwnd(
            command_queue_.Get(),
            window,
            &swap_chain_desc,
            nullptr,
            nullptr,
            &swap_chain),
        "Failed to create swap chain.");

    throw_if_failed(
        factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER),
        "Failed to configure DXGI window association.");

    throw_if_failed(
        swap_chain.As(&swap_chain_),
        "Failed to query swap chain interface.");
}

void Renderer::create_window_size_dependent_resources()
{
    create_render_targets();
    create_depth_stencil();
    create_hdr_targets();
    update_viewport_and_scissor();
}

void Renderer::create_gpu_synchronization_objects()
{
    create_fence();
}

void Renderer::render_first_frame()
{
    InputState input{};
    input.delta_seconds = 0;
    render(input);
    wait_for_gpu();
}

PanelValues Renderer::panel_values() const
{
    const auto& light = scene_.directional_light();
    const auto& d = light.direction_to_light;
    constexpr float degrees = 180.0f / std::numbers::pi_v<float>;
    return {fog_optics_.extinction_per_world_unit, fog_optics_.scattering_albedo,
        fog_optics_.phase_g, fog_light_multiplier_, std::atan2(d[0], d[2]) * degrees,
        std::atan2(d[1], std::hypot(d[0], d[2])) * degrees, light.intensity,
        scene_.ambient_light_intensity(), scene_.exposure_stops(), scene_.camera_frame().far_plane, density_slice_index_,
        density_uniform_ ? 0u : static_cast<unsigned>(density_frequency_), density_octave_count_,
        fog_animation_enabled_, scene_.point_light().enabled, scene_.spot_light().enabled,
        scene_.back_face_culling_enabled(), scene_.desaturation_enabled(), scene_.tone_mapping_enabled(),
        scene_.display_encoding_enabled(), shadow_preview_enabled_, camera_depth_preview_enabled_,
        hdr_debug_enabled_, ray_preview_enabled_, fog_interval_preview_enabled_, density_slice_preview_enabled_,
        additive_shafts_, adaptive_shafts_, shaft_softness_, shaft_warmth_, shaft_gain_,
        !scene_.orbit_blocks().empty(), canopy_available_, fine_fog_shadows_,
        fog_depth_available_, double_fog_depth_, fog_box_constants_.density_profile == 3.0f,
        shadow_suppression_};
}

void Renderer::render(const InputState& input)
{
    if (is_minimized_)
    {
        return;
    }

    wait_for_current_frame_resources();

    if (input.canopy_view && canopy_available_)
    {
        InputState preset{};
        preset.canopy_view = true;
        preset.reset_camera = preset.reset_exposure = true;
        preset.edits.azimuth = -174.0f;
        preset.edits.elevation = 32.0f;
        preset.edits.intensity = 4.0f;
        preset.edits.ambient = 0.2f;
        scene_.update(preset);
        additive_shafts_ = false;
        fine_fog_shadows_ = true;
        fog_optics_ = default_fog_optics_;
        fog_optics_.extinction_per_world_unit = 0.04f;
        fog_optics_.phase_g = 0.8f;
        fog_light_multiplier_ = 1.0f;
        if (!density_uniform_)
        {
            density_uniform_ = true;
            create_density_texture();
        }
        shadow_preview_enabled_ = camera_depth_preview_enabled_ = hdr_debug_enabled_ = false;
        ray_preview_enabled_ = fog_interval_preview_enabled_ = density_slice_preview_enabled_ = false;
    }
    else
        scene_.update(input);
    if (input.toggle_fine_fog_shadows) fine_fog_shadows_ = !fine_fog_shadows_;
    if (input.toggle_shadow_suppression) shadow_suppression_ = !shadow_suppression_;
    if (input.toggle_double_fog_depth && fog_depth_available_) double_fog_depth_ = !double_fog_depth_;
    if (input.toggle_additive_shafts) additive_shafts_ = !additive_shafts_;
    if (input.toggle_adaptive_shafts) adaptive_shafts_ = !adaptive_shafts_;
    const auto& edit = input.edits;
    if (edit.shaft_softness) shaft_softness_ = std::clamp(*edit.shaft_softness, 0.0f, 16.0f);
    if (edit.shaft_warmth) shaft_warmth_ = std::clamp(*edit.shaft_warmth, 0.0f, 1.0f);
    if (edit.shaft_gain) shaft_gain_ = std::clamp(*edit.shaft_gain, 0.0f, 8.0f);
    if (edit.extinction) fog_optics_.extinction_per_world_unit = std::clamp(*edit.extinction, 0.0f, 0.4f);
    if (edit.albedo) fog_optics_.scattering_albedo = std::clamp(*edit.albedo, 0.0f, 1.0f);
    if (edit.phase) fog_optics_.phase_g = std::clamp(*edit.phase, -0.8f, 0.8f);
    if (edit.gain) fog_light_multiplier_ = std::clamp(*edit.gain, 0.0f, 48.0f);
    if (edit.slice) density_slice_index_ = std::min<unsigned>(*edit.slice, density_texture_size - 1);
    if (std::isfinite(input.delta_seconds) && input.delta_seconds > 0.0f)
    {
        if (canopy_available_)
            foliage_phase_ = std::fmod(foliage_phase_ + 0.37 * input.delta_seconds, 2.0 * std::numbers::pi);
        const float extinction_change = static_cast<float>(input.fog_extinction_up)
            - static_cast<float>(input.fog_extinction_down);
        const float scattering_change = static_cast<float>(input.fog_scattering_up)
            - static_cast<float>(input.fog_scattering_down);
        const float phase_change = static_cast<float>(input.fog_phase_up)
            - static_cast<float>(input.fog_phase_down);
        const float fog_light_change = static_cast<float>(input.fog_light_up)
            - static_cast<float>(input.fog_light_down);
        fog_optics_.extinction_per_world_unit = std::clamp(
            fog_optics_.extinction_per_world_unit + extinction_change * 0.08f * input.delta_seconds,
            0.0f, 0.4f);
        fog_optics_.scattering_albedo = std::clamp(
            fog_optics_.scattering_albedo + scattering_change * 0.5f * input.delta_seconds,
            0.0f, 1.0f);
        fog_optics_.phase_g = std::clamp(
            fog_optics_.phase_g + phase_change * 0.5f * input.delta_seconds,
            -0.8f, 0.8f);
        fog_light_multiplier_ = std::clamp(
            fog_light_multiplier_ + fog_light_change * 12.0f * input.delta_seconds,
            0.0f, 48.0f);
    }
    if (input.reset_fog_optics)
    {
        fog_optics_ = default_fog_optics_;
        fog_light_multiplier_ = default_fog_light_multiplier;
    }
    const bool variable_density = fog_box_constants_.density_profile != 3.0f;
    if (variable_density && input.fog_animation_key && !was_fog_animation_key_down_)
        fog_animation_enabled_ = !fog_animation_enabled_;
    was_fog_animation_key_down_ = input.fog_animation_key;
    if (input.reset_fog_animation)
    {
        fog_scroll_offset_ = 0.0;
        fog_animation_enabled_ = false;
    }
    if (fog_animation_enabled_ && std::isfinite(input.delta_seconds) && input.delta_seconds > 0.0f)
    {
       // constexpr double texture_tiles_per_second = 0.05;
        constexpr float world_units_per_second = 2.0f;
        constexpr float world_units_per_tile = fog_tile_length_world;
        constexpr double texture_tiles_per_second = world_units_per_second / world_units_per_tile;
        fog_scroll_offset_ = std::fmod(
            fog_scroll_offset_ + texture_tiles_per_second * input.delta_seconds, 1.0);
    }
    bool density_changed = false;
    if (variable_density && input.density_frequency_key && !was_density_frequency_key_down_)
    {
        if (density_uniform_)
        {
            density_uniform_ = false;
            density_frequency_ = 4.0f;
        }
        else if (density_frequency_ == 4.0f) density_frequency_ = 8.0f;
        else if (density_frequency_ == 8.0f) density_frequency_ = 2.0f;
        else density_uniform_ = true;
        density_changed = true;
    }
    was_density_frequency_key_down_ = input.density_frequency_key;
    if (variable_density && input.density_octaves_key && !was_density_octaves_key_down_)
    {
        density_octave_count_ = density_octave_count_ == 1 ? 2 : 1;
        density_changed = true;
    }
    was_density_octaves_key_down_ = input.density_octaves_key;
    if (density_changed) create_density_texture();
    if (input.shadow_preview_key && !was_shadow_preview_key_down_)
        shadow_preview_enabled_ = !shadow_preview_enabled_;
    was_shadow_preview_key_down_ = input.shadow_preview_key;
    if (input.camera_depth_preview_key && !was_camera_depth_preview_key_down_)
        camera_depth_preview_enabled_ = !camera_depth_preview_enabled_;
    was_camera_depth_preview_key_down_ = input.camera_depth_preview_key;
    if (input.hdr_debug_key && !was_hdr_debug_key_down_)
        hdr_debug_enabled_ = !hdr_debug_enabled_;
    was_hdr_debug_key_down_ = input.hdr_debug_key;
    if (input.ray_preview_key && !was_ray_preview_key_down_)
        ray_preview_enabled_ = !ray_preview_enabled_;
    was_ray_preview_key_down_ = input.ray_preview_key;
    if (input.fog_interval_preview_key && !was_fog_interval_preview_key_down_)
        fog_interval_preview_enabled_ = !fog_interval_preview_enabled_;
    was_fog_interval_preview_key_down_ = input.fog_interval_preview_key;
    if (input.density_slice_key && !was_density_slice_key_down_)
        density_slice_preview_enabled_ = !density_slice_preview_enabled_;
    was_density_slice_key_down_ = input.density_slice_key;
    if (density_slice_preview_enabled_)
    {
        if (input.density_slice_previous && !was_density_slice_previous_down_ && density_slice_index_ > 0)
            --density_slice_index_;
        if (input.density_slice_next && !was_density_slice_next_down_ && density_slice_index_ + 1 < density_texture_size)
            ++density_slice_index_;
    }
    was_density_slice_previous_down_ = input.density_slice_previous;
    was_density_slice_next_down_ = input.density_slice_next;
    const bool desaturate = scene_.desaturation_enabled();

    throw_if_failed(
        current_frame_resources().command_allocator->Reset(),
        "Failed to reset command allocator.");

    throw_if_failed(
        command_list_->Reset(current_frame_resources().command_allocator.Get(), nullptr),
        "Failed to reset command list.");

    orbit_shadows_ = !input.bypass_orbit_shadows;
    update_draw_constants();
    if (orbit_depth_ && orbit_shadows_) render_orbit_depth();
    render_shadow_depth();

    D3D12_RESOURCE_BARRIER to_render_target = transition_barrier(
        render_targets_[frame_index_].Get(),
        D3D12_RESOURCE_STATE_PRESENT,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    command_list_->ResourceBarrier(1, &to_render_target);
    D3D12_RESOURCE_BARRIER scene_writes[] = {
        transition_barrier(scene_color_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            D3D12_RESOURCE_STATE_RENDER_TARGET),
        transition_barrier(depth_stencil_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            D3D12_RESOURCE_STATE_DEPTH_WRITE)
    };
    command_list_->ResourceBarrier(2, scene_writes);

    const auto render_target_view = current_render_target_view();
    const auto depth_stencil_view = current_depth_stencil_view();
    const auto scene_render_target_view = scene_color_target_view();

    command_list_->OMSetRenderTargets(1, &scene_render_target_view, FALSE, &depth_stencil_view);

   
    command_list_->ClearRenderTargetView(scene_render_target_view, clear_color_, 0, nullptr);
    command_list_->ClearDepthStencilView(depth_stencil_view, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    command_list_->SetGraphicsRootSignature(root_signature_.Get());
    command_list_->SetPipelineState(current_pipeline_state());
    command_list_->RSSetViewports(1, &viewport_);
    command_list_->RSSetScissorRects(1, &scissor_rect_);
    command_list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    command_list_->SetGraphicsRootConstantBufferView(1,current_frame_resources().frame_constant_buffer->GetGPUVirtualAddress());
    ID3D12DescriptorHeap* scene_heaps[] = {srv_heap_.Get(), material_sampler_heap_.Get()};
    command_list_->SetDescriptorHeaps(2, scene_heaps);
    auto shadow_srv = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    shadow_srv.ptr += device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    command_list_->SetGraphicsRootDescriptorTable(2, shadow_srv);
        
    const D3D12_GPU_VIRTUAL_ADDRESS draw_constant_base =
        current_frame_resources().draw_constant_buffer->GetGPUVirtualAddress();
    for (const DrawItem& draw_item : draw_items_)
    {
        const MeshGeometry& mesh = *draw_item.mesh;
        command_list_->IASetVertexBuffers(0, 1, &mesh.vertex_buffer_view);
        command_list_->IASetIndexBuffer(&mesh.index_buffer_view);
        command_list_->SetGraphicsRootConstantBufferView(
            0,
            draw_constant_base +
                (static_cast<D3D12_GPU_VIRTUAL_ADDRESS>(draw_item.draw_constant_index) * draw_constant_stride));
        bind_material(draw_item.draw_constant_index);
        const auto& object = scene_.objects().at(draw_item.draw_constant_index);
        const auto& material = scene_.materials().at(object.material_index);
        command_list_->SetPipelineState(material.double_sided
            ? no_cull_pipeline_state_.Get() : current_pipeline_state());
        command_list_->DrawIndexedInstanced(mesh.index_count, 1, 0, 0, 0);
    }

    // Unbind scene outputs before exposing them as fullscreen shader inputs.
    command_list_->OMSetRenderTargets(1, &render_target_view, FALSE, nullptr);
    D3D12_RESOURCE_BARRIER scene_reads[] = {
        transition_barrier(scene_color_.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
        transition_barrier(depth_stencil_.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE)
    };
    command_list_->ResourceBarrier(2, scene_reads);

    ID3D12DescriptorHeap* fullscreen_heaps[] = {srv_heap_.Get(), material_sampler_heap_.Get()};
    command_list_->SetDescriptorHeaps(2, fullscreen_heaps);
    const auto color_srv = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    auto camera_depth_srv = color_srv;
    camera_depth_srv.ptr += 2 * device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    command_list_->SetGraphicsRootDescriptorTable(2, color_srv); // t0: scene color
    // The fullscreen shader reuses the material t1 slot for shadow depth.
    command_list_->SetGraphicsRootDescriptorTable(3, shadow_srv); // t1: directional shadow
    command_list_->SetGraphicsRootDescriptorTable(5, camera_depth_srv); // t2: camera depth
    auto density_srv = color_srv;
    density_srv.ptr += density_srv_index_ *
        device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    command_list_->SetGraphicsRootDescriptorTable(13, density_srv); // t5: 3D scalar density
    auto orbit_srv = color_srv;
    orbit_srv.ptr += orbit_srv_index_ * device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    command_list_->SetGraphicsRootDescriptorTable(9, orbit_srv); // t4: material normal slot reused for cube depth
    const DensitySliceConstants density_slice_constants{
        density_slice_index_, density_texture_size, static_cast<float>(fog_scroll_offset_)};
    command_list_->SetGraphicsRoot32BitConstants(14, 4, &density_slice_constants, 0); // b5
    command_list_->SetGraphicsRoot32BitConstants(15, 3, &fog_optics_, 0); // b6
    command_list_->SetGraphicsRoot32BitConstant(6, hdr_debug_enabled_ ? 1u : 0u, 0); // b2
    const float exposure_stops = scene_.exposure_stops();
    command_list_->SetGraphicsRoot32BitConstants(6, 1, &exposure_stops, 1); // b2, second value
    const bool tone_map_enabled = scene_.tone_mapping_enabled();
    command_list_->SetGraphicsRoot32BitConstant(6, tone_map_enabled? 1u : 0u, 2); // b2 third value
    command_list_->SetGraphicsRoot32BitConstant(
        6, scene_.display_encoding_enabled() ? 1u : 0u, 3); // b2 fourth value
    const CameraRayConstants camera_rays = make_camera_ray_constants();
    command_list_->SetGraphicsRoot32BitConstants(11, 20, &camera_rays, 0); // b3
    auto box = fog_box_constants_;
    if (double_fog_depth_)
    {
        // Scene 5 looks along local Z. Expand equally toward and away from the camera.
        const float half_depth = (box.bounds_max[2] - box.bounds_min[2]) * 0.5f;
        box.bounds_min[2] -= half_depth;
        box.bounds_max[2] += half_depth;
    }
    box.preview_enabled = fog_interval_preview_enabled_ ? 1.0f : 0.0f;
    command_list_->SetGraphicsRoot32BitConstants(12, 20, &box, 0); // b4
    command_list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // Transmission precedes ray preview. A shadow preview replaces the entire output.
    const bool show_shadow = shadow_preview_enabled_ && !density_slice_preview_enabled_;
    if (!show_shadow && !density_slice_preview_enabled_ && !camera_depth_preview_enabled_ &&
        (!ray_preview_enabled_ || fog_interval_preview_enabled_))
        draw_volumetrics();

    auto volume_srv = color_srv;
    volume_srv.ptr += volumetric_srv_index_ * device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    command_list_->SetGraphicsRootDescriptorTable(7, volume_srv); // t3: integrated light + transmission
    command_list_->SetPipelineState(density_slice_preview_enabled_
        ? density_slice_pipeline_state_.Get()
        : camera_depth_preview_enabled_
        ? camera_depth_preview_pipeline_state_.Get()
        : (desaturate && !ray_preview_enabled_ && !fog_interval_preview_enabled_)
            ? fullscreen_pipeline_state_.Get() : copy_pipeline_state_.Get());
    if (show_shadow) draw_shadow_preview(render_target_view);
    else command_list_->DrawInstanced(3, 1, 0, 0);

     D3D12_RESOURCE_BARRIER to_present = transition_barrier(
       render_targets_[frame_index_].Get(),
       D3D12_RESOURCE_STATE_RENDER_TARGET,
       D3D12_RESOURCE_STATE_PRESENT);
    command_list_->ResourceBarrier(1, &to_present); 
 

    throw_if_failed(command_list_->Close(), "Failed to close command list.");

    ID3D12CommandList* command_lists[] = {command_list_.Get()};
    command_queue_->ExecuteCommandLists(1, command_lists);

    signal_current_frame_resources();
    last_presented_buffer_ = frame_index_;
    throw_if_failed(swap_chain_->Present(1, 0), "Failed to present swap chain.");
    frame_index_ = swap_chain_->GetCurrentBackBufferIndex();
}

void Renderer::draw_volumetrics()
{
    // Same viewport and fullscreen inputs as output. Every pixel writes, including misses.
    auto write = transition_barrier(volumetrics_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    command_list_->ResourceBarrier(1, &write);
    auto volume_rtv = scene_color_target_view();
    volume_rtv.ptr += rtv_descriptor_size_;
    command_list_->OMSetRenderTargets(1, &volume_rtv, FALSE, nullptr);
    command_list_->SetPipelineState(volumetric_pipeline_state_.Get());
    command_list_->DrawInstanced(3, 1, 0, 0);

    const auto back_buffer = current_render_target_view();
    command_list_->OMSetRenderTargets(1, &back_buffer, FALSE, nullptr);
    auto read = transition_barrier(volumetrics_.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    command_list_->ResourceBarrier(1, &read);
}

void Renderer::resize(UINT width, UINT height)
{
    if (width == 0 || height == 0)
    {
        is_minimized_ = true;
        return;
    }

    is_minimized_ = false;

    if (width == current_width_ && height == current_height_)
    {
        return;
    }

    wait_for_gpu();

    for (ComPtr<ID3D12Resource>& render_target : render_targets_)
    {
        render_target.Reset();
    }
    depth_stencil_.Reset();

    throw_if_failed(
        swap_chain_->ResizeBuffers(frame_count, width, height, back_buffer_format, 0),
        "Failed to resize swap-chain buffers.");

    frame_index_ = swap_chain_->GetCurrentBackBufferIndex();
    current_width_ = width;
    current_height_ = height;

    create_render_targets();
    create_depth_stencil();
    create_hdr_targets();
    // Refresh scene color, depth and volumetrics in their existing SRV slots.
    create_scene_target_srvs();
    update_viewport_and_scissor();
}
    
void Renderer::create_render_targets()
{
    D3D12_DESCRIPTOR_HEAP_DESC rtv_heap_desc{};
    rtv_heap_desc.NumDescriptors = frame_count + 2; // Back buffers, scene color, volumetrics.
    rtv_heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtv_heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;

    throw_if_failed(
        device_->CreateDescriptorHeap(&rtv_heap_desc, IID_PPV_ARGS(&rtv_heap_)),
        "Failed to create render-target-view heap.");
    
    rtv_descriptor_size_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    
    D3D12_CPU_DESCRIPTOR_HANDLE rtv_handle = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    for (UINT index = 0; index < frame_count; ++index)
    {
        throw_if_failed(
            swap_chain_->GetBuffer(index, IID_PPV_ARGS(&render_targets_[index])),
            "Failed to get swap-chain back buffer.");

        device_->CreateRenderTargetView(render_targets_[index].Get(), nullptr, rtv_handle);
        rtv_handle.ptr += rtv_descriptor_size_;
    }
}

void Renderer::create_depth_stencil()
{
    D3D12_DESCRIPTOR_HEAP_DESC dsv_heap_desc{};
    dsv_heap_desc.NumDescriptors = 1;
    dsv_heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    dsv_heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;

    throw_if_failed(
        device_->CreateDescriptorHeap(&dsv_heap_desc, IID_PPV_ARGS(&dsv_heap_)),
        "Failed to create depth-stencil-view heap.");

    D3D12_HEAP_PROPERTIES heap_properties{};
    heap_properties.Type = D3D12_HEAP_TYPE_DEFAULT;
    heap_properties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    heap_properties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    heap_properties.CreationNodeMask = 1;
    heap_properties.VisibleNodeMask = 1;

    D3D12_RESOURCE_DESC depth_desc{};
    depth_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    depth_desc.Alignment = 0;
    depth_desc.Width = current_width_;
    depth_desc.Height = current_height_;
    depth_desc.DepthOrArraySize = 1;
    depth_desc.MipLevels = 1;
    depth_desc.Format = DXGI_FORMAT_R32_TYPELESS;
    depth_desc.SampleDesc.Count = 1;
    depth_desc.SampleDesc.Quality = 0;
    depth_desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    depth_desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

    D3D12_CLEAR_VALUE optimized_clear{};
    optimized_clear.Format = depth_buffer_format;
    optimized_clear.DepthStencil.Depth = 1.0f;
    optimized_clear.DepthStencil.Stencil = 0;

    throw_if_failed(
        device_->CreateCommittedResource(
            &heap_properties,
            D3D12_HEAP_FLAG_NONE,
            &depth_desc,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            &optimized_clear,
            IID_PPV_ARGS(&depth_stencil_)),
        "Failed to create depth-stencil buffer.");

    D3D12_DEPTH_STENCIL_VIEW_DESC dsv_desc{};
    dsv_desc.Format = depth_buffer_format;
    dsv_desc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    dsv_desc.Flags = D3D12_DSV_FLAG_NONE;

    device_->CreateDepthStencilView(depth_stencil_.Get(), &dsv_desc, current_depth_stencil_view());
}
 
void Renderer::create_hdr_targets()
{
    D3D12_HEAP_PROPERTIES heap_properties{};
    heap_properties.Type = D3D12_HEAP_TYPE_DEFAULT;
    heap_properties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    heap_properties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    heap_properties.CreationNodeMask = 1;
    heap_properties.VisibleNodeMask = 1;

    D3D12_RESOURCE_DESC color_desc {};
    color_desc .Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    color_desc .Alignment = 0;
    color_desc .Width = current_width_;
    color_desc .Height = current_height_;
    color_desc .DepthOrArraySize = 1;
    color_desc .MipLevels = 1;
    color_desc .Format = scene_color_format;
    color_desc .SampleDesc.Count = 1;
    color_desc .SampleDesc.Quality = 0;
    color_desc .Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    color_desc .Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

    D3D12_CLEAR_VALUE optimized_clear{};
    optimized_clear.Format = scene_color_format;
    std::copy_n(clear_color_, 4, optimized_clear.Color);
   

    throw_if_failed(
        device_->CreateCommittedResource(
            &heap_properties,
            D3D12_HEAP_FLAG_NONE,
            &color_desc ,
            // Each frame transitions this texture from shader-read to render-target.
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            &optimized_clear,
            IID_PPV_ARGS(&scene_color_)),
        "Failed to create scene color target");
    
    
    auto rtv_handle = scene_color_target_view();
    device_->CreateRenderTargetView(scene_color_.Get(), nullptr, rtv_handle);

    throw_if_failed(device_->CreateCommittedResource(&heap_properties, D3D12_HEAP_FLAG_NONE,
        &color_desc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr, IID_PPV_ARGS(&volumetrics_)),
        "Failed to create volumetric integration target.");
    rtv_handle.ptr += rtv_descriptor_size_;
    device_->CreateRenderTargetView(volumetrics_.Get(), nullptr, rtv_handle);

} 

void Renderer::create_command_recording_objects()
{
    for (UINT index = 0; index < frame_count; ++index)
    {
        throw_if_failed(
            device_->CreateCommandAllocator(
                D3D12_COMMAND_LIST_TYPE_DIRECT,
                IID_PPV_ARGS(&frame_resources_[index].command_allocator)),
            "Failed to create command allocator.");
    }

    throw_if_failed(
        device_->CreateCommandList(
            0,
            D3D12_COMMAND_LIST_TYPE_DIRECT,
            current_frame_resources().command_allocator.Get(),
            nullptr,
            IID_PPV_ARGS(&command_list_)),
        "Failed to create command list.");

    throw_if_failed(command_list_->Close(), "Failed to close initial command list.");
}

void Renderer::update_viewport_and_scissor()
{
    viewport_.TopLeftX = 0.0f;
    viewport_.TopLeftY = 0.0f;
    viewport_.Width = static_cast<float>(current_width_);
    viewport_.Height = static_cast<float>(current_height_);
    viewport_.MinDepth = 0.0f;
    viewport_.MaxDepth = 1.0f;

    scissor_rect_.left = 0;
    scissor_rect_.top = 0;
    scissor_rect_.right = static_cast<LONG>(current_width_);
    scissor_rect_.bottom = static_cast<LONG>(current_height_);
}

void Renderer::create_fence()
{
    throw_if_failed(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_)), "Failed to create fence.");
    next_fence_value_ = 1;

    fence_event_ = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (fence_event_ == nullptr)
    {
        throw std::runtime_error("Failed to create fence event.");
    }
}

void Renderer::wait_for_gpu()
{
    const std::uint64_t value_to_wait_for = next_fence_value_;
    throw_if_failed(command_queue_->Signal(fence_.Get(), value_to_wait_for), "Failed to signal fence.");
    ++next_fence_value_;

    wait_for_fence_value(value_to_wait_for);
}

void Renderer::signal_current_frame_resources()
{
    FrameResources& frame_resources = current_frame_resources();
    frame_resources.fence_value = next_fence_value_;
    throw_if_failed(command_queue_->Signal(fence_.Get(), frame_resources.fence_value), "Failed to signal frame fence.");
    ++next_fence_value_;
}

void Renderer::wait_for_current_frame_resources()
{
    const std::uint64_t value_to_wait_for = current_frame_resources().fence_value;
    if (value_to_wait_for != 0)
    {
        wait_for_fence_value(value_to_wait_for);
    }
}

void Renderer::wait_for_fence_value(std::uint64_t value_to_wait_for)
{
    if (fence_->GetCompletedValue() < value_to_wait_for)
    {
        throw_if_failed(
            fence_->SetEventOnCompletion(value_to_wait_for, fence_event_),
            "Failed to set fence completion event.");
        WaitForSingleObject(fence_event_, INFINITE);
    }
}

D3D12_CPU_DESCRIPTOR_HANDLE Renderer::current_render_target_view() const
{
    D3D12_CPU_DESCRIPTOR_HANDLE handle = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    handle.ptr += static_cast<SIZE_T>(frame_index_) * rtv_descriptor_size_;
    return handle;
}
    


D3D12_CPU_DESCRIPTOR_HANDLE Renderer::current_depth_stencil_view() const
{
    return dsv_heap_->GetCPUDescriptorHandleForHeapStart();
}
    
 
D3D12_CPU_DESCRIPTOR_HANDLE Renderer::scene_color_target_view() const
{
    D3D12_CPU_DESCRIPTOR_HANDLE handle = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
     handle.ptr += static_cast<SIZE_T>(frame_count ) * rtv_descriptor_size_;
    return handle;
} 

FrameResources& Renderer::current_frame_resources()
{
    return frame_resources_[frame_index_];
}

const FrameResources& Renderer::current_frame_resources() const
{
    return frame_resources_[frame_index_];
}
}
