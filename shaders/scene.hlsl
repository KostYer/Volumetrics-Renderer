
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
