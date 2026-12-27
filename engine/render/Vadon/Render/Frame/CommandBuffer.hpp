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
	struct SetRootBufferDescription;
}
namespace Vadon::Render
{
	struct ComputeCommand;
	struct DrawCommand;

	struct RenderPassCommand
	{
		std::span<const RHI::BufferHandle> input_buffers;
		std::span<const RHI::TextureHandle> input_textures;

		std::span<const RHI::TextureHandle> targets;
	};

	struct CopyPassCommand
	{
		std::span<const RHI::BufferHandle> source_buffers;
		std::span<const RHI::TextureHandle> source_textures;

		std::span<const RHI::BufferHandle> destination_buffers;
		std::span<const RHI::TextureHandle> destination_textures;
	};

	struct CommandDataHandle
	{
		uint32_t offset = 0;
		uint32_t size = 0;

		bool is_valid() const { return size > 0; }

		bool operator==(const CommandDataHandle& other) const { return (offset == other.offset) && (size == other.size); }
		bool operator!=(const CommandDataHandle& other) const { return (offset != other.offset) || (size != other.size); }
	};

	class CommandBuffer
	{
	public:
		virtual ~CommandBuffer() {}

		virtual CommandDataHandle allocate_data(const void* data, size_t size) = 0;

		virtual void compute_dispatch(const ComputeCommand& command) = 0;
		virtual void draw_command(const DrawCommand& command) = 0;

		virtual void begin_render_pass(const RenderPassCommand& pass) = 0;
		virtual void end_render_pass() = 0;

		virtual void set_root_buffer(const Vadon::Render::RHI::SetRootBufferDescription& description) = 0;

		virtual void begin_copy_pass(const CopyPassCommand& pass) = 0;
		virtual void end_copy_pass() = 0;

		// NOTE: adding data to the streamer can happen on the client side
		// The copy command is what needs to be delegated to the command buffer
		virtual void copy_streamed_data(RHI::StreamerHandle streamer_handle, RHI::StreamerCopyBatch copy_batch) = 0;

		// FIXME: this is not ideal!
		// Streamer frame should be ended right at the very end
		virtual void end_streamer_frame(RHI::StreamerHandle streamer_handle) = 0;

		virtual void clear_targets(std::span<const Vadon::Render::RHI::ClearTargetDescription> descriptions, std::span<const Vadon::Math::RectangleInt> rectangles) = 0;

		virtual void set_scissors(std::span<const ScissorRectangle> scissors) = 0;
		virtual void set_viewports(std::span<const Viewport> viewports) = 0;

		virtual void dispatch(Vadon::Render::RHI::CommandList& rhi_command_list) = 0;
		virtual void clear() = 0;
	};
}
#endif