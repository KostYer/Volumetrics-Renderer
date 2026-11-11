struct FullscreenVertexOutput
{
    float4 position : SV_POSITION;
    float2 uv       : TEXCOORD0;
};

FullscreenVertexOutput fullscreen_vertex(uint vertex_id : SV_VertexID)
{
    FullscreenVertexOutput output;

    // Three vertices: UVs (0,0), (2,0), (0,2).
    float2 uv = float2((vertex_id << 1) & 2, vertex_id & 2);

    output.position = float4(
        uv.x * 2.0f - 1.0f,
        1.0f - uv.y * 2.0f,
        0.0f,
        1.0f);

    output.uv = uv;
    return output;
}
