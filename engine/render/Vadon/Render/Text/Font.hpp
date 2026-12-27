#ifndef VADON_RENDER_TEXT_FONT_HPP
#define VADON_RENDER_TEXT_FONT_HPP
#include <Vadon/Render/RHI/Resource/Texture.hpp>
#include <Vadon/Render/Utilities/Rectangle.hpp>
namespace Vadon::Render
{
	struct FontInfo
	{
		std::string name;
		int32_t face_index = 0;
		float size = 32.0f; // i.e target pixel size
		// TODO: pixel range (SDF)
		// TODO2: range of characters to load? (defaulting to drawable ASCII chars)
	};

	VADON_DECLARE_TYPED_POOL_HANDLE(Font, FontHandle);

	struct TextRenderInfo
	{
		FontHandle font;
		float width = -1.0f;
		float scale = 1.0f;
	};

	struct TextGlyph
	{
		Rectangle glyph_rect;
		Rectangle uv_rect;
	};

	using TextGlyphList = std::vector<TextGlyph>;

	struct TextRenderData
	{
		Vadon::Render::RHI::TextureHandle font_texture;
		TextGlyphList glyphs;

		void clear() { glyphs.clear(); font_texture.invalidate(); }
		bool is_valid() const { return font_texture.is_valid() && (!glyphs.empty()); }
	};
}
#endif