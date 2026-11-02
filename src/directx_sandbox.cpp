#define WIN32_LEAN_AND_MEAN

#include <windows.h>

#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace
{
constexpr UINT frame_count = 2;
constexpr UINT draw_count = 2;
constexpr UINT checker_texture_width = 64;
constexpr UINT checker_texture_height = 64;
constexpr UINT window_width = 960;
constexpr UINT window_height = 540;
constexpr DXGI_FORMAT back_buffer_format = DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr DXGI_FORMAT depth_buffer_format = DXGI_FORMAT_D32_FLOAT;
constexpr DXGI_FORMAT checker_texture_format = DXGI_FORMAT_R8G8B8A8_UNORM;

struct Vertex
{
    float position[3];
    float normal[3];
    float uv[2];
    float color[4];
};

static_assert(std::is_standard_layout_v<Vertex>, "Vertex must keep a predictable memory layout.");
static_assert(offsetof(Vertex, position) == 0);
static_assert(offsetof(Vertex, normal) == sizeof(float) * 3);
static_assert(offsetof(Vertex, uv) == sizeof(float) * 6);
static_assert(offsetof(Vertex, color) == sizeof(float) * 8);
static_assert(sizeof(Vertex) == sizeof(float) * 12);

struct DrawConstants
{
    float model[4][4];
    float color_tint[4];
    float uv_scale_offset[4]; // XY: scale, ZW: offset, matching the HLSL float4.
    std::uint32_t use_clamp_sampler;
    std::uint32_t use_linear_filter;
    std::uint32_t sampler_padding[2]; // Complete the matching HLSL 16-byte row.
};

static_assert(std::is_standard_layout_v<DrawConstants>);
static_assert(offsetof(DrawConstants, uv_scale_offset) == 80);
static_assert(offsetof(DrawConstants, use_clamp_sampler) == 96);
static_assert(offsetof(DrawConstants, use_linear_filter) == 100);
static_assert(sizeof(DrawConstants) == 112);

struct FrameShaderConstants
{
    float view_projection[4][4];
    float light_direction[4];
    float ambient_light[4];
    float direct_light[4];
};

struct ObjectConstants
{
    float position[3];
    float rotation_y_radians;
};

struct CameraConstants
{
    float position[3];
    float yaw_radians;
};

struct FrameConstants
{
    CameraConstants camera;
    float projection_scale;
    float depth_bias;
    float depth_scale;
};

struct Mat4
{
    float m[4][4];
};

struct MeshGeometry
{
    ComPtr<ID3D12Resource> vertex_buffer;
    ComPtr<ID3D12Resource> index_buffer;
    D3D12_VERTEX_BUFFER_VIEW vertex_buffer_view{};
    D3D12_INDEX_BUFFER_VIEW index_buffer_view{};
    UINT index_count = 0;
};

struct DrawItem
{
    const MeshGeometry* mesh = nullptr;
    UINT draw_constant_index = 0;
};

struct FrameResources
{
    ComPtr<ID3D12CommandAllocator> command_allocator;
    ComPtr<ID3D12Resource> frame_constant_buffer;
    ComPtr<ID3D12Resource> draw_constant_buffer;
    std::uint8_t* frame_constants = nullptr;
    std::uint8_t* draw_constants = nullptr;
    std::uint64_t fence_value = 0;
};

constexpr UINT align_to_constant_buffer_size(UINT byte_count)
{
    return (byte_count + 255U) & ~255U;
}

constexpr UINT draw_constant_stride = align_to_constant_buffer_size(sizeof(DrawConstants));
constexpr UINT frame_constant_stride = align_to_constant_buffer_size(sizeof(FrameShaderConstants));

void throw_if_failed(HRESULT result, const char* message)
{
    if (FAILED(result))
    {
        throw std::runtime_error(message);
    }
}

D3D12_RESOURCE_BARRIER transition_barrier(
    ID3D12Resource* resource,
    D3D12_RESOURCE_STATES before,
    D3D12_RESOURCE_STATES after)
{
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    return barrier;
}

bool is_key_down(int virtual_key)
{
    return (GetAsyncKeyState(virtual_key) & 0x8000) != 0;
}

Mat4 multiply(Mat4 a, Mat4 b)
{
    Mat4 result{};

    for (int row = 0; row < 4; ++row)
    {
        for (int column = 0; column < 4; ++column)
        {
            for (int k = 0; k < 4; ++k)
            {
                result.m[row][column] += a.m[row][k] * b.m[k][column];
            }
        }
    }

    return result;
}

Mat4 make_model_matrix(const ObjectConstants& object)
{
    const float s = std::sin(object.rotation_y_radians);
    const float c = std::cos(object.rotation_y_radians);
    const float tx = object.position[0];
    const float ty = object.position[1];
    const float tz = object.position[2];

    return Mat4{{
        {c, 0.0f, s, tx},
        {0.0f, 1.0f, 0.0f, ty},
        {-s, 0.0f, c, tz},
        {0.0f, 0.0f, 0.0f, 1.0f},
    }};
}

Mat4 make_projection_matrix(const FrameConstants& frame)
{
    return Mat4{{
        {frame.projection_scale, 0.0f, 0.0f, 0.0f},
        {0.0f, frame.projection_scale, 0.0f, 0.0f},
        {0.0f, 0.0f, frame.depth_bias, frame.depth_scale},
        {0.0f, 0.0f, 1.0f, 0.0f},
    }};
}

Mat4 make_view_matrix(const CameraConstants& camera)
{
    const float s = std::sin(-camera.yaw_radians);
    const float c = std::cos(-camera.yaw_radians);
    const float tx = -camera.position[0];
    const float ty = -camera.position[1];
    const float tz = -camera.position[2];

    return Mat4{{
        {c, 0.0f, s, (c * tx) + (s * tz)},
        {0.0f, 1.0f, 0.0f, ty},
        {-s, 0.0f, c, (-s * tx) + (c * tz)},
        {0.0f, 0.0f, 0.0f, 1.0f},
    }};
}

ComPtr<ID3DBlob> compile_shader(const char* source, const char* entry_point, const char* target)
{
    UINT compile_flags = 0;

#if defined(_DEBUG)
    compile_flags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

    ComPtr<ID3DBlob> shader;
    ComPtr<ID3DBlob> errors;
    const HRESULT result = D3DCompile(
        source,
        std::strlen(source),
        nullptr,
        nullptr,
        nullptr,
        entry_point,
        target,
        compile_flags,
        0,
        &shader,
        &errors);

    if (FAILED(result))
    {
        std::string message = "Failed to compile shader.";
        if (errors)
        {
            message += "\n";
            message += static_cast<const char*>(errors->GetBufferPointer());
        }

        throw std::runtime_error(message);
    }

    return shader;
}

D3D12_BLEND_DESC default_blend_state()
{
    D3D12_BLEND_DESC blend{};
    blend.AlphaToCoverageEnable = FALSE;
    blend.IndependentBlendEnable = FALSE;

    D3D12_RENDER_TARGET_BLEND_DESC target{};
    target.BlendEnable = FALSE;
    target.LogicOpEnable = FALSE;
    target.SrcBlend = D3D12_BLEND_ONE;
    target.DestBlend = D3D12_BLEND_ZERO;
    target.BlendOp = D3D12_BLEND_OP_ADD;
    target.SrcBlendAlpha = D3D12_BLEND_ONE;
    target.DestBlendAlpha = D3D12_BLEND_ZERO;
    target.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    target.LogicOp = D3D12_LOGIC_OP_NOOP;
    target.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    for (D3D12_RENDER_TARGET_BLEND_DESC& render_target : blend.RenderTarget)
    {
        render_target = target;
    }

    return blend;
}

D3D12_RASTERIZER_DESC rasterizer_state(D3D12_CULL_MODE cull_mode)
{
    D3D12_RASTERIZER_DESC rasterizer{};
    rasterizer.FillMode = D3D12_FILL_MODE_SOLID;
    rasterizer.CullMode = cull_mode;
    rasterizer.FrontCounterClockwise = FALSE;
    rasterizer.DepthBias = D3D12_DEFAULT_DEPTH_BIAS;
    rasterizer.DepthBiasClamp = D3D12_DEFAULT_DEPTH_BIAS_CLAMP;
    rasterizer.SlopeScaledDepthBias = D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS;
    rasterizer.DepthClipEnable = TRUE;
    rasterizer.MultisampleEnable = FALSE;
    rasterizer.AntialiasedLineEnable = FALSE;
    rasterizer.ForcedSampleCount = 0;
    rasterizer.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF;
    return rasterizer;
}

D3D12_DEPTH_STENCIL_DESC disabled_depth_stencil_state()
{
    D3D12_DEPTH_STENCIL_DESC depth_stencil{};
    depth_stencil.DepthEnable = FALSE;
    depth_stencil.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    depth_stencil.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    depth_stencil.StencilEnable = FALSE;
    depth_stencil.StencilReadMask = D3D12_DEFAULT_STENCIL_READ_MASK;
    depth_stencil.StencilWriteMask = D3D12_DEFAULT_STENCIL_WRITE_MASK;
    return depth_stencil;
}

D3D12_DEPTH_STENCIL_DESC enabled_depth_stencil_state()
{
    D3D12_DEPTH_STENCIL_DESC depth_stencil{};
    depth_stencil.DepthEnable = TRUE;
    depth_stencil.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    depth_stencil.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    depth_stencil.StencilEnable = FALSE;
    depth_stencil.StencilReadMask = D3D12_DEFAULT_STENCIL_READ_MASK;
    depth_stencil.StencilWriteMask = D3D12_DEFAULT_STENCIL_WRITE_MASK;
    return depth_stencil;
}

constexpr std::array<D3D12_INPUT_ELEMENT_DESC, 4> vertex_input_layout()
{
    return {{
        {
            "POSITION",
            0,
            DXGI_FORMAT_R32G32B32_FLOAT,
            0,
            offsetof(Vertex, position),
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
            0,
        },
        {
            "NORMAL",
            0,
            DXGI_FORMAT_R32G32B32_FLOAT,
            0,
            offsetof(Vertex, normal),
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
            0,
        },
        {
            "TEXCOORD",
            0,
            DXGI_FORMAT_R32G32_FLOAT,
            0,
            offsetof(Vertex, uv),
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
            0,
        },
        {
            "COLOR",
            0,
            DXGI_FORMAT_R32G32B32A32_FLOAT,
            0,
            offsetof(Vertex, color),
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
            0,
        },
    }};
}

class DirectXTriangleDemo
{
public:
    DirectXTriangleDemo() = default;
    DirectXTriangleDemo(const DirectXTriangleDemo&) = delete;
    DirectXTriangleDemo& operator=(const DirectXTriangleDemo&) = delete;

    ~DirectXTriangleDemo()
    {
        if (fence_event_ != nullptr)
        {
            wait_for_gpu();
            CloseHandle(fence_event_);
        }
    }

    void initialize(HWND window)
    {
        read_initial_window_size(window);
        const ComPtr<IDXGIFactory4> factory = create_dxgi_factory_with_optional_debug_layer();
        create_d3d12_device();
        create_direct_command_queue();
        create_swap_chain_for_window(factory.Get(), window);
        frame_index_ = swap_chain_->GetCurrentBackBufferIndex();

        create_window_size_dependent_resources();
        create_command_recording_objects();
        create_textured_lit_mesh_pipeline();
        create_gpu_synchronization_objects();
        create_scene_mesh_resources();
        create_scene_draw_items();
        create_scene_texture_resources();
        create_scene_constant_buffers();
    }

private:
    void read_initial_window_size(HWND window)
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

    ComPtr<IDXGIFactory4> create_dxgi_factory_with_optional_debug_layer()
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

    void create_d3d12_device()
    {
        throw_if_failed(
            D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device_)),
            "Failed to create DirectX 12 device.");
    }

    void create_direct_command_queue()
    {
        D3D12_COMMAND_QUEUE_DESC queue_desc{};
        queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        queue_desc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;

        throw_if_failed(
            device_->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&command_queue_)),
            "Failed to create command queue.");
    }

    void create_swap_chain_for_window(IDXGIFactory4* factory, HWND window)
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

    void create_window_size_dependent_resources()
    {
        create_render_targets();
        create_depth_stencil();
        update_viewport_and_scissor();
    }

    void create_scene_mesh_resources()
    {
        create_cube_mesh();
        create_pyramid_mesh();
    }

    void create_scene_draw_items()
    {
        draw_items_[0] = DrawItem{&cube_mesh_, 0};
        draw_items_[1] = DrawItem{&pyramid_mesh_, 1};
    }

    void create_scene_texture_resources()
    {
        create_checker_texture();
    }

    void create_scene_constant_buffers()
    {
        create_frame_constant_buffers();
        create_draw_constant_buffers();
    }

    void create_gpu_synchronization_objects()
    {
        create_fence();
    }

public:
    void render()
    {
        if (is_minimized_)
        {
            return;
        }

        wait_for_current_frame_resources();

        throw_if_failed(
            current_frame_resources().command_allocator->Reset(),
            "Failed to reset command allocator.");

        throw_if_failed(
            command_list_->Reset(current_frame_resources().command_allocator.Get(), nullptr),
            "Failed to reset command list.");

        D3D12_RESOURCE_BARRIER to_render_target = transition_barrier(
            render_targets_[frame_index_].Get(),
            D3D12_RESOURCE_STATE_PRESENT,
            D3D12_RESOURCE_STATE_RENDER_TARGET);
        command_list_->ResourceBarrier(1, &to_render_target);

        D3D12_CPU_DESCRIPTOR_HANDLE render_target_view = current_render_target_view();
        D3D12_CPU_DESCRIPTOR_HANDLE depth_stencil_view = current_depth_stencil_view();
        command_list_->OMSetRenderTargets(1, &render_target_view, FALSE, &depth_stencil_view);

        constexpr float clear_color[] = {0.0f, 0.25f, 0.85f, 1.0f};
        command_list_->ClearRenderTargetView(render_target_view, clear_color, 0, nullptr);
        command_list_->ClearDepthStencilView(depth_stencil_view, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

        update_draw_constants();
        command_list_->SetGraphicsRootSignature(root_signature_.Get());
        ID3D12DescriptorHeap* shader_visible_heaps[] = {srv_heap_.Get()};
        command_list_->SetDescriptorHeaps(1, shader_visible_heaps);
        command_list_->SetGraphicsRootDescriptorTable(2, srv_heap_->GetGPUDescriptorHandleForHeapStart());
        command_list_->SetPipelineState(current_pipeline_state());
        command_list_->RSSetViewports(1, &viewport_);
        command_list_->RSSetScissorRects(1, &scissor_rect_);
        command_list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        command_list_->SetGraphicsRootConstantBufferView(
            1,
            current_frame_resources().frame_constant_buffer->GetGPUVirtualAddress());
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
            command_list_->DrawIndexedInstanced(mesh.index_count, 1, 0, 0, 0);
        }

        D3D12_RESOURCE_BARRIER to_present = transition_barrier(
            render_targets_[frame_index_].Get(),
            D3D12_RESOURCE_STATE_RENDER_TARGET,
            D3D12_RESOURCE_STATE_PRESENT);
        command_list_->ResourceBarrier(1, &to_present);

        throw_if_failed(command_list_->Close(), "Failed to close command list.");

        ID3D12CommandList* command_lists[] = {command_list_.Get()};
        command_queue_->ExecuteCommandLists(1, command_lists);

        signal_current_frame_resources();
        throw_if_failed(swap_chain_->Present(1, 0), "Failed to present swap chain.");
        frame_index_ = swap_chain_->GetCurrentBackBufferIndex();
    }

    void resize(UINT width, UINT height)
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
        update_viewport_and_scissor();
    }

private:
    void create_render_targets()
    {
        D3D12_DESCRIPTOR_HEAP_DESC rtv_heap_desc{};
        rtv_heap_desc.NumDescriptors = frame_count;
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

    void create_depth_stencil()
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
        depth_desc.Format = depth_buffer_format;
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
                D3D12_RESOURCE_STATE_DEPTH_WRITE,
                &optimized_clear,
                IID_PPV_ARGS(&depth_stencil_)),
            "Failed to create depth-stencil buffer.");

        D3D12_DEPTH_STENCIL_VIEW_DESC dsv_desc{};
        dsv_desc.Format = depth_buffer_format;
        dsv_desc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        dsv_desc.Flags = D3D12_DSV_FLAG_NONE;

        device_->CreateDepthStencilView(depth_stencil_.Get(), &dsv_desc, current_depth_stencil_view());
    }

    void create_command_recording_objects()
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

    void create_textured_lit_mesh_pipeline()
    {
        constexpr const char* shader_source = R"(
struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
    float4 color : COLOR;
};

struct PixelInput
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
};

Texture2D checker_texture : register(t0);
SamplerState wrap_sampler : register(s0);
SamplerState clamp_sampler : register(s1);
SamplerState linear_wrap_sampler : register(s2);
SamplerState linear_clamp_sampler : register(s3);

cbuffer DrawConstants : register(b0)
{
    float4 model_row0;
    float4 model_row1;
    float4 model_row2;
    float4 model_row3;
    float4 color_tint;
    float4 uv_scale_offset;
    uint use_clamp_sampler;
    uint use_linear_filter;
    uint2 sampler_padding;
};

cbuffer FrameConstants : register(b1)
{
    float4 view_projection_row0;
    float4 view_projection_row1;
    float4 view_projection_row2;
    float4 view_projection_row3;
    float4 light_direction_world;
    float4 ambient_light;
    float4 direct_light;
};

PixelInput vertex_main(VertexInput input)
{
    const float4 local_position = float4(input.position, 1.0);
    const float4 world_position = float4(
        dot(model_row0, local_position),
        dot(model_row1, local_position),
        dot(model_row2, local_position),
        dot(model_row3, local_position));

    PixelInput output;
    output.position = float4(
        dot(view_projection_row0, world_position),
        dot(view_projection_row1, world_position),
        dot(view_projection_row2, world_position),
        dot(view_projection_row3, world_position));
    output.color = input.color;
    output.normal = float3(
        dot(model_row0.xyz, input.normal),
        dot(model_row1.xyz, input.normal),
        dot(model_row2.xyz, input.normal));
    output.uv = input.uv * uv_scale_offset.xy + uv_scale_offset.zw;
    return output;
}

float4 pixel_main(PixelInput input) : SV_TARGET
{
    const float3 normal = normalize(input.normal);
    const float3 light_direction = normalize(light_direction_world.xyz);

    const float diffuse = saturate(dot(normal, light_direction));
    const float3 lighting = ambient_light.rgb + (direct_light.rgb * diffuse);
    float4 sampled_color;
    if (use_linear_filter != 0)
    {
        if (use_clamp_sampler != 0)
        {
            sampled_color = checker_texture.Sample(linear_clamp_sampler, input.uv);
        }
        else
        {
            sampled_color = checker_texture.Sample(linear_wrap_sampler, input.uv);
        }
    }
    else if (use_clamp_sampler != 0)
    {
        sampled_color = checker_texture.Sample(clamp_sampler, input.uv);
    }
    else
    {
        sampled_color = checker_texture.Sample(wrap_sampler, input.uv);
    }

    return float4(input.color.rgb * sampled_color.rgb * color_tint.rgb * lighting, input.color.a * sampled_color.a * color_tint.a);
}
)";

        const ComPtr<ID3DBlob> vertex_shader = compile_shader(shader_source, "vertex_main", "vs_5_0");
        const ComPtr<ID3DBlob> pixel_shader = compile_shader(shader_source, "pixel_main", "ps_5_0");

        D3D12_DESCRIPTOR_RANGE srv_range{};
        srv_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        srv_range.NumDescriptors = 1;
        srv_range.BaseShaderRegister = 0;
        srv_range.RegisterSpace = 0;
        srv_range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

        D3D12_ROOT_PARAMETER root_parameters[3]{};
        root_parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        root_parameters[0].Descriptor.ShaderRegister = 0;
        root_parameters[0].Descriptor.RegisterSpace = 0;
        root_parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        root_parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        root_parameters[1].Descriptor.ShaderRegister = 1;
        root_parameters[1].Descriptor.RegisterSpace = 0;
        root_parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        root_parameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        root_parameters[2].DescriptorTable.NumDescriptorRanges = 1;
        root_parameters[2].DescriptorTable.pDescriptorRanges = &srv_range;
        root_parameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_STATIC_SAMPLER_DESC sampler_desc{};
        sampler_desc.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
        sampler_desc.AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        sampler_desc.AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        sampler_desc.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        sampler_desc.MipLODBias = 0.0f;
        sampler_desc.MaxAnisotropy = 1;
        sampler_desc.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        sampler_desc.BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_BLACK;
        sampler_desc.MinLOD = 0.0f;
        sampler_desc.MaxLOD = D3D12_FLOAT32_MAX;
        sampler_desc.ShaderRegister = 0;
        sampler_desc.RegisterSpace = 0;
        sampler_desc.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        // Create each address/filter combination once. Per-draw flags select
        // the sampler without modifying any static sampler after creation.
        D3D12_STATIC_SAMPLER_DESC samplers[] = {sampler_desc, sampler_desc, sampler_desc, sampler_desc};
        samplers[1].ShaderRegister = 1;
        samplers[1].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        samplers[1].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        samplers[1].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        samplers[2].ShaderRegister = 2;
        samplers[2].Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        samplers[3] = samplers[1];
        samplers[3].ShaderRegister = 3;
        samplers[3].Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;

        D3D12_ROOT_SIGNATURE_DESC root_signature_desc{};
        root_signature_desc.NumParameters = static_cast<UINT>(sizeof(root_parameters) / sizeof(root_parameters[0]));
        root_signature_desc.pParameters = root_parameters;
        root_signature_desc.NumStaticSamplers = static_cast<UINT>(sizeof(samplers) / sizeof(samplers[0]));
        root_signature_desc.pStaticSamplers = samplers;
        root_signature_desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

        ComPtr<ID3DBlob> serialized_root_signature;
        ComPtr<ID3DBlob> root_signature_errors;
        const HRESULT serialize_result = D3D12SerializeRootSignature(
            &root_signature_desc,
            D3D_ROOT_SIGNATURE_VERSION_1,
            &serialized_root_signature,
            &root_signature_errors);

        if (FAILED(serialize_result))
        {
            std::string message = "Failed to serialize root signature.";
            if (root_signature_errors)
            {
                message += "\n";
                message += static_cast<const char*>(root_signature_errors->GetBufferPointer());
            }

            throw std::runtime_error(message);
        }

        throw_if_failed(
            device_->CreateRootSignature(
                0,
                serialized_root_signature->GetBufferPointer(),
                serialized_root_signature->GetBufferSize(),
                IID_PPV_ARGS(&root_signature_)),
            "Failed to create root signature.");

        constexpr std::array<D3D12_INPUT_ELEMENT_DESC, 4> input_elements = vertex_input_layout();

        D3D12_GRAPHICS_PIPELINE_STATE_DESC pipeline_desc{};
        pipeline_desc.pRootSignature = root_signature_.Get();
        pipeline_desc.VS = D3D12_SHADER_BYTECODE{vertex_shader->GetBufferPointer(), vertex_shader->GetBufferSize()};
        pipeline_desc.PS = D3D12_SHADER_BYTECODE{pixel_shader->GetBufferPointer(), pixel_shader->GetBufferSize()};
        pipeline_desc.BlendState = default_blend_state();
        pipeline_desc.SampleMask = UINT_MAX;
        pipeline_desc.RasterizerState = rasterizer_state(D3D12_CULL_MODE_BACK);
        pipeline_desc.DepthStencilState = enabled_depth_stencil_state();
        pipeline_desc.InputLayout = D3D12_INPUT_LAYOUT_DESC{
            input_elements.data(),
            static_cast<UINT>(input_elements.size()),
        };
        pipeline_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pipeline_desc.NumRenderTargets = 1;
        pipeline_desc.RTVFormats[0] = back_buffer_format;
        pipeline_desc.DSVFormat = depth_buffer_format;
        pipeline_desc.SampleDesc.Count = 1;

        throw_if_failed(
            device_->CreateGraphicsPipelineState(&pipeline_desc, IID_PPV_ARGS(&back_cull_pipeline_state_)),
            "Failed to create back-cull graphics pipeline state.");

        pipeline_desc.RasterizerState = rasterizer_state(D3D12_CULL_MODE_NONE);
        throw_if_failed(
            device_->CreateGraphicsPipelineState(&pipeline_desc, IID_PPV_ARGS(&no_cull_pipeline_state_)),
            "Failed to create no-cull graphics pipeline state.");
    }

    void update_viewport_and_scissor()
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

    void create_cube_mesh()
    {
        constexpr Vertex vertices[]{
            {{-0.55f, -0.55f, -0.55f}, {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f}, {1.0f, 0.25f, 0.15f, 1.0f}},
            {{0.55f, -0.55f, -0.55f}, {0.0f, 0.0f, -1.0f}, {1.0f, 0.0f}, {0.15f, 0.95f, 1.0f, 1.0f}},
            {{0.55f, 0.55f, -0.55f}, {0.0f, 0.0f, -1.0f}, {1.0f, 1.0f}, {1.0f, 0.95f, 0.15f, 1.0f}},
            {{-0.55f, 0.55f, -0.55f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f}, {0.25f, 1.0f, 0.35f, 1.0f}},

            {{-0.55f, -0.55f, 0.55f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 0.35f, 0.95f, 1.0f}},
            {{0.55f, -0.55f, 0.55f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}, {0.35f, 0.70f, 1.0f, 1.0f}},
            {{0.55f, 0.55f, 0.55f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 0.80f, 0.35f, 1.0f}},
            {{-0.55f, 0.55f, 0.55f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}, {0.75f, 1.0f, 0.55f, 1.0f}},

            {{-0.55f, -0.55f, -0.55f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.25f, 0.15f, 1.0f}},
            {{-0.55f, -0.55f, 0.55f}, {-1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 0.35f, 0.95f, 1.0f}},
            {{-0.55f, 0.55f, 0.55f}, {-1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}, {0.75f, 1.0f, 0.55f, 1.0f}},
            {{-0.55f, 0.55f, -0.55f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}, {0.25f, 1.0f, 0.35f, 1.0f}},

            {{0.55f, -0.55f, -0.55f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}, {0.15f, 0.95f, 1.0f, 1.0f}},
            {{0.55f, -0.55f, 0.55f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}, {0.35f, 0.70f, 1.0f, 1.0f}},
            {{0.55f, 0.55f, 0.55f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}, {1.0f, 0.80f, 0.35f, 1.0f}},
            {{0.55f, 0.55f, -0.55f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 0.95f, 0.15f, 1.0f}},

            {{-0.55f, 0.55f, -0.55f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}, {0.25f, 1.0f, 0.35f, 1.0f}},
            {{-0.55f, 0.55f, 0.55f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}, {0.75f, 1.0f, 0.55f, 1.0f}},
            {{0.55f, 0.55f, 0.55f}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}, {1.0f, 0.80f, 0.35f, 1.0f}},
            {{0.55f, 0.55f, -0.55f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 0.95f, 0.15f, 1.0f}},

            {{-0.55f, -0.55f, -0.55f}, {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.25f, 0.15f, 1.0f}},
            {{-0.55f, -0.55f, 0.55f}, {0.0f, -1.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 0.35f, 0.95f, 1.0f}},
            {{0.55f, -0.55f, 0.55f}, {0.0f, -1.0f, 0.0f}, {1.0f, 1.0f}, {0.35f, 0.70f, 1.0f, 1.0f}},
            {{0.55f, -0.55f, -0.55f}, {0.0f, -1.0f, 0.0f}, {0.0f, 1.0f}, {0.15f, 0.95f, 1.0f, 1.0f}},
        };

        constexpr std::uint16_t indices[]{
            0, 2, 1,
            0, 3, 2,
            4, 5, 6,
            4, 6, 7,
            8, 9, 10,
            8, 10, 11,
            12, 15, 14,
            12, 14, 13,
            16, 17, 18,
            16, 18, 19,
            20, 23, 22,
            20, 22, 21,
        };

        cube_mesh_ = upload_mesh_geometry(vertices, std::size(vertices), indices, std::size(indices));
    }

    void create_pyramid_mesh()
    {
        constexpr Vertex vertices[]{
            {{-0.55f, -0.55f, -0.55f}, {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f}, {0.95f, 0.35f, 0.20f, 1.0f}},
            {{0.55f, -0.55f, -0.55f}, {0.0f, -1.0f, 0.0f}, {1.0f, 0.0f}, {0.95f, 0.35f, 0.20f, 1.0f}},
            {{0.55f, -0.55f, 0.55f}, {0.0f, -1.0f, 0.0f}, {1.0f, 1.0f}, {0.95f, 0.35f, 0.20f, 1.0f}},
            {{-0.55f, -0.55f, 0.55f}, {0.0f, -1.0f, 0.0f}, {0.0f, 1.0f}, {0.95f, 0.35f, 0.20f, 1.0f}},

            {{-0.55f, -0.55f, -0.55f}, {0.0f, 0.417f, -0.909f}, {0.0f, 1.0f}, {1.0f, 0.85f, 0.25f, 1.0f}},
            {{0.0f, 0.65f, 0.0f}, {0.0f, 0.417f, -0.909f}, {0.5f, 0.0f}, {1.0f, 0.85f, 0.25f, 1.0f}},
            {{0.55f, -0.55f, -0.55f}, {0.0f, 0.417f, -0.909f}, {1.0f, 1.0f}, {1.0f, 0.85f, 0.25f, 1.0f}},

            {{0.55f, -0.55f, -0.55f}, {0.909f, 0.417f, 0.0f}, {0.0f, 1.0f}, {0.35f, 0.95f, 1.0f, 1.0f}},
            {{0.0f, 0.65f, 0.0f}, {0.909f, 0.417f, 0.0f}, {0.5f, 0.0f}, {0.35f, 0.95f, 1.0f, 1.0f}},
            {{0.55f, -0.55f, 0.55f}, {0.909f, 0.417f, 0.0f}, {1.0f, 1.0f}, {0.35f, 0.95f, 1.0f, 1.0f}},

            {{0.55f, -0.55f, 0.55f}, {0.0f, 0.417f, 0.909f}, {0.0f, 1.0f}, {0.55f, 1.0f, 0.40f, 1.0f}},
            {{0.0f, 0.65f, 0.0f}, {0.0f, 0.417f, 0.909f}, {0.5f, 0.0f}, {0.55f, 1.0f, 0.40f, 1.0f}},
            {{-0.55f, -0.55f, 0.55f}, {0.0f, 0.417f, 0.909f}, {1.0f, 1.0f}, {0.55f, 1.0f, 0.40f, 1.0f}},

            {{-0.55f, -0.55f, 0.55f}, {-0.909f, 0.417f, 0.0f}, {0.0f, 1.0f}, {1.0f, 0.45f, 0.95f, 1.0f}},
            {{0.0f, 0.65f, 0.0f}, {-0.909f, 0.417f, 0.0f}, {0.5f, 0.0f}, {1.0f, 0.45f, 0.95f, 1.0f}},
            {{-0.55f, -0.55f, -0.55f}, {-0.909f, 0.417f, 0.0f}, {1.0f, 1.0f}, {1.0f, 0.45f, 0.95f, 1.0f}},
        };

        constexpr std::uint16_t indices[]{
            0, 1, 2,
            0, 2, 3,
            4, 5, 6,
            7, 8, 9,
            10, 11, 12,
            13, 14, 15,
        };

        pyramid_mesh_ = upload_mesh_geometry(vertices, std::size(vertices), indices, std::size(indices));
    }

    MeshGeometry upload_mesh_geometry(
        const Vertex* vertices,
        std::size_t vertex_count,
        const std::uint16_t* indices,
        std::size_t index_count)
    {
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

    void create_checker_texture()
    {
        const auto pixels = make_checker_pixels(checker_texture_width, checker_texture_height);

        checker_texture_ = upload_texture_2d(
            pixels.data(),
            checker_texture_width,
            checker_texture_height,
            checker_texture_format);

        create_texture_srv(checker_texture_.Get());
    }

    static std::vector<std::uint32_t> make_checker_pixels(UINT width, UINT height)
    {
        std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width) * height);
        for (UINT y = 0; y < height; ++y)
        {
            for (UINT x = 0; x < width; ++x)
            {
                const bool is_light_square = (((x / 8U) + (y / 8U)) % 2U) == 0U;
                pixels[(static_cast<std::size_t>(y) * width) + x] =
                    is_light_square ? 0xFFFFFFFFU : 0xFF303030U;
            }
        }

        return pixels;
    }

    ComPtr<ID3D12Resource> upload_texture_2d(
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

    void create_texture_srv(ID3D12Resource* texture)
    {
        D3D12_DESCRIPTOR_HEAP_DESC srv_heap_desc{};
        srv_heap_desc.NumDescriptors = 1;
        srv_heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        srv_heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

        throw_if_failed(
            device_->CreateDescriptorHeap(&srv_heap_desc, IID_PPV_ARGS(&srv_heap_)),
            "Failed to create shader resource descriptor heap.");

        D3D12_SHADER_RESOURCE_VIEW_DESC srv_desc{};
        srv_desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srv_desc.Format = checker_texture_format;
        srv_desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srv_desc.Texture2D.MostDetailedMip = 0;
        srv_desc.Texture2D.MipLevels = 1;
        srv_desc.Texture2D.PlaneSlice = 0;
        srv_desc.Texture2D.ResourceMinLODClamp = 0.0f;

        device_->CreateShaderResourceView(texture, &srv_desc, srv_heap_->GetCPUDescriptorHandleForHeapStart());
    }

    void create_frame_constant_buffers()
    {
        for (FrameResources& frame_resources : frame_resources_)
        {
            create_frame_constant_buffer(frame_resources);
        }
    }

    void create_frame_constant_buffer(FrameResources& frame_resources)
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
        buffer_desc.Width = frame_constant_stride;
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
                IID_PPV_ARGS(&frame_resources.frame_constant_buffer)),
            "Failed to create frame constant buffer.");

        constexpr D3D12_RANGE read_range{0, 0};
        void* mapped_data = nullptr;
        throw_if_failed(
            frame_resources.frame_constant_buffer->Map(0, &read_range, &mapped_data),
            "Failed to map frame constant buffer.");
        frame_resources.frame_constants = static_cast<std::uint8_t*>(mapped_data);
    }

    void create_draw_constant_buffers()
    {
        for (FrameResources& frame_resources : frame_resources_)
        {
            create_draw_constant_buffer(frame_resources);
        }
    }

    void create_draw_constant_buffer(FrameResources& frame_resources)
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
        buffer_desc.Width = draw_constant_stride * draw_count;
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
                IID_PPV_ARGS(&frame_resources.draw_constant_buffer)),
            "Failed to create draw constant buffer.");

        constexpr D3D12_RANGE read_range{0, 0};
        void* mapped_data = nullptr;
        throw_if_failed(
            frame_resources.draw_constant_buffer->Map(0, &read_range, &mapped_data),
            "Failed to map draw constant buffer.");
        frame_resources.draw_constants = static_cast<std::uint8_t*>(mapped_data);
    }

    void update_draw_constants()
    {
        update_camera_from_input();

        constexpr float pi = 3.1415926535f;
        const float phase = static_cast<float>(frame_number_ % 960U) / 960.0f;
        const float wave = std::sin(phase * 2.0f * pi);
        const float rotation = phase * 2.0f * pi;
        const FrameConstants frame{
            CameraConstants{
                {camera_position_[0], camera_position_[1], camera_position_[2]},
                camera_yaw_radians_,
            },
            1.15f,
            0.25f,
            -0.10f,
        };
        write_frame_constants(frame);

        write_draw_constants(
            0,
            ObjectConstants{
                {-0.55f + (wave * 0.10f), 0.0f, 2.6f},
                rotation,
            },
            {1.0f, 0.55f + (0.20f * (1.0f - wave)), 0.25f, 1.0f},
            {1.0f, 1.0f, 0.0f, 0.0f},
            false,
            false);

        write_draw_constants(
            1,
            ObjectConstants{
                {0.55f - (wave * 0.10f), 0.0f, 3.1f},
                -rotation * 0.75f,
            },
            {0.20f, 0.85f, 1.0f, 1.0f},
            {is_uv_tiling_enabled_ ? 3.0f : 1.0f,
             is_uv_tiling_enabled_ ? 2.0f : 1.0f, 0.0f, 0.0f},
            is_clamp_sampler_enabled_,
            is_linear_filter_enabled_);

        // Experiment: scale {0, 0} with offset {0.25f, 0.25f} makes every
        // fragment sample one texture location; lighting still varies by normal.

        ++frame_number_;
    }

    void update_camera_from_input()
    {
        constexpr float move_step = 0.035f;
        constexpr float mouse_yaw_step = 0.005f;

        if (is_key_down(VK_LBUTTON))
        {
            POINT cursor_position{};
            if (GetCursorPos(&cursor_position))
            {
                if (is_camera_drag_active_)
                {
                    const int mouse_delta_x = cursor_position.x - previous_mouse_x_;
                    camera_yaw_radians_ += static_cast<float>(mouse_delta_x) * mouse_yaw_step;
                }

                previous_mouse_x_ = cursor_position.x;
                is_camera_drag_active_ = true;
            }
        }
        else
        {
            is_camera_drag_active_ = false;
        }

        if (is_key_down('R'))
        {
            camera_position_[0] = 0.0f;
            camera_position_[1] = 0.0f;
            camera_position_[2] = -0.35f;
            camera_yaw_radians_ = 0.0f;
            is_camera_drag_active_ = false;
        }

        const bool is_c_key_down = is_key_down('C');
        if (is_c_key_down && !was_c_key_down_)
        {
            is_back_face_culling_enabled_ = !is_back_face_culling_enabled_;
        }
        was_c_key_down_ = is_c_key_down;

        const bool is_t_key_down = is_key_down('T');
        if (is_t_key_down && !was_t_key_down_)
        {
            is_uv_tiling_enabled_ = !is_uv_tiling_enabled_;
        }
        was_t_key_down_ = is_t_key_down;

        const bool is_m_key_down = is_key_down('M');
        if (is_m_key_down && !was_m_key_down_)
        {
            is_clamp_sampler_enabled_ = !is_clamp_sampler_enabled_;
        }
        was_m_key_down_ = is_m_key_down;

        const bool is_f_key_down = is_key_down('F');
        if (is_f_key_down && !was_f_key_down_)
        {
            is_linear_filter_enabled_ = !is_linear_filter_enabled_;
        }
        was_f_key_down_ = is_f_key_down;

        const float s = std::sin(camera_yaw_radians_);
        const float c = std::cos(camera_yaw_radians_);
        float forward = 0.0f;
        float right = 0.0f;
        float up = 0.0f;

        if (is_key_down('W'))
        {
            forward += 1.0f;
        }
        if (is_key_down('S'))
        {
            forward -= 1.0f;
        }
        if (is_key_down('D'))
        {
            right += 1.0f;
        }
        if (is_key_down('A'))
        {
            right -= 1.0f;
        }
        if (is_key_down('E'))
        {
            up += 1.0f;
        }
        if (is_key_down('Q'))
        {
            up -= 1.0f;
        }

        camera_position_[0] += ((forward * s) + (right * c)) * move_step;
        camera_position_[1] += up * move_step;
        camera_position_[2] += ((forward * c) - (right * s)) * move_step;
    }

    FrameShaderConstants make_frame_shader_constants(const FrameConstants& frame) const
    {
        const Mat4 view = make_view_matrix(frame.camera);
        const Mat4 projection = make_projection_matrix(frame);
        const Mat4 view_projection = multiply(projection, view);

        FrameShaderConstants constants{};
        std::memcpy(constants.view_projection, view_projection.m, sizeof(constants.view_projection));
        constants.light_direction[0] = 0.421f;
        constants.light_direction[1] = 0.737f;
        constants.light_direction[2] = -0.527f;
        constants.light_direction[3] = 0.0f;
        constants.ambient_light[0] = 0.18f;
        constants.ambient_light[1] = 0.20f;
        constants.ambient_light[2] = 0.24f;
        constants.ambient_light[3] = 0.0f;
        constants.direct_light[0] = 0.72f;
        constants.direct_light[1] = 0.68f;
        constants.direct_light[2] = 0.58f;
        constants.direct_light[3] = 0.0f;
        return constants;
    }

    DrawConstants make_draw_constants(
        const ObjectConstants& object,
        const float (&color_tint)[4],
        const float (&uv_scale_offset)[4],
        bool use_clamp_sampler,
        bool use_linear_filter) const
    {
        const Mat4 model = make_model_matrix(object);

        DrawConstants constants{};
        std::memcpy(constants.model, model.m, sizeof(constants.model));
        std::memcpy(constants.color_tint, color_tint, sizeof(constants.color_tint));
        std::memcpy(constants.uv_scale_offset, uv_scale_offset, sizeof(constants.uv_scale_offset));
        constants.use_clamp_sampler = use_clamp_sampler ? 1U : 0U;
        constants.use_linear_filter = use_linear_filter ? 1U : 0U;
        return constants;
    }

    void write_frame_constants(const FrameConstants& frame)
    {
        const FrameShaderConstants constants = make_frame_shader_constants(frame);
        std::memcpy(current_frame_resources().frame_constants, &constants, sizeof(constants));
    }

    void write_draw_constants(
        UINT draw_index,
        const ObjectConstants& object,
        const float (&color_tint)[4],
        const float (&uv_scale_offset)[4],
        bool use_clamp_sampler,
        bool use_linear_filter)
    {
        const DrawConstants constants = make_draw_constants(
            object, color_tint, uv_scale_offset, use_clamp_sampler, use_linear_filter);
        std::memcpy(
            current_frame_resources().draw_constants + (static_cast<std::size_t>(draw_index) * draw_constant_stride),
            &constants,
            sizeof(constants));
    }

    ID3D12PipelineState* current_pipeline_state() const
    {
        return is_back_face_culling_enabled_ ? back_cull_pipeline_state_.Get() : no_cull_pipeline_state_.Get();
    }

    void create_fence()
    {
        throw_if_failed(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_)), "Failed to create fence.");
        next_fence_value_ = 1;

        fence_event_ = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        if (fence_event_ == nullptr)
        {
            throw std::runtime_error("Failed to create fence event.");
        }
    }

    void wait_for_gpu()
    {
        const std::uint64_t value_to_wait_for = next_fence_value_;
        throw_if_failed(command_queue_->Signal(fence_.Get(), value_to_wait_for), "Failed to signal fence.");
        ++next_fence_value_;

        wait_for_fence_value(value_to_wait_for);
    }

    void signal_current_frame_resources()
    {
        FrameResources& frame_resources = current_frame_resources();
        frame_resources.fence_value = next_fence_value_;
        throw_if_failed(command_queue_->Signal(fence_.Get(), frame_resources.fence_value), "Failed to signal frame fence.");
        ++next_fence_value_;
    }

    void wait_for_current_frame_resources()
    {
        const std::uint64_t value_to_wait_for = current_frame_resources().fence_value;
        if (value_to_wait_for != 0)
        {
            wait_for_fence_value(value_to_wait_for);
        }
    }

    void wait_for_fence_value(std::uint64_t value_to_wait_for)
    {
        if (fence_->GetCompletedValue() < value_to_wait_for)
        {
            throw_if_failed(
                fence_->SetEventOnCompletion(value_to_wait_for, fence_event_),
                "Failed to set fence completion event.");
            WaitForSingleObject(fence_event_, INFINITE);
        }
    }

    D3D12_CPU_DESCRIPTOR_HANDLE current_render_target_view() const
    {
        D3D12_CPU_DESCRIPTOR_HANDLE handle = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        handle.ptr += static_cast<SIZE_T>(frame_index_) * rtv_descriptor_size_;
        return handle;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE current_depth_stencil_view() const
    {
        return dsv_heap_->GetCPUDescriptorHandleForHeapStart();
    }

    FrameResources& current_frame_resources()
    {
        return frame_resources_[frame_index_];
    }

    const FrameResources& current_frame_resources() const
    {
        return frame_resources_[frame_index_];
    }

    ComPtr<ID3D12Device> device_;
    ComPtr<ID3D12CommandQueue> command_queue_;
    ComPtr<IDXGISwapChain3> swap_chain_;
    ComPtr<ID3D12DescriptorHeap> rtv_heap_;
    ComPtr<ID3D12DescriptorHeap> dsv_heap_;
    ComPtr<ID3D12DescriptorHeap> srv_heap_;
    std::array<ComPtr<ID3D12Resource>, frame_count> render_targets_;
    ComPtr<ID3D12Resource> depth_stencil_;
    std::array<FrameResources, frame_count> frame_resources_;
    ComPtr<ID3D12GraphicsCommandList> command_list_;
    ComPtr<ID3D12RootSignature> root_signature_;
    ComPtr<ID3D12PipelineState> back_cull_pipeline_state_;
    ComPtr<ID3D12PipelineState> no_cull_pipeline_state_;
    MeshGeometry cube_mesh_;
    MeshGeometry pyramid_mesh_;
    std::array<DrawItem, draw_count> draw_items_{};
    ComPtr<ID3D12Resource> checker_texture_;
    ComPtr<ID3D12Fence> fence_;
    D3D12_VIEWPORT viewport_{};
    D3D12_RECT scissor_rect_{};
    HANDLE fence_event_ = nullptr;
    std::uint64_t next_fence_value_ = 0;
    std::uint64_t frame_number_ = 0;
    UINT frame_index_ = 0;
    UINT current_width_ = window_width;
    UINT current_height_ = window_height;
    UINT rtv_descriptor_size_ = 0;
    float camera_position_[3] = {0.0f, 0.0f, -0.35f};
    float camera_yaw_radians_ = 0.0f;
    int previous_mouse_x_ = 0;
    bool is_camera_drag_active_ = false;
    bool is_back_face_culling_enabled_ = true;
    bool was_c_key_down_ = false;
    bool is_uv_tiling_enabled_ = false;
    bool was_t_key_down_ = false;
    bool is_clamp_sampler_enabled_ = false;
    bool was_m_key_down_ = false;
    bool is_linear_filter_enabled_ = true;
    bool was_f_key_down_ = false;
    bool is_minimized_ = false;
};

DirectXTriangleDemo* active_demo = nullptr;

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w_param, LPARAM l_param)
{
    switch (message)
    {
    case WM_SIZE:
        if (active_demo != nullptr)
        {
            try
            {
                active_demo->resize(LOWORD(l_param), HIWORD(l_param));
            }
            catch (const std::exception& exception)
            {
                MessageBoxA(window, exception.what(), "directx_sandbox resize failed", MB_ICONERROR | MB_OK);
                PostQuitMessage(1);
            }
        }
        return 0;
    case WM_DESTROY:
        active_demo = nullptr;
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProc(window, message, w_param, l_param);
    }
}
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous_instance, PSTR command_line, int show_command)
{
    (void)previous_instance;
    (void)command_line;

    try
    {
        const char class_name[] = "CppRenderingJourneyDirectXWindow";

        WNDCLASSA window_class{};
        window_class.lpfnWndProc = window_proc;
        window_class.hInstance = instance;
        window_class.lpszClassName = class_name;
        window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);

        if (RegisterClassA(&window_class) == 0)
        {
            throw std::runtime_error("Failed to register window class.");
        }

        RECT window_rect{0, 0, static_cast<LONG>(window_width), static_cast<LONG>(window_height)};
        AdjustWindowRect(&window_rect, WS_OVERLAPPEDWINDOW, FALSE);

        HWND window = CreateWindowExA(
            0,
            class_name,
            "DirectX 12 Triangle - C++ Rendering Journey",
            WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            window_rect.right - window_rect.left,
            window_rect.bottom - window_rect.top,
            nullptr,
            nullptr,
            instance,
            nullptr);

        if (window == nullptr)
        {
            throw std::runtime_error("Failed to create window.");
        }

        DirectXTriangleDemo demo;
        demo.initialize(window);
        active_demo = &demo;

        ShowWindow(window, show_command);

        MSG message{};
        while (message.message != WM_QUIT)
        {
            if (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&message);
                DispatchMessage(&message);
            }
            else
            {
                demo.render();
            }
        }

        return 0;
    }
    catch (const std::exception& exception)
    {
        MessageBoxA(nullptr, exception.what(), "directx_sandbox failed", MB_ICONERROR | MB_OK);
        return 1;
    }
}
