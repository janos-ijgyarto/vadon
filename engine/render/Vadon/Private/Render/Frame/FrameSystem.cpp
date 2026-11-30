#include <Vadon/Private/Render/Frame/FrameSystem.hpp>

#include <Vadon/Core/CoreInterface.hpp>

#include <Vadon/Render/RHI/Resource/CommandList.hpp>

#include <Vadon/Private/Render/Frame/CommandBuffer.hpp>

#include <algorithm>

namespace Vadon::Private::Render
{
	FrameGraphHandle FrameSystem::create_graph(const FrameGraphInfo& graph_info)
	{
		FrameGraphHandle graph_handle;

		// TODO: find ways to parallelize!
		// For now, we just execute passes one after the other, but we use the pass metadata to track
		// what barriers, sync, etc. is needed

		// We also validate that all passes reference resources that were declared
		for (const Vadon::Render::RenderPass& current_pass : graph_info.passes)
		{
			for (const ::Vadon::Foundation::UUID& current_pass_res_id : current_pass.resources)
			{
				if (graph_info.find_resource(current_pass_res_id) == nullptr)
				{
					VADON_ERROR("Pass is using resource ID that is not in global resource list!");
					return graph_handle;
				}
			}

			for (const ::Vadon::Foundation::UUID& current_pass_target_id : current_pass.targets)
			{
				if (graph_info.find_resource(current_pass_target_id) == nullptr)
				{
					VADON_ERROR("Pass is using target ID that is not in global resource list!");
					return graph_handle;
				}
			}

			// TODO: also validate that it's not simultaneously using a pass as a target!
		}

		FrameGraphHandle new_graph_handle = m_graph_pool.add();
		FrameGraph& new_frame_graph = m_graph_pool.get(new_graph_handle);

		// Store the node data
		new_frame_graph.nodes.reserve(graph_info.passes.size());
		for (const Vadon::Render::RenderPass& current_pass : graph_info.passes)
		{
			new_frame_graph.nodes.emplace_back(FrameGraphNode{ current_pass });
		}

		new_frame_graph.resources = graph_info.resources;

		return new_graph_handle;
	}

	void FrameSystem::execute_graph(FrameGraphHandle graph_handle, Vadon::Render::RHI::CommandList& command_list)
	{
		const FrameGraph& frame_graph = m_graph_pool.get(graph_handle);

		Vadon::Render::CommandBuffer* command_buffer = new CommandBuffer(m_engine_core, command_list);

		std::vector<Vadon::Render::RHI::BufferHandle> input_buffers;
		std::vector<Vadon::Render::RHI::TextureHandle> input_textures;
		std::vector<Vadon::Render::RHI::TextureHandle> targets;

		for (const FrameGraphNode& current_node : frame_graph.nodes)
		{
			input_buffers.clear();
			input_textures.clear();
			targets.clear();

			for (const ::Vadon::Foundation::UUID& resource_uuid : current_node.pass.resources)
			{
				const Vadon::Render::FrameResource* current_resource = frame_graph.find_resource(resource_uuid);
				if (current_resource->is_valid() == true)
				{
					if (current_resource->buffer.is_valid() == true)
					{
						input_buffers.push_back(current_resource->buffer);
					}
					else
					{
						input_textures.push_back(current_resource->texture);
					}
				}
			}

			for (const ::Vadon::Foundation::UUID& target_uuid : current_node.pass.targets)
			{
				const Vadon::Render::FrameResource* current_target = frame_graph.find_resource(target_uuid);
				if (current_target->texture.is_valid() == true)
				{
					targets.push_back(current_target->texture);
				}
			}

			Vadon::Render::RenderPassCommand pass_command = {};
			pass_command.input_buffers = input_buffers;
			pass_command.input_textures = input_textures;
			pass_command.targets = targets;

			command_buffer->begin_render_pass(pass_command);

			current_node.pass.execution(*command_buffer);

			command_buffer->end_render_pass();
		}

		command_buffer->dispatch();
		command_buffer->clear();
	}

	void FrameSystem::remove_graph(FrameGraphHandle graph_handle)
	{
		m_graph_pool.remove(graph_handle);
	}

	FrameSystem::FrameSystem(Vadon::Core::EngineCoreInterface& core)
		: Vadon::Render::FrameSystem(core)
	{

	}

	bool FrameSystem::initialize()
	{
		// TODO: anything?
		return true;
	}

	void FrameSystem::shutdown()
	{
		// TODO: anything?
	}
}