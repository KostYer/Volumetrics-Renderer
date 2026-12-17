Texture2D scene_texture : register(t0);
SamplerState scene_sampler : register(s0);

// Fullscreen t1 reuses the scene pass's material slot; s1 is its comparison sampler.
Texture2D<float> directional_shadow_map : register(t1);
SamplerComparisonState shadow_point_sampler : register(s1);

// Camera depth uses the same pixel grid as scene color, with no filtering.
Texture2D<float> camera_depth : register(t2);

Texture3D<float> fog_density_texture : register(t5);
Texture2D<float> spot_shadow_map : register(t6);
SamplerState fog_density_sampler : register(s5); // Linear, clamp, mip0 only.
SamplerState fog_animation_sampler : register(s6); // Linear, wrap, mip0 only.

// Frame buffer: direction row4, light projection rows14-17, fog illumination row18.
// Same directional color/intensity as surfaces, with an explicit fog light multiplier.
cbuffer FogSceneLight : register(b1)
{
    float4 fog_direction_to_light : packoffset(c4); // World-space, toward the source.
    float4 light_view_projection_row0 : packoffset(c14);
    float4 light_view_projection_row1 : packoffset(c15);
    float4 light_view_projection_row2 : packoffset(c16);
    float4 light_view_projection_row3 : packoffset(c17);
    float4 fog_directional_light : packoffset(c18); // A = intensity * fog multiplier (F8/F9).
    float4 spot_position_world : packoffset(c10);
    float4 spot_direction_world : packoffset(c11);
    float4 spot_light : packoffset(c12);
    float4 spot_cone : packoffset(c13); // inner/outer cosine, range, experiment mode.
    float4 spot_view_projection_row0 : packoffset(c19);
    float4 spot_view_projection_row1 : packoffset(c20);
    float4 spot_view_projection_row2 : packoffset(c21);
    float4 spot_view_projection_row3 : packoffset(c22);
    float4 fog_spot_settings : packoffset(c23); // XY: spot gain/shadows or canopy height/ground gain. ZW: softness/width.
    float4 canopy_glow : packoffset(c24); // World-space center XYZ, gain.
};

// Adapted from scene.hlsl: the same geometric visibility query at a fog position.
float directional_shadow_visibility(float3 world_position, uint experiment_mode)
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

    // Outside the finite shadow map, occlusion is unknown; retain the lit fallback.
    if (any(shadow_uv < 0.0) || any(shadow_uv > 1.0) ||
        receiver_depth < 0.0 || receiver_depth > 1.0)
        return experiment_mode == 9 ? 0.0 : 1.0;

    const float shadow_bias = 0.0025;
    uint width, height;
    directional_shadow_map.GetDimensions(width, height);
    const float2 texel_size = 1.0 / float2(width, height);
    if (experiment_mode == 9)
    {
        // Only accent sunlit gaps with nearby blockers. Open sky gives zero,
        // as does a fully shaded point. Offsets stay fixed in light space.
        const float depth = receiver_depth - shadow_bias;
        float sun = directional_shadow_map.SampleCmpLevelZero(shadow_point_sampler, shadow_uv, depth);
        const float radius = fog_spot_settings.z;
        const float width_gain = fog_spot_settings.w;
        if (radius > 0.0)
        {
            // Average a disk in the sun's projection, never the camera image.
            float filtered_sun = 0.0;
            [unroll] for (int tap = 0; tap < 16; ++tap)
            {
                const float angle = tap * 2.39996323; // Golden angle in radians.
                const float r = radius * sqrt((tap + 0.5) / 16.0);
                const float2 uv = shadow_uv + float2(cos(angle), sin(angle)) * r * texel_size;
                filtered_sun += directional_shadow_map.SampleCmpLevelZero(shadow_point_sampler, uv, depth);
            }
            sun = filtered_sun / 16.0;
        }
        // Lift partial coverage without lighting a fully blocked sample.
        sun = width_gain * sun / (1.0 + (width_gain - 1.0) * sun);
        const float2 offsets[8] = {
            float2(-5, 2), float2(5, -2), float2(3, 9), float2(-3, -9),
            float2(12, 7), float2(-12, -7), float2(-10, 15), float2(10, -15)};
        float blocked = 0.0;
        [unroll] for (int i = 0; i < 8; ++i)
        {
            const float2 uv = shadow_uv + offsets[i] * width_gain * texel_size;
            blocked += 1.0 - directional_shadow_map.SampleCmpLevelZero(shadow_point_sampler, uv, depth);
        }
        return sun * smoothstep(0.12, 0.65, blocked / 8.0);
    }
    if (experiment_mode == 5)
    {
        const int2 texel = min(int2(shadow_uv * float2(width, height)), int2(width - 1, height - 1));
        const float stored_depth = directional_shadow_map.Load(int3(texel, 0));
        return receiver_depth - shadow_bias <= stored_depth ? 1.0 : 0.0;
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
    uint shaft_experiment_mode; // F10:0 baseline,1..7 directional probes,8 spotlight,9 canopy.
    float shaft_foreground_cutoff;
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

float4 spot_light_clip(float4 p)
{
    return float4(dot(spot_view_projection_row0, p), dot(spot_view_projection_row1, p),
        dot(spot_view_projection_row2, p), dot(spot_view_projection_row3, p));
}

float spot_shadow_visibility(float3 world_position)
{
    const float3 toward_source = normalize(spot_position_world.xyz - world_position);
    const float4 clip = spot_light_clip(float4(world_position + toward_source * 0.025, 1.0));
    if (clip.w <= 0.0) return 0.0;
    const float3 ndc = clip.xyz / clip.w;
    const float2 uv = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    if (any(uv < 0.0) || any(uv > 1.0) || ndc.z < 0.0 || ndc.z > 1.0) return 0.0;
    uint width, height;
    spot_shadow_map.GetDimensions(width, height);
    float visibility = 0.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
            visibility += spot_shadow_map.SampleCmpLevelZero(shadow_point_sampler,
                uv + float2(x, y) / float2(width, height), ndc.z);
    return visibility / 9.0;
}

// Clip a world-distance interval against one homogeneous spotlight-frustum plane.
bool clip_spot_plane(float origin, float direction, inout float enter_distance, inout float exit_distance)
{
    if (abs(direction) < 0.0000001) return origin >= 0.0;
    const float crossing = -origin / direction;
    if (direction > 0.0) enter_distance = max(enter_distance, crossing);
    else exit_distance = min(exit_distance, crossing);
    return exit_distance > enter_distance;
}

FogIntegration integrate_spot_fog(float3 world_direction, float enter_distance, float exit_distance)
{
    FogIntegration result = empty_fog();
    if (spot_light.a <= 0.0 || exit_distance <= enter_distance) return result;
    const float4 origin = spot_light_clip(float4(camera_world_position, 1.0));
    const float4 direction = spot_light_clip(float4(world_direction, 0.0));
    if (!clip_spot_plane(origin.w + origin.x, direction.w + direction.x, enter_distance, exit_distance) ||
        !clip_spot_plane(origin.w - origin.x, direction.w - direction.x, enter_distance, exit_distance) ||
        !clip_spot_plane(origin.w + origin.y, direction.w + direction.y, enter_distance, exit_distance) ||
        !clip_spot_plane(origin.w - origin.y, direction.w - direction.y, enter_distance, exit_distance) ||
        !clip_spot_plane(origin.z, direction.z, enter_distance, exit_distance) ||
        !clip_spot_plane(origin.w - origin.z, direction.w - direction.z, enter_distance, exit_distance))
        return result;

    // Perspective shadows need fine sampling near the apex as well as far from it.
    const int steps = (int)clamp(ceil((exit_distance - enter_distance) / 0.05), 64.0, 512.0);
    const float step_length = (exit_distance - enter_distance) / steps;
    for (int step = 0; step < steps; ++step)
    {
        const float distance_along_ray = enter_distance + (step + 0.5) * step_length;
        const float3 world_position = camera_world_position + world_direction * distance_along_ray;
        const float3 from_source = world_position - spot_position_world.xyz;
        const float distance_squared = dot(from_source, from_source);
        const float source_distance = sqrt(max(distance_squared, 0.000001));
        const float3 light_travel_direction = from_source / source_distance;
        const float cone_cosine = dot(normalize(spot_direction_world.xyz), light_travel_direction);
        const float cone_weight = smoothstep(spot_cone.y, spot_cone.x, cone_cosine);
        const float range_fade = saturate(1.0 - pow(source_distance / spot_cone.z, 4.0));
        const float attenuation = cone_weight * range_fade * range_fade / max(distance_squared, 0.25);
        if (attenuation <= 0.0) continue;
        const float visibility = fog_spot_settings.y > 0.5 ? spot_shadow_visibility(world_position) : 1.0;
        const float density = sample_fog_density(world_position);
        const float cosine = clamp(dot(light_travel_direction, -world_direction), -1.0, 1.0);
        const float g = fog_phase_g;
        const float phase_denominator = 1.0 + g * g - 2.0 * g * cosine;
        const float relative_phase = (1.0 - g * g) / pow(phase_denominator, 1.5);
        const float3 incident_light = spot_light.rgb * spot_light.a * fog_spot_settings.x * attenuation;
        // Reference-style additive scattering, with an explicit brightness calibration.
        result.added_light += incident_light * relative_phase * fog_scattering_albedo * 0.5 *
            fog_extinction_per_world_unit * density * step_length * visibility;
    }
    return result;
}

float phase_function(float3 world_direction)
{
    // 8.4 learner-owned: add the scattering cosine input and HG weighting using fog_phase_g.
    
    float3 incoming_direction = -normalize(fog_direction_to_light.xyz);
    float3 outgoing_direction = -world_direction;

    float cos_theta = clamp(dot(incoming_direction, outgoing_direction), -1.0f, 1.0f);
    
    float g = fog_phase_g;
    float pi = 3.1416;
    float d = 1 + g * g - 2 * g * cos_theta; // from phase function formula
    float p = (1 - g * g)/(4 * pi * pow(d, 1.5f)); // from phase function formula
        
    return p;
}

FogIntegration integrate_fog(float3 world_direction, float enter_distance, float exit_distance,
    uint experiment_mode)
{
    FogIntegration result = empty_fog();
    if (exit_distance <= enter_distance) return result;
  
    float3 incident_light = fog_directional_light.rgb * fog_directional_light.a;
    // 8.4 learner-owned: obtain the scattering cosine from light/camera travel directions.
    const float3 source_color = incident_light * phase_function(world_direction) * fog_scattering_albedo;
    // Reference-inspired artistic shaft brightness, independent of accumulated extinction.
    // Normalize phase relative to isotropic1 so F6/F7 still redistribute it.
    const float relative_phase = phase_function(world_direction) * (4.0 * 3.1416);
    const float3 shaft_source = incident_light * relative_phase * fog_scattering_albedo * 0.5;
    
    int steps = 64;
    if (experiment_mode >= 6)
    {
        // Resolve movement across the shadow map, as in LightShafts' adaptive march.
        // Directional projection is orthographic, so this projected difference is linear.
        const float4 ray_span = float4(world_direction * (exit_distance - enter_distance), 0.0);
        const float2 light_ndc_span = float2(
            dot(light_view_projection_row0, ray_span),
            dot(light_view_projection_row1, ray_span));
        uint shadow_width, shadow_height;
        directional_shadow_map.GetDimensions(shadow_width, shadow_height);
        const float2 texel_span = abs(light_ndc_span) * 0.5 * float2(shadow_width, shadow_height);
        steps = (int)clamp(ceil(2.0 * max(texel_span.x, texel_span.y)), 64.0, 512.0);
    }
    float step_length = (exit_distance - enter_distance) / steps;
    float total_density_distance = 0.0;
    float occluded_density_distance = 0.0;
    float unshadowed_shaft_weight = 0.0;
    float visible_shaft_weight = 0.0;
    
    for (int step = 0; step < steps; step++)
    {
        float sample_distance = enter_distance + (step + 0.5) * step_length;
        
         float3 world_pos = camera_world_position + world_direction * sample_distance;
        float density = sample_fog_density(world_pos);
        
        float t = fog_transmittance(density * step_length);
        
        float shaft_visibility = directional_shadow_visibility(world_pos, experiment_mode);
        total_density_distance += density * step_length;
        occluded_density_distance += density * step_length * (1.0 - shaft_visibility);
        float dir_light_transmittance = 1.0;
        if (experiment_mode == 0 || experiment_mode == 2)
            dir_light_transmittance = fog_light_transmittance(world_pos);
        float3 local_added = source_color * (1 - t); //added fron this segment only
        local_added *= shaft_visibility * dir_light_transmittance;
        // 8.6 learner-owned: apply fog_light_transmittance(world_pos) here.
        float3 contribution_at_camera = local_added * result.transmittance; //accumulated
        if (experiment_mode == 2) contribution_at_camera = local_added;
        if (experiment_mode >= 3)
        {
            // LightShafts accumulates lit distance rather than attenuating it on the camera path.
            const float light_depth = dot(light_view_projection_row2, float4(world_pos, 1.0)) /
                dot(light_view_projection_row3, float4(world_pos, 1.0));
            const float light_falloff = exp(-0.44 * saturate(light_depth));
            float foreground_weight = 1.0;
            if (experiment_mode >= 4)
                foreground_weight = smoothstep(shaft_foreground_cutoff, shaft_foreground_cutoff + 5.0, sample_distance);
            const float shaft_weight = fog_extinction_per_world_unit * density * step_length *
                light_falloff * foreground_weight;
            unshadowed_shaft_weight += shaft_weight;
            visible_shaft_weight += shaft_weight * shaft_visibility;
            contribution_at_camera = shaft_source * shaft_weight * shaft_visibility;
            if (experiment_mode == 9)
            {
                // Fade the scattered light, not the surface or the fog transmission.
                const float full_light_height = fog_spot_settings.x;
                const float ground_gain = fog_spot_settings.y;
                const float height_weight = smoothstep(0.0, full_light_height, world_pos.y);
                const float ray_gain = lerp(ground_gain, 1.0, height_weight);
                // Boost existing shafts only. Open sky must not acquire a separate halo.
                const float3 offset = world_pos - canopy_glow.xyz;
                const float distance_squared = dot(offset, offset);
                const float halo = saturate(1.0 - distance_squared / 25.0);
                const float core = saturate(1.0 - distance_squared / 4.0);
                const float glow = canopy_glow.w * (halo * halo + 3.0 * core * core);
                contribution_at_camera *= (6.0 + glow) * ray_gain;
            }
        }
        /*total = C × [(1 - tA) + tA × (1 - tB)]
              = C × [1 - tA + tA - tA × tB]
              = C × (1 - tA × tB)*/
        
        result.transmittance *= t;
        result.added_light += contribution_at_camera;
    }
   
    const float occluded_fraction = total_density_distance > 0.00001
        ? saturate(occluded_density_distance / total_density_distance) : 0.0;
    if (experiment_mode == 6)
        result.added_light = float3(occluded_fraction, saturate(8.0 * occluded_fraction), 0.0);
    if (experiment_mode == 7)
    {
        // Artistic contrast from actual scene occlusion, using the same lighting weights.
        const float visible_fraction = unshadowed_shaft_weight > 0.00001
            ? saturate(visible_shaft_weight / unshadowed_shaft_weight) : 1.0;
        result.added_light *= pow(visible_fraction, 16.0);
    }
    return result;
}
   

FogIntegration fog_ray_result(float2 uv, float2 pixel_position, uint experiment_mode)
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
  
    if (experiment_mode == 8) return integrate_spot_fog(world_direction, enter_distance, exit_distance);
    return integrate_fog(world_direction, enter_distance, exit_distance, experiment_mode);
}

float4 fog_interval_preview(float2 uv, float2 pixel_position)
{
    // I always shows the original 64-step physical transmission for comparison.
    float transmittance = fog_ray_result(uv, pixel_position, 0).transmittance;
    return float4(transmittance, transmittance, transmittance, 1);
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

float4 apply_fog(float4 color, float2 uv, float2 pixel_position)
{
    FogIntegration fog = fog_ray_result(uv, pixel_position, shaft_experiment_mode);
    float3 result = color.rgb * fog.transmittance + fog.added_light;
    if (shaft_experiment_mode >= 3) result = color.rgb + fog.added_light;
    return float4(result,color.a);
}


float4 desaturate_pixel(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    if (shaft_experiment_mode == 6)
        return float4(fog_ray_result(uv, position.xy, shaft_experiment_mode).added_light, 1.0);
    float4 color = scene_texture.Sample(scene_sampler, uv);
    color = apply_fog(color, uv, position.xy);
    color = apply_exposure(color);

    float gray = dot(color.rgb, float3(0.2126f, 0.7152f, 0.0722f));

    float4 gray_scaled = float4(gray, gray, gray, color.a);
    float4 grayscale_toned = apply_tone_mapping(gray_scaled);
    grayscale_toned = apply_display_encoding(grayscale_toned);
    return grayscale_toned;
}


float4 scene_output_pixel(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    if (fog_interval_preview_enabled > 0.5) return fog_interval_preview(uv, position.xy);
    if (shaft_experiment_mode == 6)
        return float4(fog_ray_result(uv, position.xy, shaft_experiment_mode).added_light, 1.0);
    if (ray_preview_enabled > 0.5)
    {
        float3 direction = camera_ray_direction(uv);

        // Convert signed direction components into displayable RGB.
        float3 preview_color = direction * 0.5 + 0.5;

        return float4(preview_color, 1.0);
    }
    
    float4 sceneColor = scene_texture.Sample(scene_sampler, uv);
    
    sceneColor = apply_fog(sceneColor, uv, position.xy);
    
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
