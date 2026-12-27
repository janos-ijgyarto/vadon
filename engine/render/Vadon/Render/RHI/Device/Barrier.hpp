#ifndef VADON_RENDER_RHI_DEVICE_BARRIER_HPP
#define VADON_RENDER_RHI_DEVICE_BARRIER_HPP
#include <Vadon/Render/RHI/Common/Constants.hpp>
#include <Vadon/Render/RHI/Resource/Buffer.hpp>
#include <Vadon/Render/RHI/Resource/Shader.hpp>
#include <Vadon/Render/RHI/Resource/Texture.hpp>
#include <Vadon/Utilities/Enum/EnumClassBitFlag.hpp>
namespace Vadon::Render::RHI
{
	enum class AccessFlags
	{
		NONE = 0,
        
        INDEX_BUFFER = 1 << 0,
        VERTEX_BUFFER = 1 << 1,
        CONSTANT_BUFFER = 1 << 2,

        RENDER_TARGET_READ = 1 << 3,
        RENDER_TARGET_WRITE = 1 << 4,
        RENDER_TARGET = RENDER_TARGET_READ | RENDER_TARGET_WRITE,

        DEPTH_STENCIL_READ = 1 << 5,
        DEPTH_STENCIL_WRITE = 1 << 6,
        DEPTH_STENCIL = DEPTH_STENCIL_READ | DEPTH_STENCIL_WRITE,

        SHADER_RESOURCE = 1 << 7,
        READ_WRITE_RESOURCE = 1 << 8,

        COPY_SOURCE = 1 << 9,
        COPY_DESTINATION = 1 << 10,

        // TODO: multisampling?

        HOST_READ = 1 << 11,
        HOST_WRITE = 1 << 12
	};

    enum class ResourceLayout : uint8_t
    {
        UNDEFINED,
        GENERAL,
        PRESENT,

        RENDER_TARGET,
        DEPTH_STENCIL,
        DEPTH_READONLY_AND_STENCIL,
        DEPTH_AND_STENCIL_READONLY,
        DEPTH_STENCIL_READONLY,

        SHADER_RESOURCE,
        READ_WRITE_RESOURCE,

        COPY_SOURCE,
        COPY_DESTINATION

        // TODO: resolve
    };

    enum class PlaneFlags : uint8_t
    {
        ALL = 0,
        NONE = 1 << 7,

        COLOR = 1 << 0,

        DEPTH = 1 << 1,
        STENCIL = 1 << 2
    };

	struct AccessStage
	{
		AccessFlags access = AccessFlags::NONE;
		PipelineStageFlags stages = PipelineStageFlags::ALL;
	};

    struct AccessLayoutStage
    {
        AccessFlags access = AccessFlags::NONE;
        ResourceLayout layout = ResourceLayout::UNDEFINED;
        PipelineStageFlags stages = PipelineStageFlags::ALL;
    };

	struct BufferBarrier
	{
		BufferHandle buffer;
		AccessStage before;
        AccessStage after;
	};

	struct TextureBarrier
	{
        TextureHandle texture;
        AccessLayoutStage before;
        AccessLayoutStage after;
        uint16_t mip_offset = 0;
        uint16_t mip_count = Constants::c_remaining;
        uint16_t layer_offset = 0;
        uint16_t layer_count = Constants::c_remaining;
        PlaneFlags planes = PlaneFlags::ALL;
	};

    struct TextureSubresourceStateUpdate
    {
        AccessLayoutStage state;
        uint16_t mip_offset = 0;
        uint16_t mip_count = Constants::c_remaining;
        uint16_t layer_offset = 0;
        uint16_t layer_count = Constants::c_remaining;
    };

	struct BarrierDescription
	{
        std::span<BufferBarrier> buffers;
        std::span<TextureBarrier> textures;
	};

    struct BufferUploadDescription
    {
        BufferHandle buffer;
        const void* data; // NOTE: must 
        AccessStage after;
    };

    struct TextureSubresourceUploadDescription
    {
        const void* data;
        uint32_t slice_count;
        uint32_t row_pitch;
        uint32_t slice_pitch;
    };

    struct TextureUploadDescription
    {
        std::span<const TextureSubresourceUploadDescription> subresources;
        TextureHandle texture;
        AccessLayoutStage after;
        PlaneFlags planes = PlaneFlags::ALL;
    };
}
VADON_ENABLE_BITWISE_OPERATORS(Vadon::Render::RHI::PlaneFlags);
#endif