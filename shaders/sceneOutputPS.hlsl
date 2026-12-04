Texture2D scene_texture : register(t0);
SamplerState scene_sampler : register(s0);

cbuffer CameraRaySettings : register(b3)
{
    float3 camera_world_position;
    float ray_preview_enabled; // U toggles 0/1; learner preview goes in copy_pixel.
    float3 camera_world_right;
    float ray_half_width; // Half width of an image plane one unit forward.
    float3 camera_world_up;
    float ray_half_height; // Half height of that same plane.
    float3 camera_world_forward;
    float camera_ray_padding;
};

// 6.2 learner: add camera_ray_direction(float2 uv), then visualize it in copy_pixel.

float3 camera_ray_direction(float2 uv)
{
    // 1. Express the pixel relative to the image center.
    // X: left -1, center 0, right +1.
    // Y: bottom -1, center 0, top +1.
    float screen_x = uv.x * 2.0 - 1.0;
    float screen_y = 1.0 - uv.y * 2.0;

    // 2. Find its sideways/upward offsets on the imaginary window.
    // The window is one unit forward from the camera.
    float horizontal_offset = screen_x * ray_half_width;
    float vertical_offset = screen_y * ray_half_height;

    // 3. Express those offsets using the camera's world-space axes.
    float3 sideways = camera_world_right * horizontal_offset;
    float3 upwards = camera_world_up * vertical_offset;

    // One unit forward, plus the pixel's sideways/upward offsets.
    float3 raw_direction = camera_world_forward + sideways + upwards;

    // 4. Keep the direction, but make its length one.
    return normalize(raw_direction);
}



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
    if (ray_preview_enabled > 0.5)
    {
        float3 direction = camera_ray_direction(uv);

        // Convert signed direction components into displayable RGB.
        float3 preview_color = direction * 0.5 + 0.5;

        return float4(preview_color, 1.0);
    }
    
    
    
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
