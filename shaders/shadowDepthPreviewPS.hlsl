Texture2D<float> shadow_depth : register(t0);
SamplerState depth_sampler : register(s1);

float4 shadow_depth_preview(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    const float depth = shadow_depth.Sample(depth_sampler, uv);
    // Raw normalized light depth: nearer is darker; untouched clear depth is white.
    return float4(depth, depth, depth, 1.0);
}
