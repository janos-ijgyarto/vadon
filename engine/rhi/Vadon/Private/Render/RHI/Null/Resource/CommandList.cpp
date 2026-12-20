#include <Vadon/Private/Render/RHI/Null/Resource/CommandList.hpp>

namespace Vadon::Private::Render::RHI::Null
{
	void CommandList::begin()
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::end()
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::begin_rendering(const RenderPassDescription& /*pass_description*/)
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::end_rendering() 
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::clear_targets(std::span<ClearTargetDescription> /*descriptions*/, std::span<Vadon::Math::RectangleInt> /*rectangles*/)
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::set_graphics_shader(GraphicsShaderHandle /*shader_handle*/) 
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::set_root_constants(const SetRootConstantsDescription& /*description*/) 
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::set_root_buffer(const SetRootBufferDescription& /*description*/)
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::set_index_buffer(BufferHandle /*buffer_handle*/, uint64_t /*offset*/, IndexType /*index_type*/) 
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::set_viewports(std::span<const Viewport> /*viewports*/)
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::set_scissors(std::span<const Vadon::Render::ScissorRectangle> /*scissor_rectangles*/) 
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::barrier(const BarrierDescription& /*description*/)
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::draw(const DrawDescription& /*description*/)
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::draw_indexed(const DrawIndexedDescription& /*description*/)
	{
		// TODO: anything?
		// Validate state, etc.
	}

	void CommandList::copy_streamed_data(StreamerHandle /*streamer_handle*/, StreamerCopyBatch /*copy_batch*/)
	{
		// TODO: anything?
		// Validate state, etc.
	}
}