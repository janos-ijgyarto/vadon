#ifndef VADON_RENDER_FRAME_DRAW_HPP
#define VADON_RENDER_FRAME_DRAW_HPP
#include <Vadon/Render/Frame/CommandBuffer.hpp>
#include <Vadon/Render/RHI/Resource/Shader.hpp>
namespace Vadon::Render
{
	struct DrawIndexBuffer
	{
		RHI::IndexType type = RHI::IndexType::UINT16;
		RHI::BufferHandle buffer;
		uint64_t offset = 0;

		bool operator==(const DrawIndexBuffer& other) const
		{
			return (type == other.type) && (buffer == other.buffer) && (offset == other.offset);
		}

		bool operator!=(const DrawIndexBuffer& other) const
		{
			return (type != other.type) || (buffer != other.buffer) || (offset != other.offset);
		}
	};

	struct DrawCommand
	{
		uint32_t vertex_count;
		uint32_t index_count;
		uint32_t instance_count;
		uint32_t base_index;
		uint32_t base_vertex;
		uint32_t base_instance;

		RHI::GraphicsShaderHandle shader;

		RHI::BufferHandle vertex_buffer; // TODO: allow multiple vbuffers!
		DrawIndexBuffer index_buffer;

		CommandDataHandle root_constants;
	};
}
#endif