#ifndef VADON_RENDER_RHI_RHISYSTEM_HPP
#define VADON_RENDER_RHI_RHISYSTEM_HPP
#include <Vadon/Render/RHI/RHIModule.hpp>
namespace Vadon::Render::RHI
{
	class Device;
	class TextureData;

	class RHISystem : public RHISystemBase<RHISystem>
	{
	public:
		virtual Device& get_device() = 0;

		// FIXME: have a proper system that deals with different texture formats, etc.
		virtual TextureData* load_dds_texture(const void* data, size_t size) const = 0;
	protected:
		RHISystem(Core::EngineCoreInterface& core)
			: System(core)
		{
		}
	};
}
#endif