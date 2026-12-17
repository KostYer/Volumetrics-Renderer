
struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR;
    float2 uv : TEXCOORD0;
    float2 roughness_uv : TEXCOORD1;
    float2 normal_uv : TEXCOORD2;
    float4 tangent : TANGENT;
};

struct PixelInput
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float3 normal : NORMAL;
    float3 world_position : TEXCOORD0;
    float2 uv : TEXCOORD1;
    float2 roughness_uv : TEXCOORD2;
    float2 normal_uv : TEXCOORD3;
    float4 tangent : TEXCOORD4;
};

cbuffer DrawConstants : register(b0)
{
    float4 model_row0;
    float4 model_row1;
    float4 model_row2;
    float4 model_row3;
    float4 color_tint;
    float4 material_params;
    float4 leaf_params;
};

cbuffer FrameConstants : register(b1)
{
    float4 view_projection_row0;
    float4 view_projection_row1;
    float4 view_projection_row2;
    float4 view_projection_row3;
    float4 light_direction_world;
    float4 ambient_light;
    float4 direct_light; // RGB = light color; A = relative intensity.
    float4 camera_position_world;
    float4 point_position_world;
    float4 point_light; // RGB = color; A = strength before distance attenuation (0 when disabled).
    float4 spot_position_world;
    float4 spot_direction_world; // XYZ = source-to-scene beam axis, not surface-to-light.
    float4 spot_light; // RGB = color; A = strength before attenuation (0 when disabled).
    float4 spot_cone; // XY=inner/outer cosine, Z=range; W=0 legacy,1 shadowed,2 unshadowed experiment.
    float4 light_view_projection_row0;
    float4 light_view_projection_row1;
    float4 light_view_projection_row2;
    float4 light_view_projection_row3;
    float4 fog_directional_light;
    float4 spot_view_projection_row0;
    float4 spot_view_projection_row1;
    float4 spot_view_projection_row2;
    float4 spot_view_projection_row3;
    float4 fog_spot_settings;
};

Texture2D<float> directional_shadow_map : register(t0);
Texture2D<float> spot_shadow_map : register(t6);
SamplerComparisonState  shadow_point_sampler : register(s1);
Texture2D<float4> base_color_texture : register(t1);
SamplerState material_sampler : register(s2);

Texture2D<float4> roughness_texture : register(t3);
SamplerState roughness_sampler : register(s3);

Texture2D<float4> normal_texture : register(t4);
SamplerState normal_sampler : register(s4);

float spot_shadow_visibility(float3 world_position)
{
    // Bias in world units toward the source; perspective depth precision varies with distance.
    const float3 toward_source = normalize(spot_position_world.xyz - world_position);
    const float4 p = float4(world_position + toward_source * 0.025, 1.0);
    const float4 clip = float4(dot(spot_view_projection_row0, p), dot(spot_view_projection_row1, p),
        dot(spot_view_projection_row2, p), dot(spot_view_projection_row3, p));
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
    output.uv = input.uv;
    output.roughness_uv = input.roughness_uv;
    output.normal_uv = input.normal_uv;
    // Runtime models currently rotate/translate; imported scales are already baked.
    output.tangent = float4(
        dot(model_row0.xyz, input.tangent.xyz),
        dot(model_row1.xyz, input.tangent.xyz),
        dot(model_row2.xyz, input.tangent.xyz), input.tangent.w);
    output.world_position = world_position.xyz;
    output.normal = float3(
        dot(model_row0.xyz, input.normal),
        dot(model_row1.xyz, input.normal),
        dot(model_row2.xyz, input.normal));
    return output;
}

struct SurfaceFrame
{
    float3 normal;
    float3 tangent;
    float3 bitangent;
};

SurfaceFrame make_surface_frame(PixelInput input)
{
    SurfaceFrame frame;
    frame.normal = normalize(input.normal);
    // Interpolation can spoil perpendicularity. Remove T's component along N.
    float3 tangent_projected = input.tangent.xyz - frame.normal * dot(frame.normal, input.tangent.xyz);
    if (dot(tangent_projected, tangent_projected) < 1e-8)
    {
        const float3 helper_axis = abs(frame.normal.y) < 0.9
            ? float3(0, 1, 0) : float3(1, 0, 0);
        tangent_projected = cross(helper_axis, frame.normal);
    }
    frame.tangent = normalize(tangent_projected);
    const float handedness = input.tangent.w < 0.0 ? -1.0 : 1.0;
    frame.bitangent = cross(frame.normal, frame.tangent) * handedness;
    return frame;
}


/*Texture2D<float4> normal_texture : register(t4);
  SamplerState normal_sampler : register(s4);*/

float3 calc_world_normal(float3 mesh_T, float3 mesh_B, float3 mesh_N, float3 texture_N)
{
    float3 T1 = texture_N.x * mesh_T;
    float3 B2 = texture_N.y * mesh_B;
    float3 N1 = texture_N.z * mesh_N;
    
    float3 result = normalize(T1 + B2 + N1);
    return result;
}

float3 get_normal(PixelInput input)
{
    const SurfaceFrame surface_data = make_surface_frame(input); //N, B, T from mesh
    if (material_params.w == 0) return surface_data.normal;
    
    const float3 sampled_normal = normal_texture.Sample(normal_sampler, input.normal_uv).rgb; //normal from texture map
    float3 sampled_decoded = sampled_normal * 2 - 1;
    sampled_decoded = float3(sampled_decoded.x * material_params.w, sampled_decoded.y * material_params.w, sampled_decoded.z); //normals strenght is applyed only to x and y
    
    if (all(sampled_decoded == float3(0, 0, 0))) return surface_data.normal;
    
    const float3 normal = calc_world_normal(surface_data.tangent, surface_data.bitangent, surface_data.normal,sampled_decoded);
     
    return normal;
}
// 5.M3b learner: declare normal_texture t4 / normal_sampler s4 and implement get_normal.
// Scale decoded XY with material_params.w; use make_surface_frame(input) for world axes.

float3 safe_normalize_distance(float3 vector1, float3 vector2) // dividing by zero while normalizing safety
{
    float minValue = 1e-8;
    float3 offset = vector1 - vector2;
    float distance_squared = dot(offset, offset);
    float3 result =  offset / sqrt(max(distance_squared, minValue));
    return result;
}

float directional_shadow_visibility(float3 world_position)
{
    const float4 position_world = float4(world_position, 1.0);
    const float4 position_light_clip = float4(
        dot(light_view_projection_row0, position_world),
        dot(light_view_projection_row1, position_world),
        dot(light_view_projection_row2, position_world),
        dot(light_view_projection_row3, position_world));
    const float3 position_light_ndc = position_light_clip.xyz / position_light_clip.w;

    // NDC: X/Y in [-1, 1], Z in [0, 1]. Texture V increases downward.
    const float2 shadow_uv = float2(
        position_light_ndc.x * 0.5 + 0.5,
        0.5 - position_light_ndc.y * 0.5);
    const float receiver_depth = position_light_ndc.z;

    // Outside this finite map we have no occlusion information: treat as lit.
    if (any(shadow_uv < 0.0) || any(shadow_uv > 1.0) ||
        receiver_depth < 0.0 || receiver_depth > 1.0)
        return 1.0;
    const float shadow_bias = 0.0025;
    
    /*const float stored_depth = directional_shadow_map.SampleLevel(shadow_point_sampler, shadow_uv, 0);
    const float result = stored_depth < (receiver_depth - shadow_bias) ? 0.0 : 1.0;*/
    
    uint width, height;
    directional_shadow_map.GetDimensions(width, height);

    const float2 texel_size = 1.0 / float2(width, height);
    
    float accumulated_result = 0.0;
    const float samples = 25;
    
    for (int y = -2; y <= 2; ++y)
    {
        for (int x = -2; x <= 2; ++x)
        {
            const float2 sample_uv = shadow_uv + float2(x, y) * texel_size;
            
            
            float sample_visibility = directional_shadow_map.SampleCmpLevelZero(
                                    shadow_point_sampler,
                                    sample_uv,                    // float2 UV
                                    receiver_depth - shadow_bias   // float comparison depth
);
            accumulated_result += sample_visibility;
        }
    }
     
    float result = accumulated_result / samples;
    return result;
}

float leaf_noise_hash(float3 cell)
{
    return frac(sin(dot(cell, float3(127.1, 311.7, 74.7))) * 43758.5453);
}

float leaf_color_noise(float3 position)
{
    const float3 cell = floor(position);
    const float3 fraction = frac(position);
    const float3 blend = fraction * fraction * (3.0 - 2.0 * fraction);
    const float near_bottom = lerp(leaf_noise_hash(cell),
        leaf_noise_hash(cell + float3(1, 0, 0)), blend.x);
    const float near_top = lerp(leaf_noise_hash(cell + float3(0, 1, 0)),
        leaf_noise_hash(cell + float3(1, 1, 0)), blend.x);
    const float far_bottom = lerp(leaf_noise_hash(cell + float3(0, 0, 1)),
        leaf_noise_hash(cell + float3(1, 0, 1)), blend.x);
    const float far_top = lerp(leaf_noise_hash(cell + float3(0, 1, 1)),
        leaf_noise_hash(cell + float3(1, 1, 1)), blend.x);
    return lerp(lerp(near_bottom, near_top, blend.y),
        lerp(far_bottom, far_top, blend.y), blend.z);
}

float3 autumn_leaf_color(float3 texture_rgb, float3 world_position)
{
    // Linear RGB palette: muted gray-brown, rust and dry ochre.
    const float3 gray_brown = float3(0.24, 0.205, 0.165);
    const float3 rust_brown = float3(0.38, 0.145, 0.055);
    const float3 dry_ochre = float3(0.46, 0.30, 0.12);
    const float variation = leaf_color_noise(world_position * leaf_params.y);
    const float3 lower_palette = lerp(gray_brown, rust_brown, saturate(variation * 2.0));
    const float3 palette = lerp(lower_palette, dry_ochre, saturate(variation * 2.0 - 1.0));
    // Keep the original veins/detail, removing its green hue. Alpha is untouched.
    const float texture_value = dot(texture_rgb, float3(0.2126, 0.7152, 0.0722));
    const float detail = lerp(0.5, 1.3, saturate(texture_value * 2.0));
    return palette * detail;
}

float4 sample_base_color(PixelInput input)
{
    const float4 sampled_color = base_color_texture.Sample(material_sampler, input.uv);
    float4 base_color = sampled_color * input.color * color_tint;
    if (material_params.x >= 0.0)
        clip(base_color.a - material_params.x);
    if (leaf_params.x > 0.5)
        base_color.rgb = autumn_leaf_color(sampled_color.rgb, input.world_position) * input.color.rgb * color_tint.rgb;
    return base_color;
}

// Alpha-tested geometry writes the same silhouette into the light's depth map.
void shadow_pixel(PixelInput input)
{
    sample_base_color(input);
}

float get_roughness(PixelInput input)
{
    const float4 sampled_color = roughness_texture.Sample(roughness_sampler, input.roughness_uv);
    float roughness = sampled_color.g * material_params.z;
    
    return saturate(roughness);
}

float4 pixel_main(PixelInput input, bool front_face : SV_IsFrontFace) : SV_TARGET
{
    const float4 base_color = sample_base_color(input);
    float3 normal = get_normal(input);
  //  float3 normal = normalize(input.normal);
    if (material_params.y > 0.5 && !front_face) normal = -normal;
    const float3 light_direction = normalize(light_direction_world.xyz);
    
    //directional light shadows
     const float lightVisibilityMul = directional_shadow_visibility(input.world_position);
   // return float4(lightVisibilityMul.xxx, 1.0);
    //end directional light shadows  
    const float material_roughness = get_roughness(input);
    const float shininess = lerp(128.0, 4.0, material_roughness);
    const float specular_str = .35;
   // const float3 direction = normalize(camera_position_world.xyz - world_position.xyz);
    const float3 view_direction = normalize(camera_position_world.xyz - input.world_position.xyz);
    const float3 reflected_light = reflect(-light_direction, normal);
    float specular = pow(saturate(dot(reflected_light, view_direction)), shininess) * specular_str * direct_light.a;
    
    //specular direct light
    //allow specular only when dot(normal, light_direction) > 0 and dot(normal, direction) > 0
    float light_dot = dot(normal, light_direction) > 0 ? 1 : 0;
    float view_dot = dot(normal, view_direction) > 0 ? 1 : 0;
    specular = specular * light_dot * view_dot;
    const float3 direct_specular_rgb = specular * direct_light.rgb * lightVisibilityMul;
    //end specular direct light
    
    //POINT
    ///point light specular
    float3 offset = point_position_world.xyz - input.world_position;
    float distance_squared = dot(offset, offset);
    float attenuation = 1.0 / max(distance_squared, 0.25);
    
    float3 point_light_direction = safe_normalize_distance(point_position_world.xyz, input.world_position);
    const float3 reflected_light_point = reflect(-point_light_direction, normal);
    float specular_point = pow(saturate(dot(reflected_light_point, view_direction)), shininess);

      
    //allow specular only when dot(normal, light_direction) > 0 and dot(normal, direction) > 0
    float point_light_dot = dot(normal, point_light_direction) > 0 ? 1 : 0;
    float point_view_dot = dot(normal, view_direction) > 0 ? 1 : 0;
    specular_point = specular_point * point_light_dot * point_view_dot;
    const float3 point_specular_rgb = point_light.rgb * point_light.a * attenuation * specular_point * specular_str;
    //end point light specular
    
    //diffuse point light
    const float diffuse_point_light = saturate(dot(normal, point_light_direction));
    
    //end diffuse point light
    //END POINT
    
    
    //SPOT CONE
    float3 offset_cone = spot_position_world.xyz - input.world_position;
    float distance_squared_cone = dot(offset_cone, offset_cone);
    float distance_attenuation_cone = 1.0 / max(distance_squared_cone, 0.25);
    
    
    float3 surface_to_cone_dir = safe_normalize_distance(spot_position_world.xyz, input.world_position);
    const float3 reflected_light_cone= reflect(-surface_to_cone_dir, normal);
    float specular_cone = pow(saturate(dot(reflected_light_cone, view_direction)), shininess);

    float3 beam_direction = normalize(spot_direction_world.xyz);
    float cone_cos = dot(beam_direction, -surface_to_cone_dir);
    float outer_cos = spot_cone.y; // cos(35°) ≈ 0.819
    float inner_cos = spot_cone.x; // cos(20°) ≈ 0.940

    float t = saturate((cone_cos - outer_cos) / (inner_cos - outer_cos));
    float cone_weight = t * t * (3.0 - 2.0 * t);
    float cone_attenuation = distance_attenuation_cone * cone_weight;
    if (spot_cone.w > 0.5)
    {
        const float range_fraction = sqrt(distance_squared_cone) / spot_cone.z;
        const float range_fade = saturate(1.0 - pow(range_fraction, 4.0));
        const float visibility = spot_cone.w < 1.5 ? spot_shadow_visibility(input.world_position) : 1.0;
        cone_attenuation *= range_fade * range_fade * visibility;
    }

    //allow specular only when dot(normal, light_direction) > 0 and dot(normal, direction) > 0
    float cone_light_dot = dot(normal, surface_to_cone_dir) > 0 ? 1 : 0;
    float cone_view_dot = dot(normal, view_direction) > 0 ? 1 : 0;
    specular_cone = specular_cone * cone_light_dot * cone_view_dot;
    const float3 cone_specular_rgb = spot_light.rgb * spot_light.a * cone_attenuation * specular_cone * specular_str;

    const float diffuse_cone_light = saturate(dot(normal, surface_to_cone_dir));
    //END SPOT CONE
    
    

    const float diffuse_direct_light = saturate(dot(normal, light_direction)) * lightVisibilityMul;
    const float3 lighting_direct = direct_light.rgb * direct_light.a * diffuse_direct_light;
    const float3 lighting_point = point_light.rgb * point_light.a * diffuse_point_light * attenuation;
    const float3 lighting_cone = spot_light.rgb * spot_light.a * diffuse_cone_light * cone_attenuation;
    const float3 lighting_all = ambient_light.rgb + lighting_direct + lighting_point + lighting_cone;
    const float3 specular_rgb = direct_specular_rgb + point_specular_rgb + cone_specular_rgb;
    const float4 result = float4((base_color.rgb * lighting_all) + specular_rgb, base_color.a);
    
    return result;
}
