Texture2D scene_texture : register(t0);
SamplerState scene_sampler : register(s0);

cbuffer OutputSettings : register(b2)
{
    uint hdr_debug_enabled; // K toggles 0/1; used by the learner's copy_pixel diagnostic.
    float exposure_stops; // 1/2 adjust down/up; 3 resets to zero.
};

float4 apply_exposure(float4 color)
{
    float multiplier = exp2(exposure_stops);
    float3 resultColor = multiplier * color.rgb;
    // 5.1 learner assignment: scale linear RGB by exposure, preserving alpha.
    return float4(resultColor, color.a);
}

float4 desaturate_pixel(
    float4 position : SV_POSITION,
    float2 uv : TEXCOORD0) : SV_TARGET
{
    float4 color = scene_texture.Sample(scene_sampler, uv);
    color = apply_exposure(color);

    float gray = dot(color.rgb, float3(0.2126f, 0.7152f, 0.0722f));

    return float4(gray, gray, gray, color.a);
}

// Camera depth uses the same pixel grid as scene color, with no filtering.
Texture2D<float> camera_depth : register(t2);

float4 copy_pixel(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float4 sceneColor = scene_texture.Sample(scene_sampler, uv);
    if (hdr_debug_enabled == 0) return apply_exposure(sceneColor);
    
    float4 magenta = float4(1.0f, 0.0f, 1.0f, sceneColor.a);
 
    if (any(sceneColor.rgb > 1.0f)) return magenta;
    
    return apply_exposure(sceneColor);
}

float4 camera_depth_preview(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    const int2 pixel = int2(position.xy);
    const float depth = camera_depth.Load(int3(pixel, 0));
    // Raw projected depth: near = 0, far/clear = 1. Not linear distance.
    return float4(depth, depth, depth, 1.0f);
}
