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

	struct FrameResource
	{
		::Vadon::Foundation::UUID uuid;
		std::string label;

		RHI::BufferHandle buffer;
		RHI::TextureHandle texture;

		bool is_valid() const
		{
			VADON_ASSERT((buffer.is_valid() == true) != (texture.is_valid() == true), "Must be either buffer or texture!");
			return buffer.is_valid() || texture.is_valid();
		}
	};

	struct RenderPass
	{
		::Vadon::Foundation::UUID uuid;
		std::string label;

		std::vector<::Vadon::Foundation::UUID> resources;
		std::vector<::Vadon::Foundation::UUID> targets;

		// TODO: queue, also metadata for when we want to dispatch (e.g early dispatch)

		// TODO: anything else?

		RenderPassExecution execution;
	};
}
#endif