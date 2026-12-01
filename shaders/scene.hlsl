
struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR;
    float2 uv : TEXCOORD0;
    float2 roughness_uv : TEXCOORD1;
};

struct PixelInput
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float3 normal : NORMAL;
    float3 world_position : TEXCOORD0;
    float2 uv : TEXCOORD1;
    float2 roughness_uv : TEXCOORD2;
};

cbuffer DrawConstants : register(b0)
{
    float4 model_row0;
    float4 model_row1;
    float4 model_row2;
    float4 model_row3;
    float4 color_tint;
    float4 material_params;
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
    float4 spot_cone; // X = cos(inner half-angle), Y = cos(outer half-angle); ZW unused.
    float4 light_view_projection_row0;
    float4 light_view_projection_row1;
    float4 light_view_projection_row2;
    float4 light_view_projection_row3;
};

Texture2D<float> directional_shadow_map : register(t0);
SamplerComparisonState  shadow_point_sampler : register(s1);
Texture2D<float4> base_color_texture : register(t1);
SamplerState material_sampler : register(s2);

Texture2D<float4> roughness_texture : register(t3);
SamplerState roughness_sampler : register(s3);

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
    output.world_position = world_position.xyz;
    output.normal = float3(
        dot(model_row0.xyz, input.normal),
        dot(model_row1.xyz, input.normal),
        dot(model_row2.xyz, input.normal));
    return output;
}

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

float4 sample_base_color(PixelInput input)
{
    const float4 sampled_color = base_color_texture.Sample(material_sampler, input.uv);
    const float4 base_color = sampled_color * input.color * color_tint;
    if (material_params.x >= 0.0)
        clip(base_color.a - material_params.x);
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
    float3 normal = normalize(input.normal);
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
