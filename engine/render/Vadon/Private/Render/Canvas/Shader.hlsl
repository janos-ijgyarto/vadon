#include "Vadon/Render/Utilities/Common.hlsl"

#ifndef MAX_LAYER_COUNT
#define MAX_LAYER_COUNT 4096
#endif

static const uint c_primitive_type_triangle = 0;
static const uint c_primitive_type_rectangle_fill = 1;
static const uint c_primitive_type_rectangle_outline = 2;
static const uint c_primitive_type_circle = 3;
static const uint c_primitive_type_sprite = 4;

static const uint c_layer_index_width = 8;
static const uint c_material_index_width = 16;

static const uint c_layer_index_mask = (1U << c_layer_index_width) - 1U;
static const uint c_material_index_mask = (1U << c_material_index_width) - 1U;

struct PrimitiveHeader
{
    uint info;
    uint textures[3];
};

struct PrimitiveInfo
{
    uint type;
    uint layer;
    uint material;
};

PrimitiveInfo create_primitive_info(PrimitiveHeader header)
{
    PrimitiveInfo info;
    info.type = header.info >> (c_layer_index_width + c_material_index_width);
    info.material = (header.info >> c_layer_index_width) & c_material_index_mask;
    info.layer = header.info & c_layer_index_mask;
    
    return info;
}

static const uint c_layer_view_agnostic = 1U << 0U;

struct LayerData
{
    float2 offset;
    float scale;
    uint flags;
};

static const uint c_sdf_flags_enabled = 1U << 0U;

struct SDF
{
    uint flags;
    float pixel_range;
    uint2 _padding;
};

struct RootConstants
{
    uint layer_buffer;
    uint material_buffer;
    uint default_sampler;
    uint primitive_buffer;
    uint primitive_base_offset;
    uint3 _padding;
};

ConstantBuffer<RootConstants> root_constants : register(b0, space0);

struct Camera
{
    float4x4 view_projection;
    float4x4 projection;
};

ConstantBuffer<Camera> camera : register(b1, space0);

struct CanvasLayers
{
    LayerData layers[MAX_LAYER_COUNT];
};

struct Material
{
    SDF sdf;
};

struct PS_INPUT
{
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    nointerpolation uint info : PRIMITIVE_INFO;
    nointerpolation uint texidx : TEX_INDEX;
};

#define PRIMITIVE_INDEX_DATA_OFFSET_WIDTH 24
#define PRIMITIVE_OFFSET_MASK ((1 << PRIMITIVE_INDEX_DATA_OFFSET_WIDTH) - 1)

struct PrimitiveVertex
{ 
    float2 position;
    float2 uv;
};

struct TrianglePrimitiveData
{
    PrimitiveVertex points[3];
    uint3 color;
    uint _padding;
};

struct PrimitiveRectangle
{
    float2 position;
    float2 size;
};

struct RectanglePrimitiveData
{
    PrimitiveRectangle dimensions;

    uint color;
    float thickness;
    float rotation;
    uint _padding;
};

struct CirclePrimitiveData
{
    float2 position;
    uint color;
    float radius;
    PrimitiveRectangle uv_dimensions;
};

struct SpritePrimitiveData
{
    uint color;
    float rotation;
    uint _padding[2];

    PrimitiveRectangle dimensions;
    PrimitiveRectangle uv_dimensions;
};

uint get_primitive_header_offset(uint index)
{
    return (index & PRIMITIVE_OFFSET_MASK) + root_constants.primitive_base_offset;
}

ByteAddressBuffer get_primitive_buffer()
{
    ByteAddressBuffer primitive_buffer = ResourceDescriptorHeap[root_constants.primitive_buffer];
    return primitive_buffer;
}

PrimitiveHeader get_primitive_header(uint index)
{
    ByteAddressBuffer primitive_buffer = get_primitive_buffer();
    return primitive_buffer.Load<PrimitiveHeader>(get_primitive_header_offset(index));
}

uint get_primitive_data_offset(uint index)
{
    return get_primitive_header_offset(index) + 16;
}

uint get_primitive_vertex_index(uint index)
{
    return (index >> PRIMITIVE_INDEX_DATA_OFFSET_WIDTH);
}

TrianglePrimitiveData unpack_triangle_data(uint vertex_index)
{
    const uint triangle_data_offset = get_primitive_data_offset(vertex_index);

    ByteAddressBuffer primitive_buffer = get_primitive_buffer();
    return primitive_buffer.Load<TrianglePrimitiveData>(triangle_data_offset);
}

void get_triangle_vertex(uint vertex_index, out PS_INPUT output)
{
    const TrianglePrimitiveData triangle_data = unpack_triangle_data(vertex_index);
    const uint triangle_vertex_index = get_primitive_vertex_index(vertex_index);
    
    output.pos = float4(triangle_data.points[triangle_vertex_index].position, 0, 1);
    output.col = decode_rgba_uint(triangle_data.color[triangle_vertex_index]);
    output.uv0 = float2(triangle_data.points[triangle_vertex_index].uv);
    output.uv1 = float2(0, 0);
    output.info = 0;
}

RectanglePrimitiveData unpack_rectangle_data(uint vertex_index)
{
    const uint rectangle_data_offset = get_primitive_data_offset(vertex_index);

    ByteAddressBuffer primitive_buffer = get_primitive_buffer();
    return primitive_buffer.Load<RectanglePrimitiveData>(rectangle_data_offset);
}

CirclePrimitiveData unpack_circle_data(uint vertex_index)
{
    const uint circle_data_offset = get_primitive_data_offset(vertex_index);
    
    ByteAddressBuffer primitive_buffer = get_primitive_buffer();
    return primitive_buffer.Load<CirclePrimitiveData>(circle_data_offset);
}

SpritePrimitiveData unpack_sprite_data(uint vertex_index)
{
    const uint sprite_data_offset = get_primitive_data_offset(vertex_index);
    
    ByteAddressBuffer primitive_buffer = get_primitive_buffer();
    return primitive_buffer.Load<SpritePrimitiveData>(sprite_data_offset);
}

static const float2 c_rectangle_offsets[] = { float2(-1, 1), float2(1, 1), float2(-1, -1), float2(1, -1) };
static const float2 c_rectangle_uv_offsets[] = { float2(0, 0), float2(1, 0), float2(0, 1), float2(1, 1) };

void get_rectangle_fill_vertex(uint vertex_index, out PS_INPUT output)
{
    const RectanglePrimitiveData rectangle_data = unpack_rectangle_data(vertex_index);
    const uint corner_index = get_primitive_vertex_index(vertex_index);
    
    // TODO: add logic so sprites can also be rotated, mirrored, etc.
    const float2 corner_position = rectangle_data.dimensions.position + rotate_2d_vector((rectangle_data.dimensions.size * 0.5f * c_rectangle_offsets[corner_index]), rectangle_data.rotation);
    
    output.pos = float4(corner_position, 0, 1);
    output.col = decode_rgba_uint(rectangle_data.color);
    output.uv0 = float2(0, 0);
    output.uv1 = float2(0, 0);
    output.info = 0;
}

static const float2 c_rectangle_thickness_offsets[] = { float2(0, 0), float2(0, 0), float2(0, 0), float2(0, 0), float2(1, -1), float2(-1, -1), float2(1, 1), float2(-1, 1) };

void get_rectangle_outline_vertex(uint vertex_index, out PS_INPUT output)
{
    const RectanglePrimitiveData rectangle_data = unpack_rectangle_data(vertex_index);
    const uint corner_index = get_primitive_vertex_index(vertex_index);
    
    float2 corner_position = rectangle_data.dimensions.position + rotate_2d_vector((rectangle_data.dimensions.size * 0.5f * c_rectangle_offsets[corner_index % 4]), rectangle_data.rotation);
    corner_position += c_rectangle_thickness_offsets[corner_index] * rectangle_data.thickness;
    
    output.pos = float4(corner_position, 0, 1);
    output.col = decode_rgba_uint(rectangle_data.color);
    output.uv0 = float2(0, 0);
    output.uv1 = float2(0, 0);
    output.info = 0;
}

void get_sprite_vertex(uint vertex_index, out PS_INPUT output)
{
    const SpritePrimitiveData sprite_data = unpack_sprite_data(vertex_index);
    const uint corner_index = get_primitive_vertex_index(vertex_index);
    
    // TODO: add logic so sprites can also be rotated, mirrored, etc.
    const float2 corner_position = sprite_data.dimensions.position + rotate_2d_vector((sprite_data.dimensions.size * 0.5f * c_rectangle_offsets[corner_index]), sprite_data.rotation);
    const float2 corner_uv = sprite_data.uv_dimensions.position + (sprite_data.uv_dimensions.size * c_rectangle_uv_offsets[corner_index]);
    
    output.pos = float4(corner_position, 0, 1);
    output.col = decode_rgba_uint(sprite_data.color);
    output.uv0 = corner_uv;
    output.uv1 = float2(0, 0);
    output.info = 0;
}

void get_circle_vertex(uint vertex_index, out PS_INPUT output)
{
    // NOTE: essentially same as sprite, but we need to compute the corners from circle params
    const CirclePrimitiveData circle_data = unpack_circle_data(vertex_index);
    const uint corner_index = get_primitive_vertex_index(vertex_index);
    
     // TODO: add logic so sprites can also be rotated, mirrored, etc.
    const float2 corner_position = circle_data.position + (circle_data.radius * c_rectangle_offsets[corner_index]);
    const float2 corner_uv = circle_data.uv_dimensions.position + (circle_data.uv_dimensions.size * c_rectangle_uv_offsets[corner_index]);
    
    output.pos = float4(corner_position, 0, 1);
    output.col = decode_rgba_uint(circle_data.color);
    output.uv0 = corner_uv;
    output.uv1 = c_rectangle_uv_offsets[corner_index]; // Use uv1 to determine where we are in the quad
    output.info = 0;
}

PS_INPUT vs_main(uint vertex_index : SV_VertexID)
{    
    PS_INPUT output;
    PrimitiveHeader primitive_header = get_primitive_header(vertex_index);
    
    const PrimitiveInfo primitive_info = create_primitive_info(primitive_header);
    
    switch (primitive_info.type)
    {
        case c_primitive_type_triangle:
            get_triangle_vertex(vertex_index, output);
            break;
        case c_primitive_type_rectangle_fill:
            get_rectangle_fill_vertex(vertex_index, output);
            break;
        case c_primitive_type_rectangle_outline:
            get_rectangle_outline_vertex(vertex_index, output);
            break;
        case c_primitive_type_circle:
            get_circle_vertex(vertex_index, output);
            break;
        case c_primitive_type_sprite:
            get_sprite_vertex(vertex_index, output);
            break;
        default:
            {
                output.pos = float4(0, 0, 0, 1);
                output.col = float4(0, 0, 0, 0);
                output.uv0 = float2(0, 0);
                output.uv1 = float2(0, 0);
            }
            break;
    }
    
    ConstantBuffer<CanvasLayers> layers_cbuffer = ResourceDescriptorHeap[root_constants.layer_buffer];
    const LayerData layer_data = layers_cbuffer.layers[primitive_info.layer];
    
    output.pos.xy += layer_data.offset;
    output.pos.xy *= layer_data.scale;
    if(layer_data.flags & c_layer_view_agnostic)
    {
        output.pos.xy = mul(output.pos, camera.projection).xy;
    }
    else
    {
        output.pos.xy = mul(output.pos, camera.view_projection).xy;
    }
    output.info = primitive_header.info;
    output.texidx = primitive_header.textures[0];
    return output;
}

// Based on msdfgen README
float sdf_median(float r, float g, float b)
{
    return max(min(r, g), min(max(r, g), b));
}

float screen_px_range(PS_INPUT input, Material material)
{
    Texture2D sdf_texture = ResourceDescriptorHeap[input.texidx];
    uint tex_width, tex_height;
    sdf_texture.GetDimensions(tex_width, tex_height);

    float2 unit_range = float2(material.sdf.pixel_range, material.sdf.pixel_range) / float2(tex_width, tex_height);
    float2 screen_tex_size = float2(1.0, 1.0) + fwidth(input.uv0);
    
    return max(0.5 * dot(unit_range, screen_tex_size), 1.0);
}

float4 get_sdf_color(PS_INPUT input, Material material)
{
    Texture2D sdf_texture = ResourceDescriptorHeap[input.texidx];
    SamplerState default_sampler = SamplerDescriptorHeap[root_constants.default_sampler];

    float3 msd = sdf_texture.Sample(default_sampler, input.uv0).rgb;    
    float sd = sdf_median(msd.r, msd.g, msd.b);
    
    float screen_px_distance = screen_px_range(input, material) * (sd - 0.5);
    float opacity = clamp(screen_px_distance + 0.5, 0.0, 1.0);
    return lerp(float4(0, 0, 0, 0), input.col, opacity);
}

float4 ps_main(PS_INPUT input) : SV_Target
{
    PrimitiveHeader primitive_header;
    primitive_header.info = input.info;
    primitive_header.textures[0] = input.texidx;
    
    const PrimitiveInfo primitive_info = create_primitive_info(primitive_header);
    
    if (primitive_info.type == c_primitive_type_circle)
    {
        const float2 center_distance = input.uv1 - float2(0.5f, 0.5f);
        if (dot(center_distance, center_distance) > 0.25f)
        {
            discard;
        }
    }
    
    Texture2D texture = ResourceDescriptorHeap[input.texidx];
    SamplerState default_sampler = SamplerDescriptorHeap[root_constants.default_sampler];

    StructuredBuffer<Material> material_buffer = ResourceDescriptorHeap[root_constants.material_buffer];
    const Material material = material_buffer[primitive_info.material];
    
    float4 result = (material.sdf.flags & c_sdf_flags_enabled) ? get_sdf_color(input, material) : (input.col * texture.Sample(default_sampler, input.uv0.xy));
    
    // Discard pixel if alpha is under certain value
    // FIXME: should be configurable?
    if (result.a < 0.01f)
    {
        discard;
    }
    
    return result;
}