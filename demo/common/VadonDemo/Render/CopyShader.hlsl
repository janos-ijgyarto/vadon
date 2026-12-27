struct RootConstants
{
    uint texture_index;
    uint sampler_index;
    uint2 _padding;
};

ConstantBuffer<RootConstants> root_constants : register(b0, space0);

struct VS_OUTPUT
{
    float4 screen_position : SV_POSITION;
    float2 uv : UV;
};

VS_OUTPUT vs_main(uint vertex_id : SV_VertexID)
{
    VS_OUTPUT output;

    // Generate triangle that fills screen using vertex ID
    output.uv = float2((vertex_id << 1) & 2, vertex_id & 2);
    
    float2 screen_position = (output.uv * float2(2, -2)) + float2(-1, 1);
    output.screen_position = float4(screen_position, 0, 1);

    return output;
}

#define PS_INPUT VS_OUTPUT

float4 ps_main(PS_INPUT input) : SV_Target
{
    Texture2D source_texture = ResourceDescriptorHeap[root_constants.texture_index];
    SamplerState source_sampler = SamplerDescriptorHeap[root_constants.sampler_index];

    return source_texture.Sample(source_sampler, input.uv);
}