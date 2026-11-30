Texture2D scene_texture : register(t0);
SamplerState scene_sampler : register(s0);

cbuffer OutputSettings : register(b2)
{
    uint hdr_debug_enabled; // K toggles 0/1; used by the learner's copy_pixel diagnostic.
    float exposure_stops; // 1/2 adjust down/up; 3 resets to zero.
    uint tone_map_enabled; // T toggles 0/1;  enables tonemapping
    uint display_encoding_enabled; // V toggles 0/1; starts enabled.
};

float tone_map_channel(float value)
{
    return value/(1 + value);
}

float4 apply_tone_mapping(float4 color)
{
    if (tone_map_enabled == 0) return color;
    
    float r = tone_map_channel(color.r);
    float g = tone_map_channel(color.g);
    float b = tone_map_channel(color.b);
    
    return float4(r, g, b, color.a);
}

float linear_to_srgb_channel(float value)
{
    float x = saturate(value);
    if (x <= 0.0031308) x = 12.92 * x;
    else x = 1.055 * pow(x, 1.0 / 2.4) - 0.055;
    return x;
}

float4 apply_display_encoding(float4 color)
{
    if (display_encoding_enabled == 0) return color;
    
    float r = linear_to_srgb_channel(color.r);
    float g = linear_to_srgb_channel(color.g);
    float b = linear_to_srgb_channel(color.b);
    
    return float4(r, g, b, color.a);
}


float4 apply_exposure(float4 color)
{
  //  return float4(1, 0,1, color.a);
    float multiplier = exp2(exposure_stops);
    float3 resultColor = multiplier * color.rgb;
    // 5.1 learner assignment: scale linear RGB by exposure, preserving alpha.
    return float4(resultColor, color.a);
}

float4 desaturate_pixel(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float4 color = scene_texture.Sample(scene_sampler, uv);
    color = apply_exposure(color);

    float gray = dot(color.rgb, float3(0.2126f, 0.7152f, 0.0722f));

    float4 gray_scaled = float4(gray, gray, gray, color.a);
    float4 grayscale_toned = apply_tone_mapping(gray_scaled);
    grayscale_toned = apply_display_encoding(grayscale_toned);
    return grayscale_toned;
}

// Camera depth uses the same pixel grid as scene color, with no filtering.
Texture2D<float> camera_depth : register(t2);

float4 copy_pixel(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float4 sceneColor = scene_texture.Sample(scene_sampler, uv);
    float4 scene_exposed = apply_exposure(sceneColor);
    float4 scene_color_tone_mapped = apply_tone_mapping(scene_exposed);
    scene_color_tone_mapped = apply_display_encoding(scene_color_tone_mapped);
    if (hdr_debug_enabled == 0) return scene_color_tone_mapped;
    
    float4 magenta = float4(1.0f, 0.0f, 1.0f, sceneColor.a);
 
    if (any(sceneColor.rgb > 1.0f)) return magenta;
    
    return scene_color_tone_mapped;
}

float4 camera_depth_preview(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    const int2 pixel = int2(position.xy);
    const float depth = camera_depth.Load(int3(pixel, 0));
    // Raw projected depth: near = 0, far/clear = 1. Not linear distance.
    return float4(depth, depth, depth, 1.0f);
}
