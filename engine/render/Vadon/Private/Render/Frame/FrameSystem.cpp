#include <Vadon/Private/Render/Frame/FrameSystem.hpp>

#include <Vadon/Core/CoreInterface.hpp>

#include <Vadon/Render/RHI/Resource/CommandList.hpp>

#include <Vadon/Private/Render/Frame/CommandBuffer.hpp>

#include <algorithm>

namespace 
{
	bool is_new_frame_graph_node_valid(const Vadon::Private::Render::FrameGraph& graph, const ::Vadon::Foundation::UUID new_node_uuid, const ::Vadon::Foundation::UUID parent_uuid)
	{
		if (graph.nodes.empty() == false)
		{
			if (graph.find_node(new_node_uuid) != nullptr)
			{
				return false;
			}

			if (graph.find_node(parent_uuid) == nullptr)
			{
				return false;
			}
		}
		else
		{
			if (parent_uuid.is_valid() == true)
			{
				return false;
			}
		}

		return new_node_uuid.is_valid();
	}

	void execute_frame_graph_node_recursive(const Vadon::Private::Render::FrameGraph& graph, Vadon::Private::Render::FrameGraphNode* node, Vadon::Render::CommandBuffer& command_buffer)
	{
		node->execute(graph, command_buffer);

		for (Vadon::Private::Render::FrameGraphNode* current_child : node->children)
		{
			execute_frame_graph_node_recursive(graph, current_child, command_buffer);
		}
	}
}

namespace Vadon::Private::Render
{
	void RenderPassNode::execute(const FrameGraph& graph, Vadon::Render::CommandBuffer& command_buffer)
	{
		std::vector<Vadon::Render::RHI::BufferHandle> input_buffers;
		std::vector<Vadon::Render::RHI::TextureHandle> input_textures;
		std::vector<Vadon::Render::RHI::TextureHandle> targets;

		for (const ::Vadon::Foundation::UUID& resource_uuid : pass.resources)
		{
			const Vadon::Render::FrameResource* current_resource = graph.find_resource(resource_uuid);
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

		for (const ::Vadon::Foundation::UUID& target_uuid : pass.targets)
		{
			const Vadon::Render::FrameResource* current_target = graph.find_resource(target_uuid);
			if (current_target->texture.is_valid() == true)
			{
				targets.push_back(current_target->texture);
			}
		}

		Vadon::Render::RenderPassCommand pass_command = {};
		pass_command.input_buffers = input_buffers;
		pass_command.input_textures = input_textures;
		pass_command.targets = targets;

		command_buffer.begin_render_pass(pass_command);

		pass.execution(command_buffer);

		command_buffer.end_render_pass();
	}

	void CopyPassNode::execute(const FrameGraph& graph, Vadon::Render::CommandBuffer& command_buffer)
	{
		std::vector<Vadon::Render::RHI::BufferHandle> source_buffers;
		std::vector<Vadon::Render::RHI::TextureHandle> source_textures;

		for (const FrameResourceID& source_uuid : pass.sources)
		{
			const Vadon::Render::FrameResource* current_source = graph.find_resource(source_uuid);
			if (current_source->is_valid() == true)
			{
				if (current_source->buffer.is_valid() == true)
				{
					source_buffers.push_back(current_source->buffer);
				}
				else
				{
					source_textures.push_back(current_source->texture);
				}
			}
		}

		std::vector<Vadon::Render::RHI::BufferHandle> destination_buffers;
		std::vector<Vadon::Render::RHI::TextureHandle> destination_textures;

		for (const FrameResourceID& destination_uuid : pass.destinations)
		{
			const Vadon::Render::FrameResource* current_destination = graph.find_resource(destination_uuid);
			if (current_destination->is_valid() == true)
			{
				if (current_destination->buffer.is_valid() == true)
				{
					destination_buffers.push_back(current_destination->buffer);
				}
				else
				{
					destination_textures.push_back(current_destination->texture);
				}
			}
		}

		CopyPassCommand pass_command = {};
		pass_command.source_buffers = source_buffers;
		pass_command.source_textures = source_textures;
		pass_command.destination_buffers = destination_buffers;
		pass_command.destination_textures = destination_textures;

		command_buffer.begin_copy_pass(pass_command);

		pass.execution(command_buffer);

		command_buffer.end_copy_pass();
	}

	void CustomPassNode::execute(const FrameGraph& /*graph*/, Vadon::Render::CommandBuffer& command_buffer)
	{
		pass.execution(command_buffer);
	}

	FrameGraphHandle FrameSystem::create_graph(const FrameGraphInfo& graph_info)
	{
		FrameGraphHandle graph_handle;

		FrameGraphHandle new_graph_handle = m_graph_pool.add();
		FrameGraph& new_frame_graph = m_graph_pool.get(new_graph_handle);

		new_frame_graph.info = graph_info;

		return new_graph_handle;
	}

	void FrameSystem::add_graph_resource(FrameGraphHandle graph_handle, const FrameResource& resource)
	{
		FrameGraph& frame_graph = m_graph_pool.get(graph_handle);
		if (frame_graph.find_resource(resource.uuid) != nullptr)
		{
			VADON_ERROR("Resource already added!");
			return;
		}

		frame_graph.resources.push_back(resource);
	}

	void FrameSystem::update_graph_buffer(FrameGraphHandle graph_handle, const FrameResourceID& resource_id, Vadon::Render::RHI::BufferHandle buffer)
	{
		FrameGraph& frame_graph = m_graph_pool.get(graph_handle);
		FrameResource* frame_resource = frame_graph.find_resource(resource_id);
		if (frame_resource == nullptr)
		{
			VADON_ERROR("Cannot find resource!");
			return;
		}

		if (frame_resource->texture.is_valid() == true)
		{
			VADON_ERROR("Mismatch in resource type!");
			return;
		}

		frame_resource->buffer = buffer;
	}

	void FrameSystem::update_graph_texture(FrameGraphHandle graph_handle, const FrameResourceID& resource_id, Vadon::Render::RHI::TextureHandle texture)
	{
		FrameGraph& frame_graph = m_graph_pool.get(graph_handle);
		FrameResource* frame_resource = frame_graph.find_resource(resource_id);
		if (frame_resource == nullptr)
		{
			VADON_ERROR("Cannot find resource!");
			return;
		}

		if (frame_resource->buffer.is_valid() == true)
		{
			VADON_ERROR("Mismatch in resource type!");
			return;
		}

		frame_resource->texture = texture;
	}

	FrameResource FrameSystem::find_graph_resource(FrameGraphHandle graph_handle, const FrameResourceID& resource_id) const
	{
		const FrameGraph& frame_graph = m_graph_pool.get(graph_handle);

		const FrameResource* resource = frame_graph.find_resource(resource_id);
		if (resource != nullptr)
		{
			return *resource;
		}

		return FrameResource();
	}

	void FrameSystem::add_graph_render_pass(FrameGraphHandle graph_handle, const RenderPass& render_pass)
	{
		FrameGraph& frame_graph = m_graph_pool.get(graph_handle);

		// First check if the node can be added
		if (is_new_frame_graph_node_valid(frame_graph, render_pass.uuid, render_pass.parent_uuid) == false)
		{
			VADON_ERROR("Invalid pass data!");
			return;
		}

		// Ensure the referenced resources are valid
		for (const ::Vadon::Foundation::UUID& current_pass_res_id : render_pass.resources)
		{
			if (frame_graph.find_resource(current_pass_res_id) == nullptr)
			{
				VADON_ERROR("Pass is using resource ID that is not in global resource list!");
				return;
			}
		}

		for (const ::Vadon::Foundation::UUID& current_pass_target_id : render_pass.targets)
		{
			if (frame_graph.find_resource(current_pass_target_id) == nullptr)
			{
				VADON_ERROR("Pass is using target ID that is not in global resource list!");
				return;
			}
		}

		// TODO: also validate that it's not simultaneously using a source as a target!

		RenderPassNode* new_node = new RenderPassNode();
		new_node->pass = render_pass;

		if (render_pass.parent_uuid.is_valid() == true)
		{
			FrameGraphNode* parent_node = frame_graph.find_node(render_pass.parent_uuid);
			parent_node->children.push_back(new_node);
		}

		frame_graph.nodes.push_back(new_node);
	}

	void FrameSystem::add_graph_copy_pass(FrameGraphHandle graph_handle, const CopyPass& copy_pass)
	{
		FrameGraph& frame_graph = m_graph_pool.get(graph_handle);

		// First check if the node can be added
		if (is_new_frame_graph_node_valid(frame_graph, copy_pass.uuid, copy_pass.parent_uuid) == false)
		{
			VADON_ERROR("Invalid pass data!");
			return;
		}

		// Ensure the referenced resources are valid
		for (const ::Vadon::Foundation::UUID& current_source_id : copy_pass.sources)
		{
			if (frame_graph.find_resource(current_source_id) == nullptr)
			{
				VADON_ERROR("Pass is using source ID that is not in global resource list!");
				return;
			}
		}

		for (const ::Vadon::Foundation::UUID& current_destination_id : copy_pass.destinations)
		{
			if (frame_graph.find_resource(current_destination_id) == nullptr)
			{
				VADON_ERROR("Pass is using destination ID that is not in global resource list!");
				return;
			}
		}

		// TODO: also validate that it's not simultaneously using a source as a destination!
		
		CopyPassNode* new_node = new CopyPassNode();
		new_node->pass = copy_pass;

		if (copy_pass.parent_uuid.is_valid() == true)
		{
			FrameGraphNode* parent_node = frame_graph.find_node(copy_pass.parent_uuid);
			parent_node->children.push_back(new_node);
		}

		frame_graph.nodes.push_back(new_node);
	}

	void FrameSystem::add_graph_custom_pass(FrameGraphHandle graph_handle, const CustomPass& custom_pass)
	{
		FrameGraph& frame_graph = m_graph_pool.get(graph_handle);

		// First check if the node can be added
		if (is_new_frame_graph_node_valid(frame_graph, custom_pass.uuid, custom_pass.parent_uuid) == false)
		{
			VADON_ERROR("Invalid pass data!");
			return;
		}

		CustomPassNode* new_node = new CustomPassNode();
		new_node->pass = custom_pass;

		if (custom_pass.parent_uuid.is_valid() == true)
		{
			FrameGraphNode* parent_node = frame_graph.find_node(custom_pass.parent_uuid);
			parent_node->children.push_back(new_node);
		}

		frame_graph.nodes.push_back(new_node);
	}

	void FrameSystem::execute_graph(FrameGraphHandle graph_handle, Vadon::Render::CommandBuffer& command_buffer)
	{
		const FrameGraph& frame_graph = m_graph_pool.get(graph_handle);

		if (frame_graph.nodes.empty() == true)
		{
			return;
		}

		FrameGraphNode* root_node = frame_graph.nodes.front();
		execute_frame_graph_node_recursive(frame_graph, root_node, command_buffer);
	}

	void FrameSystem::remove_graph(FrameGraphHandle graph_handle)
	{
		m_graph_pool.remove(graph_handle);
	}

	Vadon::Render::CommandBuffer* FrameSystem::create_command_buffer() const
	{
		return new CommandBuffer(m_engine_core);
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