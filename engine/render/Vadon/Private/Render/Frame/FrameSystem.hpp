#ifndef VADON_PRIVATE_RENDER_FRAME_FRAMESYSTEM_HPP
#define VADON_PRIVATE_RENDER_FRAME_FRAMESYSTEM_HPP
#include <Vadon/Render/Frame/FrameSystem.hpp>
#include <Vadon/Private/Render/Frame/Graph.hpp>

#include <Vadon/Utilities/Container/ObjectPool/Pool.hpp>
namespace Vadon::Core
{
	class EngineCoreInterface;
}

namespace Vadon::Private::Render
{
	class FrameSystem final : public Vadon::Render::FrameSystem
	{
	public:
		FrameGraphHandle create_graph(const FrameGraphInfo& graph_info) override;
		bool is_graph_valid(FrameGraphHandle graph_handle) const override { return m_graph_pool.is_handle_valid(graph_handle); }

		void add_graph_resource(FrameGraphHandle graph_handle, const FrameResource& resource) override;
		void update_graph_buffer(FrameGraphHandle graph_handle, const FrameResourceID& resource_id, Vadon::Render::RHI::BufferHandle buffer) override;
		void update_graph_texture(FrameGraphHandle graph_handle, const FrameResourceID& resource_id, Vadon::Render::RHI::TextureHandle texture) override;
		FrameResource find_graph_resource(FrameGraphHandle graph_handle, const FrameResourceID& resource_id) const override;

		void add_graph_render_pass(FrameGraphHandle graph_handle, const RenderPass& render_pass) override;
		void add_graph_copy_pass(FrameGraphHandle graph_handle, const CopyPass& copy_pass) override;
		void add_graph_custom_pass(FrameGraphHandle graph_handle, const CustomPass& custom_pass) override;

		void execute_graph(FrameGraphHandle graph_handle, Vadon::Render::CommandBuffer& command_buffer) override;

		void remove_graph(FrameGraphHandle graph_handle) override;

		Vadon::Render::CommandBuffer* create_command_buffer() const override;
	private:
		FrameSystem(Vadon::Core::EngineCoreInterface& core);

		bool initialize();
		void shutdown();

		using FrameGraphPool = Vadon::Utilities::ObjectPool<Vadon::Render::FrameGraph, FrameGraph>;
		FrameGraphPool m_graph_pool;

		friend class RenderSystem;
	};
}
#endif