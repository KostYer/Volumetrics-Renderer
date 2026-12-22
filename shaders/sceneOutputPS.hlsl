Texture2D scene_texture : register(t0);
SamplerState scene_sampler : register(s0);

// Fullscreen t1 reuses the scene pass's material slot; s1 is its comparison sampler.
Texture2D<float> directional_shadow_map : register(t1);
SamplerComparisonState shadow_point_sampler : register(s1);

// Camera depth uses the same pixel grid as scene color, with no filtering.
Texture2D<float> camera_depth : register(t2);
// Fullscreen output reuses the geometry roughness slot after integration.
Texture2D<float4> volumetric_texture : register(t3);

Texture3D<float> fog_density_texture : register(t5);
SamplerState fog_density_sampler : register(s5); // Linear, clamp, mip0 only.
SamplerState fog_animation_sampler : register(s6); // Linear, wrap, mip0 only.

// Frame buffer: direction row4, light projection rows14-17, fog illumination row18.
// Fog copy of the sun includes fog gain and, in additive mode, shaft tint and gain.
cbuffer FogSceneLight : register(b1)
{
    float4 fog_direction_to_light : packoffset(c4); // World-space, toward the source.
    float4 point_position_world : packoffset(c8);
    float4 point_light : packoffset(c9); // Same RGB and enabled intensity as surfaces.
    float4 spot_position_world : packoffset(c10);
    float4 spot_direction_world : packoffset(c11);
    float4 spot_light : packoffset(c12);
    float4 spot_cone : packoffset(c13); // Inner and outer half-angle cosines.
    float4 light_view_projection_row0 : packoffset(c14);
    float4 light_view_projection_row1 : packoffset(c15);
    float4 light_view_projection_row2 : packoffset(c16);
    float4 light_view_projection_row3 : packoffset(c17);
    float4 fog_directional_light : packoffset(c18); // RGB = color, A = scaled intensity.
    uint additive_shafts_enabled : packoffset(c19.x); // Fog panel: 0 original, 1 additive.
    uint adaptive_shafts_enabled : packoffset(c19.y);
    float shaft_softness : packoffset(c19.z); // Radius in shadow texels.
    uint sun_intervals_enabled : packoffset(c19.w);
};

float shaft_sun_visibility(float2 uv, float2 texel_size, float biased_depth)
{
    [branch]
    if (shaft_softness <= 0.0)
        return directional_shadow_map.SampleCmpLevelZero(shadow_point_sampler, uv, biased_depth);

    // Evenly spaced disk areas, rotating each tap by the golden angle.
    static const int tap_count = 16;
    float visibility_sum = 0.0;
    [unroll]
    for (int i = 0; i < tap_count; ++i)
    {
        const float angle = i * 2.39996323;
        const float radius = sqrt((i + 0.5) / tap_count);
        const float2 disk_offset = radius * float2(cos(angle), sin(angle));
        const float2 sample_uv = uv + disk_offset * shaft_softness * texel_size;
        visibility_sum += directional_shadow_map.SampleCmpLevelZero(
            shadow_point_sampler, sample_uv, biased_depth);
    }
    return visibility_sum / tap_count;
}

// Adapted from scene.hlsl: the same geometric visibility query at a fog position.
float directional_shadow_visibility(float3 world_position)
{
    const float4 position_world = float4(world_position, 1.0);
    const float4 position_light_clip = float4(
        dot(light_view_projection_row0, position_world),
        dot(light_view_projection_row1, position_world),
        dot(light_view_projection_row2, position_world),
        dot(light_view_projection_row3, position_world));
    const float3 position_light_ndc = position_light_clip.xyz / position_light_clip.w;
    const float2 shadow_uv = float2(
        position_light_ndc.x * 0.5 + 0.5,
        0.5 - position_light_ndc.y * 0.5);
    const float receiver_depth = position_light_ndc.z;
    
    
    if (additive_shafts_enabled != 1)
    {
        // Outside the finite shadow map, occlusion is unknown; retain the lit fallback.
        if (any(shadow_uv < 0.0) || any(shadow_uv > 1.0) ||
            receiver_depth < 0.0 || receiver_depth > 1.0)
            return 1.0;
    }

    
    uint width, height;
    directional_shadow_map.GetDimensions(width, height);
    const float2 texel_size = 1.0 / float2(width, height);
    
    
    const float shadow_bias = 0.0025;
    
    if (additive_shafts_enabled != 0)
    {
        if (any(shadow_uv < 0.0) || any(shadow_uv > 1.0) ||
        receiver_depth < 0.0 || receiver_depth > 1.0)
            return 0.0;
        
        static const uint OFFSET_COUNT = 8;
        const float2 offsets[OFFSET_COUNT] = {
            float2(-5, 2),
            float2(5, -2),
            float2(3, 9),
            float2(-3, -9),
            float2(12, 7),
            float2(-12, -7),
            float2(-10, 15),
            float2(10, -15)
        };
        
        const float sun_visibility = shaft_sun_visibility(shadow_uv, texel_size, receiver_depth - shadow_bias);

        // A dark center alone cannot rule out sunlight elsewhere in the disk.
        [branch]
        if (sun_visibility == 0.0) return 0.0;

        float accumulated_occlusion = 0.0;
        for (int i = 0; i < OFFSET_COUNT; ++i)
        {
            const float2 sample_uv = shadow_uv + offsets[i] * texel_size;
            const float sample_visibility = directional_shadow_map.SampleCmpLevelZero(
                shadow_point_sampler, sample_uv, receiver_depth - shadow_bias);
            const float sample_occlusion = 1.0 - sample_visibility;
            
            accumulated_occlusion += sample_occlusion;
        }
        
        const float average_occlusion = accumulated_occlusion / OFFSET_COUNT;
        const float gap_weight = smoothstep(0.12, 0.65, average_occlusion);
        
        return gap_weight * sun_visibility;
    }
    
    
    
    
    float accumulated_visibility = 0.0;
    for (int y = -2; y <= 2; ++y)
    {
        for (int x = -2; x <= 2; ++x)
        {
            const float2 sample_uv = shadow_uv + float2(x, y) * texel_size;
            const float sample_visibility = directional_shadow_map.SampleCmpLevelZero(
                shadow_point_sampler, sample_uv, receiver_depth - shadow_bias);
            accumulated_visibility += sample_visibility;
        }
    }
    return accumulated_visibility / 25.0;
}

cbuffer FogOpticsSettings : register(b6)
{
    float fog_extinction_per_world_unit; // F1/F2, 0..0.4, default0.08 at density1.
    float fog_scattering_albedo; // F3/F4, 0..1, default0.9.
    float fog_phase_g; // F6/F7, -0.8..0.8, default0; F5 resets all three optics settings.
};

cbuffer DensitySliceSettings : register(b5)
{
    uint density_slice_index;
    uint density_texture_depth;
    float fog_scroll_offset; // X displacement in texture tiles; M plays/pauses, L resets.
    float fog_tile_length_world;
};

float4 density_slice_preview(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float slice_z = (density_slice_index + 0.5) / density_texture_depth;
    float3 coordinates = float3(uv.x, uv.y,slice_z);
    float density = fog_density_texture.SampleLevel(fog_density_sampler, coordinates, 0.0);
    
    return float4(density, density, density, 1.0);
}

cbuffer CameraRaySettings : register(b3)
{
    float3 camera_world_position;
    float ray_preview_enabled; // U toggles 0/1; learner preview goes in scene_output_pixel.
    float3 camera_world_right;
    float ray_half_width; // Half width of an image plane one unit forward.
    float3 camera_world_up;
    float ray_half_height; // Half height of that same plane.
    float3 camera_world_forward;
    float camera_ray_padding;
    float depth_projection_a;
    float depth_projection_b;
    float2 depth_projection_padding;
};

cbuffer FogBoxSettings : register(b4)
{
    row_major float3x4 fog_world_to_local;
    float3 fog_bounds_min;
    float fog_box_present;
    float3 fog_bounds_max;
    float fog_interval_preview_enabled;
};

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


// One slab is the space between two parallel planes along a single local axis.
// Output distances retain the world-ray parameter; local direction is NOT normalized.
bool slab_interval(float origin, float direction, float lower, float upper,
    out float axis_enter, out float axis_exit)
{
    axis_enter = -1e30;
    axis_exit = 1e30;
    if (direction == 0.0)
    {
        // A parallel ray either stays in this slab forever or never reaches it.
        return origin >= lower && origin <= upper;
    }
    float first_plane = (lower - origin) / direction;
    float second_plane = (upper - origin) / direction;
    axis_enter = min(first_plane, second_plane);
    axis_exit = max(first_plane, second_plane);
    return true;
}

bool intersect_fog_box(float3 local_origin, float3 local_direction,
    out float enter_distance, out float exit_distance)
{
    float x_enter, x_exit;
    bool x_valid = slab_interval(
        local_origin.x, local_direction.x,
        fog_bounds_min.x, fog_bounds_max.x,
        x_enter, x_exit);
    
    if (!x_valid) return false;
    
    float y_enter, y_exit;
    bool y_valid = slab_interval(
        local_origin.y, local_direction.y,
        fog_bounds_min.y, fog_bounds_max.y,
        y_enter, y_exit);
    
    if (!y_valid) return false;
    
    float z_enter, z_exit;
    bool z_valid = slab_interval(
        local_origin.z, local_direction.z,
        fog_bounds_min.z, fog_bounds_max.z,
        z_enter, z_exit);
    
    if (!z_valid) return false;
    // 6.3 learner-owned: use slab_interval for X/Y/Z, reject a failed slab,
    // combine their intervals, clamp entry to the forward ray, and reject
    // an empty/zero-length overlap. These outputs are world distances.
    enter_distance = max(x_enter, max(y_enter, z_enter));
    exit_distance = min(x_exit, min(y_exit, z_exit));
    enter_distance = max(0,enter_distance);
    
    return exit_distance > enter_distance;  
}


float fog_transmittance(float distance_inside)
{
    float transmittance = 1.0f;
 
    if (distance_inside < 0) return transmittance;
    
    float extinction_per_world_unit = fog_extinction_per_world_unit;
  
    transmittance = exp(-extinction_per_world_unit * distance_inside);
    return transmittance;
}

float shape_fog_density (float raw_density) //cut off trashhold value
{
    float threshold = 0.4f;
    float shaped_density = saturate((raw_density - threshold)/(1 - threshold));
    return shaped_density;
}

// Shared by camera and light rays: identical world scale, animation and threshold.
float sample_fog_density(float3 world_position)
{
    float3 coordinates = world_position / fog_tile_length_world;
    coordinates = float3(coordinates.x - fog_scroll_offset, coordinates.y, coordinates.z);
    float density = fog_density_texture.SampleLevel(fog_animation_sampler, coordinates, 0.0);
    return shape_fog_density(density);
}

float fog_light_transmittance(float3 world_position)
{
    if (fog_box_present < 0.5) return 1.0;
    
    
    float3 world_direction = normalize(fog_direction_to_light.xyz);
    float3 local_origin = mul(fog_world_to_local, float4(world_position, 1.0)).xyz;
    float3 local_direction = mul(fog_world_to_local, float4(world_direction, 0.0)).xyz;
    
    float enter_distance, exit_distance;
    if (!intersect_fog_box(local_origin, local_direction, enter_distance, exit_distance))
        return 1.0;

    float step_length = (exit_distance - enter_distance) / 16.0;
    float density_distance  = 0.0f;
    for (int i = 0; i < 16; ++i)
    {
        float sample_distance = enter_distance + (i + 0.5) * step_length;
        float3 pos = world_position + world_direction * sample_distance;
        density_distance += sample_fog_density(pos) * step_length;
    }
    
    float transmittance = fog_transmittance(density_distance);
    
    return transmittance; 
}


struct FogIntegration
{
    float transmittance;
    float3 added_light;
};

FogIntegration empty_fog()
{
    FogIntegration result;
    result.transmittance = 1.0;
    result.added_light = float3(0.0, 0.0, 0.0);
    return result;
}

float phase_function(float3 world_direction, float3 direction_to_light)
{
    float3 incoming_direction = -direction_to_light;
    float3 outgoing_direction = -world_direction;

    float cos_theta = clamp(dot(incoming_direction, outgoing_direction), -1.0f, 1.0f);
    
    float g = fog_phase_g;
    float pi = 3.1416;
    float d = 1 + g * g - 2 * g * cos_theta; // from phase function formula
    float p = (1 - g * g)/(4 * pi * pow(d, 1.5f)); // from phase function formula
        
    return p;
}

float3 local_fog_source(float3 to_light, float3 world_direction, float4 source, bool is_spot)
{
    const float distance_squared = dot(to_light, to_light);
    const float attenuation = 1.0 / max(distance_squared, 0.25);
    // Keep the direction normalized inside the brightness cap; avoid normalizing zero.
    const float3 direction_to_light = to_light * rsqrt(max(distance_squared, 1e-12));
    const float phase = phase_function(world_direction, direction_to_light);
    float cone_weight = 1.0;
    if (is_spot)
    {
        const float3 beam_direction = normalize(spot_direction_world.xyz);
        const float cone_cos = dot(beam_direction, -direction_to_light);
        cone_weight = smoothstep(spot_cone.y, spot_cone.x, cone_cos);
    }
    const float3 incident = source.rgb * source.a * attenuation * cone_weight;
    return incident * phase * fog_scattering_albedo;
}

int shaft_step_count(float3 world_span)
{
    // Orthographic light: translation cancels between the clipped endpoints.
    const float2 ndc_span = float2(
        dot(light_view_projection_row0.xyz, world_span),
        dot(light_view_projection_row1.xyz, world_span));
    uint width, height;
    directional_shadow_map.GetDimensions(width, height);
    const float2 texel_span = abs(ndc_span) * 0.5 * float2(width, height);
    const float longest_axis = max(texel_span.x, texel_span.y);
    return (int)clamp(ceil(2.0 * longest_axis), 64.0, 512.0);
}

// Uniform fog: along a camera ray, the distance to each sun-facing box plane
// is affine. The closest plane gives the actual light path. Clip each plane's
// interval against the other two, breaking exact ties by axis index.
float sun_interval_weight(float begin, float end, float3 intercept, float3 slope)
{
    float weight = 0.0;
    const float extinction = fog_extinction_per_world_unit;
    [unroll]
    for (int face = 0; face < 3; ++face)
    {
        float a = begin, b = end;
        [unroll]
        for (int other = 0; other < 3; ++other)
        {
            float delta = slope[face] - slope[other];
            float gap = intercept[other] - intercept[face];
            if (delta > 0) b = min(b, gap / delta);
            else if (delta < 0) a = max(a, gap / delta);
            else if (gap < 0 || (gap == 0 && other < face)) b = begin;
        }
        if (b > a)
        {
            // Integrate extinction * exp(-extinction * (camera + sun distance)).
            float path_a = a + max(0.0, intercept[face] + slope[face] * a);
            float path_b = b + max(0.0, intercept[face] + slope[face] * b);
            float change = extinction * abs(path_b - path_a);
            float mean = change < 0.001 ? 1.0 - 0.5 * change : (1.0 - exp(-change)) / change;
            weight += extinction * (b - a) * exp(-extinction * min(path_a, path_b)) * mean;
        }
    }
    return weight;
}

float integrate_sun_intervals(float3 direction, float entry, float length_inside)
{
    float3 start = camera_world_position + direction * entry;
    float3 origin = mul(fog_world_to_local, float4(start, 1));
    float3 view = mul(fog_world_to_local, float4(direction, 0));
    float3 sun = mul(fog_world_to_local, float4(normalize(fog_direction_to_light.xyz), 0));
    float3 plane = sun > 0 ? fog_bounds_max : fog_bounds_min;
    float3 inverse_sun = sun == 0 ? 0 : 1.0 / sun;
    float3 intercept = sun == 0 ? 1e30 : (plane - origin) * inverse_sun;
    float3 slope = -view * inverse_sun;

    // Estimate boundaries from filtered shadow visibility, not polygon faces.
    // Keep fractional PCF values. Each run ends halfway between unlike probes.
    int count = shaft_step_count(direction * length_inside);
    float spacing = length_inside / count;
    float begin = 0, visibility = 0, sum = 0;
    [loop]
    for (int i = 0; i <= count; ++i)
    {
        float next_visibility = 0;
        if (i < count)
            next_visibility = directional_shadow_visibility(start + direction * ((i + 0.5) * spacing));
        if (next_visibility != visibility)
        {
            float end = i == count ? length_inside : i * spacing;
            if (visibility > 0) sum += visibility * sun_interval_weight(begin, end, intercept, slope);
            begin = end;
            visibility = next_visibility;
        }
    }
    return sum;
}

FogIntegration integrate_fog(float3 world_direction, float enter_distance, float exit_distance)
{
    FogIntegration result = empty_fog();
    if (exit_distance <= enter_distance) return result;
  
    float3 incident_light = fog_directional_light.rgb * fog_directional_light.a;
    const float sun_phase = phase_function(world_direction, normalize(fog_direction_to_light.xyz));
    const float3 source_color = incident_light * sun_phase * fog_scattering_albedo;
    
    const float ray_length = exit_distance - enter_distance;
    const bool intervals = sun_intervals_enabled != 0 && fog_interval_preview_enabled < 0.5;
    [branch]
    if (intervals && fog_directional_light.a > 0)
        result.added_light = source_color * integrate_sun_intervals(world_direction, enter_distance, ray_length);
    int steps = 64;
    if (additive_shafts_enabled != 0 && adaptive_shafts_enabled != 0 && fog_interval_preview_enabled < 0.5)
        steps = shaft_step_count(world_direction * ray_length);
    const float step_length = ray_length / steps;

    [loop]
    for (int step = 0; step < steps; step++)
    {
        float sample_distance = enter_distance + (step + 0.5) * step_length;
        
         float3 world_pos = camera_world_position + world_direction * sample_distance;
        float density = sample_fog_density(world_pos);
        
        float t = fog_transmittance(density * step_length);
        
        // Keep the original transmission and local-light march for matched A/B.
        if (additive_shafts_enabled != 0)
        {
            float shaft_visibility = directional_shadow_visibility(world_pos);
            const float segment_optical_depth = fog_extinction_per_world_unit * density * step_length;
            const float3 shaft_contribution = source_color * 6.2831853 * segment_optical_depth * shaft_visibility;
            
            result.added_light += shaft_contribution;
        }
        else if (!intervals)
        {
            float shaft_visibility = directional_shadow_visibility(world_pos);
            float dir_light_transmittance = fog_light_transmittance(world_pos); // we dim the dir light that existed before the sample;
            float3 local_added = source_color * (1 - t); //added fron this segment only
            local_added *= shaft_visibility * dir_light_transmittance;
            // 8.6 learner-owned: apply fog_light_transmittance(world_pos) here.
            float3 contribution_at_camera = local_added * result.transmittance; //accumulated
            /*total = C × [(1 - tA) + tA × (1 - tB)]
                  = C × [1 - tA + tA - tA × tB]
                  = C × (1 - tA × tB)*/
        
            result.added_light += contribution_at_camera;
        }
        
        // Local scattering uses the same camera path in both directional modes.
        [branch]
        if (point_light.a > 0.0 && fog_interval_preview_enabled < 0.5)
        {
            const float3 to_point = point_position_world.xyz - world_pos;
            const float3 point_source = local_fog_source(to_point, world_direction, point_light, false);
            result.added_light += point_source * (1.0 - t) * result.transmittance;
        }
        [branch]
        if (spot_light.a > 0.0 && fog_interval_preview_enabled < 0.5)
        {
            const float3 to_spot = spot_position_world.xyz - world_pos;
            const float3 spot_source = local_fog_source(to_spot, world_direction, spot_light, true);
            result.added_light += spot_source * (1.0 - t) * result.transmittance;
        }

        result.transmittance *= t;
    }
   
    return result;
}
   

FogIntegration fog_ray_result(float2 uv, float2 pixel_position)
{
    if (fog_box_present < 0.5) return empty_fog();
    
    float3 world_direction = camera_ray_direction(uv);
    float3 local_origin = mul(fog_world_to_local, float4(camera_world_position, 1.0));
    float3 local_direction = mul(fog_world_to_local, float4(world_direction, 0.0));
    float enter_distance, exit_distance;
    if (!intersect_fog_box(local_origin, local_direction, enter_distance, exit_distance))
        return empty_fog();
    
    float depth = camera_depth.Load(int3(int2(pixel_position), 0));
    
    if (depth < 1)
    {
        float forward_distance = depth_projection_b / (depth - depth_projection_a);
        float forward_per_ray_unit = dot(world_direction, camera_world_forward);
        float surface_ray_distance = forward_distance/forward_per_ray_unit;
        
        exit_distance = min(exit_distance, surface_ray_distance);
        
        enter_distance = min(enter_distance, exit_distance); //edge case
    }
  
    return integrate_fog(world_direction, enter_distance, exit_distance);
}

float4 volumetric_pixel(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    const FogIntegration fog = fog_ray_result(uv, position.xy);
    return float4(fog.added_light, fog.transmittance);
}

cbuffer OutputSettings : register(b2)
{
    uint hdr_debug_enabled; // K toggles 0/1; used by the learner's scene_output_pixel diagnostic.
    float exposure_stops; // 1/2 adjusddddddddt down/up; 3 resets to zero.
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

float4 apply_fog(float4 color, float2 pixel_position)
{
    const float4 fog = volumetric_texture.Load(int3(int2(pixel_position), 0));
    const float scene_weight = additive_shafts_enabled != 0 ? 1.0 : fog.a;
    return float4(color.rgb * scene_weight + fog.rgb, color.a);
}


float4 desaturate_pixel(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float4 color = scene_texture.Sample(scene_sampler, uv);
    color = apply_fog(color, position.xy);
    color = apply_exposure(color);

    float gray = dot(color.rgb, float3(0.2126f, 0.7152f, 0.0722f));

    float4 gray_scaled = float4(gray, gray, gray, color.a);
    float4 grayscale_toned = apply_tone_mapping(gray_scaled);
    grayscale_toned = apply_display_encoding(grayscale_toned);
    return grayscale_toned;
}


float4 scene_output_pixel(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    if (fog_interval_preview_enabled > 0.5)
    {
        const float transmission = volumetric_texture.Load(int3(int2(position.xy), 0)).a;
        return float4(transmission.xxx, 1.0);
    }
    if (ray_preview_enabled > 0.5)
    {
        float3 direction = camera_ray_direction(uv);

        // Convert signed direction components into displayable RGB.
        float3 preview_color = direction * 0.5 + 0.5;

        return float4(preview_color, 1.0);
    }
    
    float4 sceneColor = scene_texture.Sample(scene_sampler, uv);
    
    sceneColor = apply_fog(sceneColor, position.xy);
    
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
