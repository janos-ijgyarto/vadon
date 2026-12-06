#ifndef VADON_RENDER_FRAME_GRAPH_HPP
#define VADON_RENDER_FRAME_GRAPH_HPP
#include <Vadon/Utilities/Container/ObjectPool/Handle.hpp>
#include <Vadon/Foundation/Utilities/UUID.hpp>
namespace Vadon::Render
{
	struct FrameGraphInfo
	{
		::Vadon::Foundation::UUID uuid;
		std::string label;
	};

	VADON_DECLARE_TYPED_POOL_HANDLE(FrameGraph, FrameGraphHandle);
}
#endif