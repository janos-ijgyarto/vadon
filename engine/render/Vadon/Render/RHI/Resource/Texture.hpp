#ifndef VADON_RENDER_RHI_RESOURCE_TEXTURE_HPP
#define VADON_RENDER_RHI_RESOURCE_TEXTURE_HPP
#include <Vadon/Render/RHI/Common/Format.hpp>
#include <Vadon/Utilities/Container/ObjectPool/Handle.hpp>
#include <Vadon/Utilities/Enum/EnumClassBitFlag.hpp>
namespace Vadon::Render::RHI
{
	enum class TextureType
	{
		TEXTURE_1D,
		TEXTURE_2D,
		TEXTURE_3D,
		INVALID
	};

	enum class TextureUsage
	{
		NONE = 0,
		SHADER_RESOURCE = 1 << 0,
		READ_WRITE = 1 << 1,
		RENDER_TARGET = 1 << 2,
		DEPTH_STENCIL = 1 << 3
	};

	struct TextureDescription
	{
		TextureType type = TextureType::TEXTURE_2D;
		Format format = Format::UNKNOWN;
		TextureUsage usage = TextureUsage::NONE;

		uint16_t width = 1;
		uint16_t height = 1;
		uint16_t depth = 1;
		uint16_t mip_count = 1;
		uint16_t layer_count = 1;		
		uint8_t sample_count = 1;
	};

	VADON_DECLARE_TYPED_POOL_HANDLE(Texture, TextureHandle);

	struct TextureLayerData
	{
		uint32_t width;
		uint32_t height;
		uint32_t depth;
		void* data;
		uint32_t row_pitch;
		uint32_t slice_pitch;

		bool is_valid() const { return (data != nullptr); }
	};

	class TextureData
	{
	public:
		virtual ~TextureData() {}

		virtual uint32_t get_width() const = 0;
		virtual uint32_t get_height() const = 0;
		virtual uint32_t get_depth() const = 0;
		virtual uint32_t get_mip_count() const = 0;
		virtual uint32_t get_layer_count() const = 0;

		virtual TextureType get_type() const = 0;
		virtual Format get_format() const = 0;

		virtual TextureLayerData get_layer_data(uint32_t mip_index = 0, uint32_t layer_index = 0) const = 0;
	};
}
VADON_ENABLE_BITWISE_OPERATORS(Vadon::Render::RHI::TextureUsage);
#endif