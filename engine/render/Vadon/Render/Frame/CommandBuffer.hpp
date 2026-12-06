#ifndef VADON_RENDER_FRAME_COMMANDBUFFER_HPP
#define VADON_RENDER_FRAME_COMMANDBUFFER_HPP
#include <Vadon/Foundation/Utilities/UUID.hpp>
#include <Vadon/Math/Rectangle.hpp>

#include <Vadon/Render/Frame/State.hpp>
#include <Vadon/Render/RHI/Device/Streamer.hpp>

#include <span>
namespace Vadon::Core
{
	class EngineCoreInterface;
}
namespace Vadon::Render::RHI
{
	class CommandList;
	struct ClearTargetDescription;
}
namespace Vadon::Render
{
	struct ComputeCommand;
	struct DrawCommand;

	struct RenderPassCommand
	{
		std::span<RHI::BufferHandle> input_buffers;
		std::span<RHI::TextureHandle> input_textures;

		std::span<RHI::TextureHandle> targets;
	};

	struct CopyPassCommand
	{
		std::span<RHI::BufferHandle> source_buffers;
		std::span<RHI::TextureHandle> source_textures;

		std::span<RHI::BufferHandle> destination_buffers;
		std::span<RHI::TextureHandle> destination_textures;
	};

	struct CommandDataHandle
	{
		uint32_t offset = 0;
		uint32_t size = 0;

		bool is_valid() const { return size > 0; }

		bool operator==(const CommandDataHandle& other) const { return (offset == other.offset) && (size == other.size); }
		bool operator!=(const CommandDataHandle& other) const { return (offset != other.offset) || (size != other.size); }
	};

	using StreamerCopyBatch = uint32_t;

	struct StreamBufferDataCommand
	{
		RHI::StreamerHandle streamer;
		StreamerCopyBatch copy_batch;
		std::span<CommandDataHandle> data_chunks;
		uint32_t alignment;
		RHI::BufferHandle destination_buffer;
		uint64_t destination_offset;
	};

	class CommandBuffer
	{
	public:
		virtual CommandDataHandle allocate_data(const void* data, size_t size) = 0;

		virtual void compute_dispatch(const ComputeCommand& command) = 0;
		virtual void draw_command(const DrawCommand& command) = 0;

		virtual void begin_render_pass(const RenderPassCommand& pass) = 0;
		virtual void end_render_pass() = 0;

		virtual void begin_copy_pass(const CopyPassCommand& pass) = 0;
		virtual void end_copy_pass() = 0;

		virtual StreamerCopyBatch begin_copy_batch(RHI::StreamerHandle streamer_handle) = 0;
		virtual void stream_buffer_data(const StreamBufferDataCommand& command) = 0;
		virtual void copy_streamed_data(RHI::StreamerHandle streamer_handle, StreamerCopyBatch copy_batch) = 0;

		virtual void clear_targets(std::span<Vadon::Render::RHI::ClearTargetDescription> descriptions, std::span<Vadon::Math::RectangleInt> rectangles) = 0;

		virtual void set_scissors(std::span<ScissorRectangle> scissors) = 0;
		virtual void set_viewports(std::span<Viewport> viewports) = 0;

		virtual void dispatch(Vadon::Render::RHI::CommandList& rhi_command_list) = 0;
		virtual void clear() = 0;
	};
}
#endif