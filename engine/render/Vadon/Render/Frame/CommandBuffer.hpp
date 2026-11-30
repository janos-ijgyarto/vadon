#ifndef VADON_RENDER_FRAME_COMMANDBUFFER_HPP
#define VADON_RENDER_FRAME_COMMANDBUFFER_HPP
#include <Vadon/Foundation/Utilities/UUID.hpp>
#include <Vadon/Math/Rectangle.hpp>

#include <Vadon/Render/Frame/State.hpp>
#include <Vadon/Render/RHI/Resource/Buffer.hpp>
#include <Vadon/Render/RHI/Resource/Texture.hpp>

#include <span>
namespace Vadon::Core
{
	class EngineCoreInterface;
}
namespace Vadon::Render::RHI
{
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
		virtual CommandDataHandle allocate_data(const void* data, size_t size) = 0;

		virtual void compute_dispatch(const ComputeCommand& command) = 0;
		virtual void draw_command(const DrawCommand& command) = 0;

		virtual void begin_render_pass(const RenderPassCommand& pass) = 0;
		virtual void end_render_pass() = 0;

		virtual void clear_targets(std::span<Vadon::Render::RHI::ClearTargetDescription> descriptions, std::span<Vadon::Math::RectangleInt> rectangles) = 0;

		virtual void set_scissors(std::span<ScissorRectangle> scissors) = 0;
		virtual void set_viewports(std::span<Viewport> viewports) = 0;

		virtual void dispatch() = 0;
		virtual void clear() = 0;
	};
}
#endif