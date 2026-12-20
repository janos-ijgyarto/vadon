#ifndef VADON_RENDER_FRAME_FRAMESYSTEM_HPP
#define VADON_RENDER_FRAME_FRAMESYSTEM_HPP
#include <Vadon/Render/RenderModule.hpp>
#include <Vadon/Render/Frame/Graph.hpp>
#include <Vadon/Render/Frame/Pass.hpp>
namespace Vadon::Render::RHI
{
	class CommandList;
}
namespace Vadon::Render
{
	class FrameSystem : public RenderSystem<FrameSystem>
	{
	public:
		virtual FrameGraphHandle create_graph(const FrameGraphInfo& graph_info) = 0;
		virtual bool is_graph_valid(FrameGraphHandle graph_handle) const = 0;

		virtual void add_graph_resource(FrameGraphHandle graph_handle, const FrameResource& resource) = 0;
		virtual void update_graph_buffer(FrameGraphHandle graph_handle, const FrameResourceID& resource_id, Vadon::Render::RHI::BufferHandle buffer) = 0;
		virtual void update_graph_texture(FrameGraphHandle graph_handle, const FrameResourceID& resource_id, Vadon::Render::RHI::TextureHandle texture) = 0;
		virtual FrameResource find_graph_resource(FrameGraphHandle graph_handle, const FrameResourceID& resource_id) const = 0;

		virtual void add_graph_render_pass(FrameGraphHandle graph_handle, const RenderPass& render_pass) = 0;
		virtual void add_graph_copy_pass(FrameGraphHandle graph_handle, const CopyPass& copy_pass) = 0;
		virtual void add_graph_custom_pass(FrameGraphHandle graph_handle, const CustomPass& custom_pass) = 0;

		// NOTE: frame graph exists to help "fill up" command buffers, execute and present is delegated
		// FIXME: support multiple command lists, queues, etc?
		virtual void execute_graph(FrameGraphHandle graph_handle, CommandBuffer& command_buffer) = 0;

		virtual void remove_graph(FrameGraphHandle graph_handle) = 0;

		virtual CommandBuffer* create_command_buffer() const = 0;
	protected:
		FrameSystem(Core::EngineCoreInterface& core) 
			: System(core)
		{}
	};
}
#endif  