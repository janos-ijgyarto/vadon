#ifndef VADON_RENDER_RHI_RESOURCE_COMMANDLIST_HPP
#define VADON_RENDER_RHI_RESOURCE_COMMANDLIST_HPP
#include <Vadon/Math/Color.hpp>

#include <Vadon/Render/Frame/State.hpp>

#include <Vadon/Render/RHI/Device/Barrier.hpp>
#include <Vadon/Render/RHI/Device/Streamer.hpp>
namespace Vadon::Render::RHI
{
	VADON_DECLARE_TYPED_POOL_HANDLE(CommandAllocator, CommandAllocatorHandle);

	enum class RenderPassLoadOperation
	{
		LOAD,
		CLEAR
	};

	enum class RenderPassStoreOperation
	{
		STORE,
		DISCARD,
		NONE
	};

	// FIXME: in NRI this is a union, should we treat the values as mutually exclusive?
	struct RenderTargetClearValue
	{
		Vadon::Math::ColorRGBA color;
		float depth;
		uint8_t stencil;
	};

	struct RenderPassTarget
	{
		TextureHandle texture;
		RenderTargetClearValue clear_value;
		RenderPassLoadOperation load_op;
		RenderPassStoreOperation store_op;
		// TODO: multisample resolve
	};

	struct RenderPassDescription
	{
		std::span<RenderPassTarget> targets;
		RenderPassTarget depth;
		RenderPassTarget stencil;
	};

	struct ClearTargetDescription
	{
		RenderTargetClearValue value;
		PlaneFlags planes = PlaneFlags::ALL;
		uint8_t target_index;
	};

	using Viewport = Vadon::Render::Viewport;
	using ScissorRectangle = Vadon::Render::ScissorRectangle;

	struct DrawDescription
	{
		uint32_t vertex_count;
		uint32_t instance_count;
		uint32_t base_vertex;
		uint32_t base_instance;
	};

	struct DrawIndexedDescription
	{
		uint32_t index_count;
		uint32_t instance_count;
		uint32_t base_index;
		int32_t base_vertex;
		uint32_t base_instance;
	};

	struct SetRootConstantsDescription 
	{
		uint32_t root_constant_index;
		const void* data;
		uint32_t size;
		uint32_t offset;
	};

	struct SetRootBufferDescription
	{
		BufferHandle buffer;
		uint32_t root_index;
		BufferUsage usage;
		uint32_t offset;
	};

	class CommandList
	{
	public:
		// NOTE: this is for the command list itself (reuse, etc.)
		virtual void begin() = 0;
		virtual void end() = 0;

		// NOTE: this is built around the "render pass" paradigm, but essentially we just set RTs and DS and do all draws in between
		// Have to alternate between this and compute dispatches where relevant
		virtual void begin_rendering(const RenderPassDescription& pass_description) = 0;
		virtual void end_rendering() = 0;

		virtual void clear_targets(std::span<ClearTargetDescription> descriptions, std::span<Vadon::Math::RectangleInt> rectangles) = 0;

		virtual void set_graphics_shader(GraphicsShaderHandle shader_handle) = 0;
		virtual void set_root_constants(const SetRootConstantsDescription& description) = 0;
		virtual void set_root_buffer(const SetRootBufferDescription& description) = 0;
		// TODO: texture equivalent?
		
		virtual void set_index_buffer(BufferHandle buffer_handle, uint64_t offset, IndexType index_type) = 0;

		virtual void set_viewports(std::span<const Viewport> viewports) = 0;
		virtual void set_scissors(std::span<const ScissorRectangle> scissor_rectangles) = 0;

		virtual void barrier(const BarrierDescription& description) = 0;

		virtual void draw(const DrawDescription& description) = 0;
		virtual void draw_indexed(const DrawIndexedDescription& description) = 0;

		virtual void copy_streamed_data(StreamerHandle streamer_handle, StreamerCopyBatch copy_batch) = 0;
	};

	VADON_DECLARE_TYPED_POOL_HANDLE(CommandList, CommandListHandle);
}
#endif