#ifndef VADON_PRIVATE_RENDER_FRAME_GRAPH_HPP
#define VADON_PRIVATE_RENDER_FRAME_GRAPH_HPP
#include <Vadon/Render/Frame/Graph.hpp>
#include <Vadon/Utilities/Data/DataUtilities.hpp>
namespace Vadon::Private::Render
{
	using FrameGraphInfo = Vadon::Render::FrameGraphInfo;
	using FrameGraphHandle = Vadon::Render::FrameGraphHandle;

	struct FrameGraphNode
	{
		Vadon::Render::RenderPass pass;
		// TODO: anything else?
	};

	struct FrameGraph
	{
		std::vector<Vadon::Render::FrameResource> resources;
		std::vector<FrameGraphNode> nodes;

		const Vadon::Render::FrameResource* find_resource(const ::Vadon::Foundation::UUID& resource_uuid) const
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

		friend class FrameSystem;
	};
}
#endif