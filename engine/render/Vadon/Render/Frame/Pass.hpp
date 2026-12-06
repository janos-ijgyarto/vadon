#ifndef VADON_RENDER_FRAME_PASS_HPP
#define VADON_RENDER_FRAME_PASS_HPP
#include <Vadon/Foundation/Utilities/UUID.hpp>
#include <Vadon/Render/RHI/Resource/Buffer.hpp>
#include <Vadon/Render/RHI/Resource/Texture.hpp>
#include <Vadon/Utilities/Debugging/Assert.hpp>
#include <functional>
namespace Vadon::Render
{
	class CommandBuffer;

	using RenderPassExecution = std::function<void(CommandBuffer&)>;
	using CopyPassExecution = std::function<void(CommandBuffer&)>;

	using FrameResourceID = ::Vadon::Foundation::UUID;

	struct FrameResource
	{
		FrameResourceID uuid;
		std::string label;

		RHI::BufferHandle buffer;
		RHI::TextureHandle texture;

		bool is_valid() const
		{
			VADON_ASSERT((buffer.is_valid() == true) != (texture.is_valid() == true), "Must be either buffer or texture!");
			return buffer.is_valid() || texture.is_valid();
		}
	};

	struct FrameGraphPass
	{
		::Vadon::Foundation::UUID uuid;
		std::string label;

		::Vadon::Foundation::UUID parent_uuid; // Root can be null

		RenderPassExecution execution;
	};

	struct RenderPass : public FrameGraphPass
	{
		std::vector<FrameResourceID> resources;
		std::vector<FrameResourceID> targets;

		// TODO: queue, also metadata for when we want to dispatch (e.g early dispatch)

		// TODO: anything else?
	};

	struct CopyPass : public FrameGraphPass
	{
		::Vadon::Foundation::UUID uuid;
		std::string label;

		std::vector<FrameResourceID> sources;
		std::vector<FrameResourceID> destinations;

		// TODO: queue, also metadata for when we want to dispatch (e.g early dispatch)

		// TODO: anything else?
	};
	
	struct CustomPass : public FrameGraphPass
	{
		// TODO: anything else?
	};
}
#endif