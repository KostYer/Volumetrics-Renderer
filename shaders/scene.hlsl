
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
    
    //allow specular only when dot(normal, light_direction) > 0 and dot(normal, direction) > 0
    float light_dot = dot(normal, light_direction) > 0 ? 1 : 0;
    float view_dot = dot(normal, view_direction) > 0 ? 1 : 0;
    specular = specular * light_dot * view_dot;
    
    const float3 specular_rgb = specular * direct_light.rgb;

    const float diffuse = saturate(dot(normal, light_direction));
    const float3 lighting = ambient_light.rgb + (direct_light.rgb * direct_light.a * diffuse);
    const float4 result = float4((input.color.rgb * color_tint.rgb * lighting) + specular_rgb, input.color.a * color_tint.a);
    
    return result;
}
