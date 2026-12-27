#ifndef VADON_PRIVATE_RENDER_FRAME_GRAPH_HPP
#define VADON_PRIVATE_RENDER_FRAME_GRAPH_HPP
#include <Vadon/Render/Frame/Graph.hpp>
#include <Vadon/Render/Frame/Pass.hpp>
#include <Vadon/Utilities/Data/DataUtilities.hpp>
namespace Vadon::Private::Render
{
	using FrameGraphInfo = Vadon::Render::FrameGraphInfo;
	using FrameGraphHandle = Vadon::Render::FrameGraphHandle;
	
	using FrameResource = Vadon::Render::FrameResource;
	using FrameResourceID = Vadon::Render::FrameResourceID;

	using RenderPass = Vadon::Render::RenderPass;
	using CopyPass = Vadon::Render::CopyPass;
	using CustomPass = Vadon::Render::CustomPass;

	struct FrameGraphNode;

	struct FrameGraph
	{
		FrameGraphInfo info;
		std::vector<FrameResource> resources;
		std::vector<FrameGraphNode*> nodes;

		FrameGraphNode* find_node(const ::Vadon::Foundation::UUID& node_uuid) const;

		const Vadon::Render::FrameResource* find_resource(const FrameResourceID& resource_uuid) const
		{
			for (const Vadon::Render::FrameResource& current_resource : resources)
			{
				if (current_resource.uuid == resource_uuid)
				{
					return &current_resource;
				}
			}

			return nullptr;
		}

		Vadon::Render::FrameResource* find_resource(const FrameResourceID& resource_uuid)
		{
			return const_cast<Vadon::Render::FrameResource*>(std::as_const(*this).find_resource(resource_uuid));
		}

		friend class FrameSystem;
	};

	struct FrameGraphNode
	{
		virtual ~FrameGraphNode() {}

		virtual const Vadon::Render::FrameGraphPass& get_pass() const = 0;
		virtual void execute(const FrameGraph& graph, Vadon::Render::CommandBuffer& command_buffer) = 0;

		std::vector<FrameGraphNode*> children;
	};

	inline FrameGraphNode* FrameGraph::find_node(const::Vadon::Foundation::UUID& node_uuid) const
	{
		for (FrameGraphNode* current_node : nodes)
		{
			if (current_node->get_pass().uuid == node_uuid)
			{
				return current_node;
			}
		}

		return nullptr;
	}

	struct RenderPassNode : public FrameGraphNode
	{
		RenderPass pass;

		const Vadon::Render::FrameGraphPass& get_pass() const override { return pass; }
		void execute(const FrameGraph& graph, Vadon::Render::CommandBuffer& command_buffer) override;
	};

	struct CopyPassNode : public FrameGraphNode
	{
		CopyPass pass;

		const Vadon::Render::FrameGraphPass& get_pass() const override { return pass; }
		void execute(const FrameGraph& graph, Vadon::Render::CommandBuffer& command_buffer) override;
	};

	struct CustomPassNode : public FrameGraphNode
	{
		CustomPass pass;

		const Vadon::Render::FrameGraphPass& get_pass() const override { return pass; }
		void execute(const FrameGraph& graph, Vadon::Render::CommandBuffer& command_buffer) override;
	};
}
#endif