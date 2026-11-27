Texture2D scene_texture : register(t0);
SamplerState scene_sampler : register(s0);

float4 desaturate_pixel(
    float4 position : SV_POSITION,
    float2 uv : TEXCOORD0) : SV_TARGET
{
    float4 color = scene_texture.Sample(scene_sampler, uv);

    float gray = dot(color.rgb, float3(0.2126f, 0.7152f, 0.0722f));

    return float4(gray, gray, gray, color.a);
}
