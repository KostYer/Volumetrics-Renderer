#include "renderer/renderer.h"
#include "renderer/dx12_helpers.h"
#include "scene_shader_source.h"

#include <climits>
#include <stdexcept>
#include <string>

namespace vr
{
namespace
{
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

constexpr std::array<D3D12_INPUT_ELEMENT_DESC, 7> vertex_input_layout()
{
    return {{
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Vertex, uv),
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Vertex, roughness_uv),
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 2, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Vertex, normal_uv),
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TANGENT", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(Vertex, tangent),
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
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
}

void Renderer::create_lit_mesh_pipeline()
{
    const char* shader_source = scene_shader_source;

    const ComPtr<ID3DBlob> vertex_shader = compile_shader(shader_source, "vertex_main", "vs_5_0");
    const ComPtr<ID3DBlob> pixel_shader = compile_shader(shader_source, "pixel_main", "ps_5_0");
    const ComPtr<ID3DBlob> shadow_pixel_shader = compile_shader(shader_source, "shadow_pixel", "ps_5_0");

    // Compile the post-process shaders used by the fullscreen PSO below.
    const ComPtr<ID3DBlob> fullscreen_vertex_shader = compile_shader(
        fullscreen_shader_source, "fullscreen_vertex", "vs_5_0");
    const ComPtr<ID3DBlob> desaturate_pixel_shader = compile_shader(
        scene_output_shader_source, "desaturate_pixel", "ps_5_0");

  
    
    // t0: shadow depth/fullscreen color. t1: color. t2: camera depth. t3: roughness. t4: normal.
    D3D12_DESCRIPTOR_RANGE srv_range{};
    srv_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    srv_range.NumDescriptors = 1;
    srv_range.BaseShaderRegister = 0;
    srv_range.RegisterSpace = 0;
    srv_range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

    D3D12_DESCRIPTOR_RANGE material_range = srv_range;
    material_range.BaseShaderRegister = 1;
    D3D12_DESCRIPTOR_RANGE sampler_range{};
    sampler_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER;
    sampler_range.NumDescriptors = 1;
    sampler_range.BaseShaderRegister = 2;
    sampler_range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;
    D3D12_DESCRIPTOR_RANGE camera_depth_range = srv_range;
    camera_depth_range.BaseShaderRegister = 2;
    D3D12_DESCRIPTOR_RANGE roughness_range = srv_range;
    roughness_range.BaseShaderRegister = 3;
    D3D12_DESCRIPTOR_RANGE roughness_sampler_range = sampler_range;
    roughness_sampler_range.BaseShaderRegister = 3;
    D3D12_DESCRIPTOR_RANGE normal_range = srv_range;
    normal_range.BaseShaderRegister = 4;
    D3D12_DESCRIPTOR_RANGE normal_sampler_range = sampler_range;
    normal_sampler_range.BaseShaderRegister = 4;
    D3D12_DESCRIPTOR_RANGE density_range = srv_range;
    density_range.BaseShaderRegister = 5;
    D3D12_ROOT_PARAMETER root_parameters[16]{};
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
    root_parameters[3] = root_parameters[2];
    root_parameters[3].DescriptorTable.pDescriptorRanges = &material_range;
    root_parameters[4] = root_parameters[2];
    root_parameters[4].DescriptorTable.pDescriptorRanges = &sampler_range;
    root_parameters[5] = root_parameters[2];
    root_parameters[5].DescriptorTable.pDescriptorRanges = &camera_depth_range;
    root_parameters[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    root_parameters[6].Constants.ShaderRegister = 2;
    root_parameters[6].Constants.Num32BitValues = 4;
    root_parameters[6].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    root_parameters[7] = root_parameters[2];
    root_parameters[7].DescriptorTable.pDescriptorRanges = &roughness_range;
    root_parameters[8] = root_parameters[2];
    root_parameters[8].DescriptorTable.pDescriptorRanges = &roughness_sampler_range;
    root_parameters[9] = root_parameters[2];
    root_parameters[9].DescriptorTable.pDescriptorRanges = &normal_range;
    root_parameters[10] = root_parameters[2];
    root_parameters[10].DescriptorTable.pDescriptorRanges = &normal_sampler_range;
    root_parameters[11].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    root_parameters[11].Constants.ShaderRegister = 3;
    root_parameters[11].Constants.Num32BitValues = 20;
    root_parameters[11].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    root_parameters[12] = root_parameters[11];
    root_parameters[12].Constants.ShaderRegister = 4;
    root_parameters[12].Constants.Num32BitValues = 20;
    root_parameters[13] = root_parameters[2];
    root_parameters[13].DescriptorTable.pDescriptorRanges = &density_range;
    root_parameters[14] = root_parameters[6];
    root_parameters[14].Constants.ShaderRegister = 5;
    root_parameters[15] = root_parameters[6];
    root_parameters[15].Constants.ShaderRegister = 6;
    root_parameters[15].Constants.Num32BitValues = 3;
    // Total root cost is 64 DWORDs, exactly the D3D12 limit.

    D3D12_STATIC_SAMPLER_DESC sampler_desc{};
    sampler_desc.Filter = D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    sampler_desc.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler_desc.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler_desc.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    sampler_desc.MipLODBias = 0.0f;
    sampler_desc.MaxAnisotropy = 1;
    sampler_desc.ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    sampler_desc.BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_BLACK;
    sampler_desc.MinLOD = 0.0f;
    sampler_desc.MaxLOD = D3D12_FLOAT32_MAX;
    sampler_desc.ShaderRegister = 1;
    sampler_desc.RegisterSpace = 0;
    sampler_desc.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC root_signature_desc{};
    root_signature_desc.NumParameters = static_cast<UINT>(sizeof(root_parameters) / sizeof(root_parameters[0]));
    root_signature_desc.pParameters = root_parameters;
    D3D12_STATIC_SAMPLER_DESC static_samplers[]{sampler_desc, sampler_desc, sampler_desc, sampler_desc};
    static_samplers[1].ShaderRegister = 0;
    static_samplers[1].Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    static_samplers[1].ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    static_samplers[2].ShaderRegister = 5;
    static_samplers[2].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    static_samplers[2].ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    static_samplers[2].MaxLOD = 0.0f;
    static_samplers[3] = static_samplers[2];
    static_samplers[3].ShaderRegister = 6;
    static_samplers[3].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    static_samplers[3].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    static_samplers[3].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    root_signature_desc.NumStaticSamplers = 4;
    root_signature_desc.pStaticSamplers = static_samplers;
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

    constexpr auto input_elements = vertex_input_layout();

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
    pipeline_desc.RTVFormats[0] = scene_color_format;
    pipeline_desc.DSVFormat = depth_buffer_format;
    pipeline_desc.SampleDesc.Count = 1;

    throw_if_failed(
        device_->CreateGraphicsPipelineState(&pipeline_desc, IID_PPV_ARGS(&back_cull_pipeline_state_)),
        "Failed to create back-cull graphics pipeline state.");

    pipeline_desc.RasterizerState = rasterizer_state(D3D12_CULL_MODE_NONE);
    throw_if_failed(
        device_->CreateGraphicsPipelineState(&pipeline_desc, IID_PPV_ARGS(&no_cull_pipeline_state_)),
        "Failed to create no-cull graphics pipeline state.");

    // Reuse the vertex transform; a depth-only pixel shader preserves MASK silhouettes.
    D3D12_GRAPHICS_PIPELINE_STATE_DESC shadow_desc = pipeline_desc;
    shadow_desc.PS = {shadow_pixel_shader->GetBufferPointer(), shadow_pixel_shader->GetBufferSize()};
    shadow_desc.NumRenderTargets = 0;
    shadow_desc.RTVFormats[0] = DXGI_FORMAT_UNKNOWN;
    // Include both sides of the authored plane, independently of the camera culling toggle.
    shadow_desc.RasterizerState = rasterizer_state(D3D12_CULL_MODE_NONE);
    shadow_desc.RasterizerState.SlopeScaledDepthBias = 1.0f;
    shadow_desc.RasterizerState.DepthBiasClamp = 0.05f;
   
    throw_if_failed(device_->CreateGraphicsPipelineState(&shadow_desc, IID_PPV_ARGS(&shadow_pipeline_state_)),
        "Failed to create shadow depth pipeline.");

    const auto orbit_vs = compile_shader(shader_source, "orbit_depth_vertex", "vs_5_0");
    shadow_desc.VS = {orbit_vs->GetBufferPointer(), orbit_vs->GetBufferSize()};
    shadow_desc.PS = {};
    shadow_desc.RasterizerState = rasterizer_state(D3D12_CULL_MODE_NONE);
    throw_if_failed(device_->CreateGraphicsPipelineState(&shadow_desc, IID_PPV_ARGS(&orbit_depth_pipeline_)),
        "Failed to create Orbit cube depth pipeline.");

    // Reuse the root signature, color output format, and blend/sample settings.
    D3D12_GRAPHICS_PIPELINE_STATE_DESC fullscreen_desc = pipeline_desc;
    fullscreen_desc.RTVFormats[0] = back_buffer_format;
    fullscreen_desc.VS = D3D12_SHADER_BYTECODE{
        fullscreen_vertex_shader->GetBufferPointer(), fullscreen_vertex_shader->GetBufferSize()};
    fullscreen_desc.PS = D3D12_SHADER_BYTECODE{
        desaturate_pixel_shader->GetBufferPointer(), desaturate_pixel_shader->GetBufferSize()};

    // The vertex shader generates positions/UVs from SV_VertexID.
    fullscreen_desc.InputLayout = D3D12_INPUT_LAYOUT_DESC{nullptr, 0};
    fullscreen_desc.RasterizerState = rasterizer_state(D3D12_CULL_MODE_NONE);

    // Post-processing writes color without testing or writing scene depth.
    fullscreen_desc.DepthStencilState.DepthEnable = FALSE;
    fullscreen_desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    fullscreen_desc.DSVFormat = DXGI_FORMAT_UNKNOWN;

    throw_if_failed(
        device_->CreateGraphicsPipelineState(&fullscreen_desc, IID_PPV_ARGS(&fullscreen_pipeline_state_)),
        "Failed to create fullscreen graphics pipeline state.");
    const auto scene_output_shader = compile_shader(scene_output_shader_source, "scene_output_pixel", "ps_5_0");
    fullscreen_desc.PS = {scene_output_shader->GetBufferPointer(), scene_output_shader->GetBufferSize()};
    throw_if_failed(device_->CreateGraphicsPipelineState(&fullscreen_desc, IID_PPV_ARGS(&copy_pipeline_state_)),
        "Failed to create scene copy pipeline.");
    const auto camera_depth_shader = compile_shader(scene_output_shader_source, "camera_depth_preview", "ps_5_0");
    fullscreen_desc.PS = {camera_depth_shader->GetBufferPointer(), camera_depth_shader->GetBufferSize()};
    throw_if_failed(device_->CreateGraphicsPipelineState(&fullscreen_desc, IID_PPV_ARGS(&camera_depth_preview_pipeline_state_)),
        "Failed to create camera depth preview pipeline.");
    const auto density_slice_shader = compile_shader(scene_output_shader_source, "density_slice_preview", "ps_5_0");
    fullscreen_desc.PS = {density_slice_shader->GetBufferPointer(), density_slice_shader->GetBufferSize()};
    throw_if_failed(device_->CreateGraphicsPipelineState(&fullscreen_desc, IID_PPV_ARGS(&density_slice_pipeline_state_)),
        "Failed to create density slice pipeline.");
    const ComPtr<ID3DBlob> preview_shader = compile_shader(
        shadow_preview_shader_source, "shadow_depth_preview", "ps_5_0");
    fullscreen_desc.PS = {preview_shader->GetBufferPointer(), preview_shader->GetBufferSize()};
    throw_if_failed(device_->CreateGraphicsPipelineState(&fullscreen_desc, IID_PPV_ARGS(&shadow_preview_pipeline_state_)),
        "Failed to create shadow depth preview pipeline.");
    const auto volume_shader = compile_shader(scene_output_shader_source, "volumetric_pixel", "ps_5_0");
    fullscreen_desc.RTVFormats[0] = scene_color_format;
    fullscreen_desc.PS = {volume_shader->GetBufferPointer(), volume_shader->GetBufferSize()};
    throw_if_failed(device_->CreateGraphicsPipelineState(&fullscreen_desc, IID_PPV_ARGS(&volumetric_pipeline_state_)),
        "Failed to create volumetric integration pipeline.");
}

ID3D12PipelineState* Renderer::current_pipeline_state() const
{
    return scene_.back_face_culling_enabled() ? back_cull_pipeline_state_.Get() : no_cull_pipeline_state_.Get();
}
}
