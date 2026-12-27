#ifndef VADON_PRIVATE_RENDER_TEXT_TEXTSYSTEM_HPP
#define VADON_PRIVATE_RENDER_TEXT_TEXTSYSTEM_HPP
#include <Vadon/Render/Text/TextSystem.hpp>
#include <Vadon/Private/Render/Text/Font.hpp>

#include <Vadon/Private/Render/Utilities/Vector.hpp>

#include <Vadon/Utilities/Container/ObjectPool/Pool.hpp>

#include <freetype/freetype.h>
#include <array>

namespace Vadon::Private::Render
{
	class TextSystem : public Vadon::Render::TextSystem
	{
	public:
		FontHandle create_font(const FontInfo& font_info, std::span<const unsigned char> font_data_buffer) override;
		TextRenderData create_text_render_data(std::string_view text, const TextRenderInfo& render_info) const override;
	protected:
		struct FontGlyph
		{
			Vector2i texture_offset;
			Vector2i glyph_size;

			int32_t advance = 0;
			Vector2i draw_offset;

			bool has_valid_draw_data() const
			{
				return (glyph_size.x > 0) && (glyph_size.y > 0);
			}
		};

		struct FontData
		{
			FontInfo font_info;

			float line_height = 0.0f;
			float ascender = 0.0f;

			std::unordered_map<FT_ULong, FontGlyph> character_glyph_map;
			int32_t texture_dimension = 0;

			Vadon::Render::RHI::TextureHandle texture_handle;

			bool create_font_atlas();
			std::vector<size_t> calculate_line_wrap_offsets(std::string_view text, const TextRenderInfo& render_info) const;
		};

		TextSystem(Vadon::Core::EngineCoreInterface& core);

		bool initialize();
		void shutdown();

		FT_Library m_ft_library;

		Vadon::Utilities::ObjectPool<Vadon::Render::Font, FontData> m_font_pool;

		friend class RenderSystem;
	};
}
#endif