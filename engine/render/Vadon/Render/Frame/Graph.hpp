#ifndef VADON_RENDER_FRAME_GRAPH_HPP
#define VADON_RENDER_FRAME_GRAPH_HPP
#include <Vadon/Render/Frame/Pass.hpp>
namespace Vadon::Render
{
	struct FrameGraphInfo
	{
		::Vadon::Foundation::UUID uuid;
		std::string label;

		std::vector<FrameResource> resources;
		std::vector<RenderPass> passes;

		// TODO: any other info?

		const FrameResource* find_resource(const ::Vadon::Foundation::UUID& resource_uuid) const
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
	};

	VADON_DECLARE_TYPED_POOL_HANDLE(FrameGraph, FrameGraphHandle);
}
#endif