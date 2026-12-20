struct RootConstants
{
    uint texture_index;
    uint sampler_index;
    uint vertex_buffer;
    uint vertex_offset;
};

ConstantBuffer<RootConstants> root_constants : register(b0, space0);

struct VertexConstants
{
    float4x4 ProjectionMatrix;
};

ConstantBuffer<VertexConstants> vertex_constants : register(b1, space0);

struct VertexData
{
    float2 position;
    float4 color;
    float2 uv;
};

struct PS_INPUT
{
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 uv : TEXCOORD0;
};

VertexData get_vertex_data(uint vertex_index)
{
    ByteAddressBuffer vertex_buffer = ResourceDescriptorHeap[root_constants.vertex_buffer];
    return vertex_buffer.Load<VertexData>(root_constants.vertex_offset + vertex_index);   
}

PS_INPUT vs_main(uint vertex_index : SV_VertexID)
{
    VertexData input_vertex = get_vertex_data(vertex_index);

    PS_INPUT output;
    output.pos = mul(vertex_constants.ProjectionMatrix, float4(input_vertex.position.xy, 0.f, 1.f));
    output.col = input_vertex.color;
    output.uv = input_vertex.uv;
    return output;
}
            
float4 ps_main(PS_INPUT input) : SV_Target
{
    Texture2D texture = ResourceDescriptorHeap[root_constants.texture_index];
    SamplerState sampler = SamplerDescriptorHeap[root_constants.sampler_index];

    float4 out_col = input.col * texture.Sample(sampler, input.uv);
    return out_col;
}