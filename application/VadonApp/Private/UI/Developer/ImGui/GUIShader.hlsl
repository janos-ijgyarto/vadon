// FIXME: find way to allow shaders to include each other between
// the engine modules, then deduplicate via Common.hlsl
float4 decode_rgba_uint(uint color_uint)
{
    float4 color;
    const float norm = 1.0f / 255.0f;
    color.r = ((float) (color_uint & 0xFF)) * norm;
    color.g = ((float) ((color_uint >> 8) & 0xFF)) * norm;
    color.b = ((float) ((color_uint >> 16) & 0xFF)) * norm;
    color.a = ((float) ((color_uint >> 24) & 0xFF)) * norm;
    
    return color;
}

struct RootConstants
{
    uint texture_index;
    uint sampler_index;
    uint vertex_buffer;
    uint vertex_offset;
    float inv_display_width;
    float inv_display_height;
    uint2 _padding;
};

ConstantBuffer<RootConstants> root_constants : register(b0, space0);

struct VertexData
{
    float2 position;
    float2 uv;
    uint color;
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
    return vertex_buffer.Load<VertexData>(root_constants.vertex_offset + (vertex_index * sizeof(VertexData)));   
}

#define CONVERT_UV_TO_CLIP(uv) (uv * float2(2, -2) + float2(-1, 1))

PS_INPUT vs_main(uint vertex_index : SV_VertexID)
{
    VertexData input_vertex = get_vertex_data(vertex_index);
    
    float2 pos = input_vertex.position * float2(root_constants.inv_display_width, root_constants.inv_display_height);
    pos = CONVERT_UV_TO_CLIP(pos);

    // TODO: HDR scale, gamma, etc?
    
    PS_INPUT output;
    output.pos = float4(pos, 0.f, 1.f);
    output.col = decode_rgba_uint(input_vertex.color);
    output.uv = input_vertex.uv;
    return output;
}
            
float4 ps_main(PS_INPUT input) : SV_Target
{
    Texture2D gui_texture = ResourceDescriptorHeap[root_constants.texture_index];
    SamplerState gui_sampler = SamplerDescriptorHeap[root_constants.sampler_index];

    float4 out_col = input.col * gui_texture.Sample(gui_sampler, input.uv);
    return out_col;
}