
struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR;
};

struct PixelInput
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float3 normal : NORMAL;
    float3 world_position : TEXCOORD0;
};

cbuffer DrawConstants : register(b0)
{
    float4 model_row0;
    float4 model_row1;
    float4 model_row2;
    float4 model_row3;
    float4 color_tint;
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

float4 pixel_main(PixelInput input) : SV_TARGET
{
    const float3 normal = normalize(input.normal);
    const float3 light_direction = normalize(light_direction_world.xyz);
    
    const float shininess = 32;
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
    const float3 direct_specular_rgb = specular * direct_light.rgb;
    //end specular direct light
    
    ///point light specular
    float3 offset  = point_position_world.xyz - input.world_position;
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

    const float diffuse_direct_light = saturate(dot(normal, light_direction));
    const float3 lighting_direct = direct_light.rgb * direct_light.a * diffuse_direct_light;
    const float3 lighting_point = point_light.rgb * point_light.a * diffuse_point_light * attenuation;
    const float3 lighting_all =  ambient_light.rgb + lighting_direct + lighting_point;
    const float4 result = float4((input.color.rgb * color_tint.rgb * lighting_all) + direct_specular_rgb + point_specular_rgb, input.color.a * color_tint.a);
    
    return result;
}
