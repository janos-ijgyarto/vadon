#include <Vadon/Private/Render/RHI/RHISystem.hpp>

#include <Vadon/Private/Render/RHI/Null/RHISystem.hpp>

#if defined(VADON_RHI_DEFAULT)
	#if defined(VADON_PLATFORM_WIN32)
		#if !defined(VADON_RHI_NRI)
			#define VADON_RHI_NRI
		#endif
	#endif
	// TODO: other platforms!
#endif

#ifdef VADON_RHI_NRI
#include <Vadon/Private/Render/RHI/NRI/RHISystem.hpp>
#endif

#include <Vadon/Core/Environment.hpp>
#include <Vadon/Core/Configuration.hpp>

#include <Vadon/Utilities/Container/Map/ConstexprMap.hpp>

#define TINYDDSLOADER_IMPLEMENTATION
#include <Vadon/Private/Render/RHI/tinyddsloader.h>

#include <filesystem>

namespace
{
	// NOTE: copied from NRI mapping for DXGI_FORMAT
	constexpr auto c_tinyddsloader_format_mapping = Vadon::Utilities::create_constexpr_map<tinyddsloader::DDSFile::DXGIFormat, Vadon::Render::RHI::Format>({
        { tinyddsloader::DDSFile::DXGIFormat::Unknown, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::R32G32B32A32_Typeless, Vadon::Render::RHI::Format::RGBA32_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R32G32B32A32_Float, Vadon::Render::RHI::Format::RGBA32_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R32G32B32A32_UInt, Vadon::Render::RHI::Format::RGBA32_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R32G32B32A32_SInt, Vadon::Render::RHI::Format::RGBA32_SINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R32G32B32_Typeless, Vadon::Render::RHI::Format::RGB32_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R32G32B32_Float, Vadon::Render::RHI::Format::RGB32_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R32G32B32_UInt, Vadon::Render::RHI::Format::RGB32_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R32G32B32_SInt, Vadon::Render::RHI::Format::RGB32_SINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R16G16B16A16_Typeless, Vadon::Render::RHI::Format::RGBA16_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R16G16B16A16_Float, Vadon::Render::RHI::Format::RGBA16_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R16G16B16A16_UNorm, Vadon::Render::RHI::Format::RGBA16_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R16G16B16A16_UInt, Vadon::Render::RHI::Format::RGBA16_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R16G16B16A16_SNorm, Vadon::Render::RHI::Format::RGBA16_SNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R16G16B16A16_SInt, Vadon::Render::RHI::Format::RGBA16_SINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R32G32_Typeless, Vadon::Render::RHI::Format::RG32_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R32G32_Float, Vadon::Render::RHI::Format::RG32_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R32G32_UInt, Vadon::Render::RHI::Format::RG32_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R32G32_SInt, Vadon::Render::RHI::Format::RG32_SINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R32G8X24_Typeless, Vadon::Render::RHI::Format::D32_SFLOAT_S8_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::D32_Float_S8X24_UInt, Vadon::Render::RHI::Format::D32_SFLOAT_S8_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R32_Float_X8X24_Typeless, Vadon::Render::RHI::Format::D32_SFLOAT_S8_UINT },
		{ tinyddsloader::DDSFile::DXGIFormat::X32_Typeless_G8X24_UInt, Vadon::Render::RHI::Format::D32_SFLOAT_S8_UINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R10G10B10A2_Typeless, Vadon::Render::RHI::Format::R10_G10_B10_A2_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R10G10B10A2_UNorm, Vadon::Render::RHI::Format::R10_G10_B10_A2_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R10G10B10A2_UInt, Vadon::Render::RHI::Format::R10_G10_B10_A2_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R11G11B10_Float, Vadon::Render::RHI::Format::R11_G11_B10_UFLOAT },
		{ tinyddsloader::DDSFile::DXGIFormat::R8G8B8A8_Typeless, Vadon::Render::RHI::Format::RGBA8_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R8G8B8A8_UNorm, Vadon::Render::RHI::Format::RGBA8_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R8G8B8A8_UNorm_SRGB, Vadon::Render::RHI::Format::RGBA8_SRGB },
        { tinyddsloader::DDSFile::DXGIFormat::R8G8B8A8_UInt, Vadon::Render::RHI::Format::RGBA8_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R8G8B8A8_SNorm, Vadon::Render::RHI::Format::RGBA8_SNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R8G8B8A8_SInt, Vadon::Render::RHI::Format::RGBA8_SINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R16G16_Typeless, Vadon::Render::RHI::Format::RG16_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R16G16_Float, Vadon::Render::RHI::Format::RG16_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R16G16_UNorm, Vadon::Render::RHI::Format::RG16_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R16G16_UInt, Vadon::Render::RHI::Format::RG16_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R16G16_SNorm, Vadon::Render::RHI::Format::RG16_SNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R16G16_SInt, Vadon::Render::RHI::Format::RG16_SINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R32_Typeless, Vadon::Render::RHI::Format::D32_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::D32_Float, Vadon::Render::RHI::Format::D32_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R32_Float, Vadon::Render::RHI::Format::R32_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R32_UInt, Vadon::Render::RHI::Format::R32_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R32_SInt, Vadon::Render::RHI::Format::R32_SINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R24G8_Typeless, Vadon::Render::RHI::Format::D24_UNORM_S8_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::D24_UNorm_S8_UInt, Vadon::Render::RHI::Format::D24_UNORM_S8_UINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R24_UNorm_X8_Typeless, Vadon::Render::RHI::Format::D24_UNORM_S8_UINT },
		{ tinyddsloader::DDSFile::DXGIFormat::X24_Typeless_G8_UInt, Vadon::Render::RHI::Format::D24_UNORM_S8_UINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R8G8_Typeless, Vadon::Render::RHI::Format::RG8_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R8G8_UNorm, Vadon::Render::RHI::Format::RG8_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R8G8_UInt, Vadon::Render::RHI::Format::RG8_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R8G8_SNorm, Vadon::Render::RHI::Format::RG8_SNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R8G8_SInt, Vadon::Render::RHI::Format::RG8_SINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R16_Typeless, Vadon::Render::RHI::Format::R16_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::R16_Float, Vadon::Render::RHI::Format::R16_SFLOAT },
        { tinyddsloader::DDSFile::DXGIFormat::D16_UNorm, Vadon::Render::RHI::Format::D16_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R16_UNorm, Vadon::Render::RHI::Format::R16_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R16_UInt, Vadon::Render::RHI::Format::R16_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R16_SNorm, Vadon::Render::RHI::Format::R16_SNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R16_SInt, Vadon::Render::RHI::Format::R16_SINT },
		{ tinyddsloader::DDSFile::DXGIFormat::R8_Typeless, Vadon::Render::RHI::Format::R8_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R8_UNorm, Vadon::Render::RHI::Format::R8_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R8_UInt, Vadon::Render::RHI::Format::R8_UINT },
        { tinyddsloader::DDSFile::DXGIFormat::R8_SNorm, Vadon::Render::RHI::Format::R8_SNORM },
        { tinyddsloader::DDSFile::DXGIFormat::R8_SInt, Vadon::Render::RHI::Format::R8_SINT },
		{ tinyddsloader::DDSFile::DXGIFormat::A8_UNorm, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::R1_UNorm, Vadon::Render::RHI::Format::UNKNOWN },
        { tinyddsloader::DDSFile::DXGIFormat::R9G9B9E5_SHAREDEXP, Vadon::Render::RHI::Format::R9_G9_B9_E5_UFLOAT },
		{ tinyddsloader::DDSFile::DXGIFormat::R8G8_B8G8_UNorm, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::G8R8_G8B8_UNorm, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::BC1_Typeless, Vadon::Render::RHI::Format::BC1_RGBA_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC1_UNorm, Vadon::Render::RHI::Format::BC1_RGBA_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC1_UNorm_SRGB, Vadon::Render::RHI::Format::BC1_RGBA_SRGB },
		{ tinyddsloader::DDSFile::DXGIFormat::BC2_Typeless, Vadon::Render::RHI::Format::BC2_RGBA_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC2_UNorm, Vadon::Render::RHI::Format::BC2_RGBA_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC2_UNorm_SRGB, Vadon::Render::RHI::Format::BC2_RGBA_SRGB },
		{ tinyddsloader::DDSFile::DXGIFormat::BC3_Typeless, Vadon::Render::RHI::Format::BC3_RGBA_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC3_UNorm, Vadon::Render::RHI::Format::BC3_RGBA_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC3_UNorm_SRGB, Vadon::Render::RHI::Format::BC3_RGBA_SRGB },
		{ tinyddsloader::DDSFile::DXGIFormat::BC4_Typeless, Vadon::Render::RHI::Format::BC4_R_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC4_UNorm, Vadon::Render::RHI::Format::BC4_R_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC4_SNorm, Vadon::Render::RHI::Format::BC4_R_SNORM },
		{ tinyddsloader::DDSFile::DXGIFormat::BC5_Typeless, Vadon::Render::RHI::Format::BC5_RG_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC5_UNorm, Vadon::Render::RHI::Format::BC5_RG_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC5_SNorm, Vadon::Render::RHI::Format::BC5_RG_SNORM },
		{ tinyddsloader::DDSFile::DXGIFormat::B5G6R5_UNorm, Vadon::Render::RHI::Format::B5_G6_R5_UNORM },
		{ tinyddsloader::DDSFile::DXGIFormat::B5G5R5A1_UNorm, Vadon::Render::RHI::Format::B5_G5_R5_A1_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::B8G8R8A8_UNorm, Vadon::Render::RHI::Format::BGRA8_UNORM },
		{ tinyddsloader::DDSFile::DXGIFormat::B8G8R8X8_UNorm, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::R10G10B10_XR_BIAS_A2_UNorm, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::B8G8R8A8_Typeless, Vadon::Render::RHI::Format::BGRA8_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::B8G8R8A8_UNorm_SRGB, Vadon::Render::RHI::Format::BGRA8_SRGB },
		{ tinyddsloader::DDSFile::DXGIFormat::B8G8R8X8_Typeless, Vadon::Render::RHI::Format::BGRA8_UNORM },
		{ tinyddsloader::DDSFile::DXGIFormat::B8G8R8X8_UNorm_SRGB, Vadon::Render::RHI::Format::BGRA8_SRGB },
		{ tinyddsloader::DDSFile::DXGIFormat::BC6H_Typeless, Vadon::Render::RHI::Format::BC6H_RGB_UFLOAT },
		{ tinyddsloader::DDSFile::DXGIFormat::BC6H_UF16, Vadon::Render::RHI::Format::BC6H_RGB_UFLOAT },
		{ tinyddsloader::DDSFile::DXGIFormat::BC6H_SF16, Vadon::Render::RHI::Format::BC6H_RGB_SFLOAT },
		{ tinyddsloader::DDSFile::DXGIFormat::BC7_Typeless, Vadon::Render::RHI::Format::BC7_RGBA_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC7_UNorm, Vadon::Render::RHI::Format::BC7_RGBA_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::BC7_UNorm_SRGB, Vadon::Render::RHI::Format::BC7_RGBA_SRGB },
		{ tinyddsloader::DDSFile::DXGIFormat::AYUV, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::Y410, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::Y416, Vadon::Render::RHI::Format::UNKNOWN },
        { tinyddsloader::DDSFile::DXGIFormat::NV12, Vadon::Render::RHI::Format::NV12_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::P010, Vadon::Render::RHI::Format::P010_UNORM },
        { tinyddsloader::DDSFile::DXGIFormat::P016, Vadon::Render::RHI::Format::P016_UNORM },
		{ tinyddsloader::DDSFile::DXGIFormat::YUV420_OPAQUE, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::YUY2, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::Y210, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::Y216, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::NV11, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::AI44, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::IA44, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::P8, Vadon::Render::RHI::Format::UNKNOWN },
		{ tinyddsloader::DDSFile::DXGIFormat::A8P8, Vadon::Render::RHI::Format::UNKNOWN },
        { tinyddsloader::DDSFile::DXGIFormat::B4G4R4A4_UNorm, Vadon::Render::RHI::Format::B4_G4_R4_A4_UNORM }
	});

	class RHITextureData : public Vadon::Render::RHI::TextureData
	{
	public:
		RHITextureData()
		{

		}

		uint32_t get_width() const override { return m_dds_file.GetWidth(); }
		uint32_t get_height() const override { return m_dds_file.GetHeight(); }
		uint32_t get_depth() const override { return m_dds_file.GetDepth(); }
		uint32_t get_mip_count() const override { return m_dds_file.GetMipCount(); }
		uint32_t get_layer_count() const override { return m_dds_file.GetArraySize(); }

		Vadon::Render::RHI::TextureType get_type() const override
		{
			switch (m_dds_file.GetTextureDimension())
			{
			case tinyddsloader::DDSFile::TextureDimension::Texture1D:
				return Vadon::Render::RHI::TextureType::TEXTURE_1D;
			case tinyddsloader::DDSFile::TextureDimension::Texture2D:
				return Vadon::Render::RHI::TextureType::TEXTURE_2D;
			case tinyddsloader::DDSFile::TextureDimension::Texture3D:
				return Vadon::Render::RHI::TextureType::TEXTURE_3D;
			default:
				return Vadon::Render::RHI::TextureType::INVALID;
			}
		}

		Vadon::Render::RHI::Format get_format() const override
		{
			return c_tinyddsloader_format_mapping.at(m_dds_file.GetFormat());
		}

		Vadon::Render::RHI::TextureLayerData get_layer_data(uint32_t mip_index, uint32_t layer_index) const
		{
			Vadon::Render::RHI::TextureLayerData layer_data = {};
			const tinyddsloader::DDSFile::ImageData* image_data = m_dds_file.GetImageData(mip_index, layer_index);
			
			if (image_data != nullptr)
			{
				layer_data.width = image_data->m_width;
				layer_data.height = image_data->m_height;
				layer_data.depth = image_data->m_depth;
				layer_data.data = image_data->m_mem;
				layer_data.row_pitch = image_data->m_memPitch;
				layer_data.slice_pitch = image_data->m_memSlicePitch;
			}
			else
			{
				layer_data.data = nullptr;
			}

			return layer_data;
		}

		bool load(const void* data, size_t size)
		{
			const tinyddsloader::Result load_result = m_dds_file.Load(static_cast<const uint8_t*>(data), size);
			if (load_result != tinyddsloader::Result::Success)
			{
				// TODO: print error!
				return false;
			}
			
			return true;
		}
	private:
		tinyddsloader::DDSFile m_dds_file;
	};
}

namespace Vadon::Private::Render::RHI
{
	Vadon::Render::RHI::TextureData* RHISystemBase::load_dds_texture(const void* data, size_t size) const
	{
		RHITextureData* texture_data = new RHITextureData();
		if (texture_data->load(data, size) == false)
		{
			delete texture_data;
			return nullptr;
		}

		return texture_data;
	}

	void RHISystemBase::init_engine_environment(Vadon::Core::EngineEnvironment& environment)
	{
		Vadon::Core::EngineEnvironment::initialize(environment);
	}

	RHISystemBase::Implementation RHISystemBase::get_rhi(Vadon::Core::EngineCoreInterface& core)
	{
#ifdef VADON_RHI_NRI
		const Vadon::Core::CommonConfiguration& engine_config = core.get_config();
		if (Vadon::Utilities::to_bool(engine_config.render_config.flags & Vadon::Core::RenderConfigurationFlags::DISABLE_RENDERING) == true)
		{
			return get_null_rhi(core);
		}

		// TODO: make these options configurable
		Vadon::Render::RHI::DeviceDescription device_description;
		device_description.graphics_api = Vadon::Render::RHI::GraphicsAPI::D3D12;
#ifndef NDEBUG
		device_description.enable_validation = true;
		device_description.enable_backend_validation = true;
#endif
		device_description.agility_sdk_path = std::filesystem::weakly_canonical(std::filesystem::path(engine_config.render_config.plugin_base_path) / "AgilitySDK").string();

		return std::make_unique<NRI::RHISystem>(core, device_description);
#else
		return get_null_rhi(core);
#endif
	}

	RHISystemBase::Implementation RHISystemBase::get_null_rhi(Vadon::Core::EngineCoreInterface& core)
	{
		return std::make_unique<Null::RHISystem>(core);
	}
}