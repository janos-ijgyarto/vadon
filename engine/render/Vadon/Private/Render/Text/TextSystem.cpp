#include <Vadon/Private/Render/Text/TextSystem.hpp>

#include <Vadon/Render/RHI/RHISystem.hpp>
#include <Vadon/Render/RHI/Device/Device.hpp>

#include <Vadon/Utilities/Data/DataUtilities.hpp>

#include <algorithm>

#include FT_OUTLINE_H
#include <msdfgen/msdfgen.h>

namespace
{
	// FIXME: move to utility header!
	constexpr uint32_t round_up_power_of_two(uint32_t value)
	{
		// Source: https://graphics.stanford.edu/%7Eseander/bithacks.html#RoundUpPowerOf2
		uint32_t result = value - 1;
		result |= result >> 1;
		result |= result >> 2;
		result |= result >> 4;
		result |= result >> 8;
		result |= result >> 16;
		return (result + 1);
	}

	constexpr bool is_character_a_break_character(char character_code)
	{
		constexpr std::array c_break_characters{ ' ', ',', '.', ';', ':', '-', '/', '\t' };

		for (char current_char : c_break_characters)
		{
			if (character_code == current_char)
			{
				return true;
			}
		}

		return false;
	}

	struct FTFontFaceWrapper
	{
		FT_Face ft_face;

		~FTFontFaceWrapper()
		{
			if (ft_face)
			{
				// Make sure we clean up the face when we are done
				FT_Done_Face(ft_face);
			}
		}
	};

	// Helper structs and functions that replicate how msdfgen loads FT fonts
	// NOTE: this is to avoid having to redundantly load all the extra extensions for msdfgen
	struct MSDFGenFTContext
	{
		double scale;
		msdfgen::Point2 position;
		msdfgen::Shape* shape;
		msdfgen::Contour* contour;

		static msdfgen::Point2 ftPoint2(const FT_Vector& vector, double scale)
		{
			return msdfgen::Point2(scale * vector.x, scale * vector.y);
		}

		static int ftMoveTo(const FT_Vector* to, void* user) 
		{
			MSDFGenFTContext* context = reinterpret_cast<MSDFGenFTContext*>(user);
			if (!(context->contour && context->contour->edges.empty()))
				context->contour = &context->shape->addContour();
			context->position = ftPoint2(*to, context->scale);
			return 0;
		}

		static int ftLineTo(const FT_Vector* to, void* user) 
		{
			MSDFGenFTContext* context = reinterpret_cast<MSDFGenFTContext*>(user);
			msdfgen::Point2 endpoint = ftPoint2(*to, context->scale);
			if (endpoint != context->position) {
				context->contour->addEdge(msdfgen::EdgeHolder(context->position, endpoint));
				context->position = endpoint;
			}
			return 0;
		}

		static int ftConicTo(const FT_Vector* control, const FT_Vector* to, void* user) 
		{
			MSDFGenFTContext* context = reinterpret_cast<MSDFGenFTContext*>(user);
			msdfgen::Point2 endpoint = ftPoint2(*to, context->scale);
			if (endpoint != context->position) {
				context->contour->addEdge(msdfgen::EdgeHolder(context->position, ftPoint2(*control, context->scale), endpoint));
				context->position = endpoint;
			}
			return 0;
		}

		static int ftCubicTo(const FT_Vector* control1, const FT_Vector* control2, const FT_Vector* to, void* user) 
		{
			MSDFGenFTContext* context = reinterpret_cast<MSDFGenFTContext*>(user);
			msdfgen::Point2 endpoint = ftPoint2(*to, context->scale);
			if (endpoint != context->position || crossProduct(ftPoint2(*control1, context->scale) - endpoint, ftPoint2(*control2, context->scale) - endpoint)) {
				context->contour->addEdge(msdfgen::EdgeHolder(context->position, ftPoint2(*control1, context->scale), ftPoint2(*control2, context->scale), endpoint));
				context->position = endpoint;
			}
			return 0;
		}

		static FT_Error readFreetypeOutline(msdfgen::Shape& output, FT_Outline* outline, double scale) {
			output.contours.clear();
			output.setYAxisOrientation(msdfgen::Y_UPWARD);
			MSDFGenFTContext context = { };
			context.scale = scale;
			context.shape = &output;
			FT_Outline_Funcs ftFunctions;
			ftFunctions.move_to = &ftMoveTo;
			ftFunctions.line_to = &ftLineTo;
			ftFunctions.conic_to = &ftConicTo;
			ftFunctions.cubic_to = &ftCubicTo;
			ftFunctions.shift = 0;
			ftFunctions.delta = 0;
			FT_Error error = FT_Outline_Decompose(outline, &ftFunctions, &context);
			if (!output.contours.empty() && output.contours.back().edges.empty())
				output.contours.pop_back();
			return error;
		}
	};
}

namespace Vadon::Private::Render
{
	bool TextSystem::FontData::create_font_atlas()
	{
		// Packing algorithm: https://observablehq.com/@mourner/simple-rectangle-packing
		// FIXME: add to engine utilities!
		struct GlyphBox
		{
			FT_ULong char_code = 0;
			Vector2i dimensions;
			Vector2i texture_position;
		};

		// Calculate total box area and maximum box width
		int32_t area = 0;
		int32_t max_width = 0;
		std::vector<GlyphBox> glyph_boxes;
		glyph_boxes.reserve(character_glyph_map.size());
		{
			for (const auto& current_glyph_pair : character_glyph_map)
			{
				const FontGlyph& current_glyph = current_glyph_pair.second;
				if (current_glyph.has_valid_draw_data() == false)
				{
					continue;
				}

				area += current_glyph.glyph_size.x * current_glyph.glyph_size.y;
				max_width = std::max(max_width, current_glyph.glyph_size.x);

				GlyphBox glyph_box;
				glyph_box.char_code = current_glyph_pair.first;
				glyph_box.dimensions = current_glyph.glyph_size;

				glyph_boxes.push_back(glyph_box);
			}
		}

		// Sort the boxes for insertion by height, descending
		std::sort(glyph_boxes.begin(), glyph_boxes.end(),
			[](const GlyphBox& lhs, const GlyphBox& rhs)
			{
				return (lhs.dimensions.y > rhs.dimensions.y);
			}
		);

		max_width = std::max(static_cast<int32_t>(std::ceil(std::sqrt(area))), max_width);
		texture_dimension = round_up_power_of_two(max_width);

		constexpr auto pack_algorithm_impl = +[](int32_t texture_dimension, const std::vector<GlyphBox>& glyph_boxes, FontData& font_data)
			{
				struct TextureSpace
				{
					Vector2i position;
					Vector2i size;
				};

				std::vector<TextureSpace> spaces;
				{
					// Start with a single empty space, unbounded at the bottom
					TextureSpace& start_space = spaces.emplace_back();
					start_space.size.x = texture_dimension;
					start_space.size.y = std::numeric_limits<int32_t>::max();
				}

				for (const GlyphBox& current_box : glyph_boxes)
				{
					// Look through spaces backwards so that we check smaller spaces first
					for (auto space_rit = spaces.rbegin(); space_rit != spaces.rend(); ++space_rit)
					{
						TextureSpace& current_space = *space_rit;

						// Look for empty spaces that can accommodate the current box
						if ((current_box.dimensions.x > current_space.size.x) || (current_box.dimensions.y > current_space.size.y))
						{
							continue;
						}

						// Found the space; add the box to its top-left corner
						// |-------|-------|
						// |  box  |       |
						// |_______|       |
						// |         space |
						// |_______________|
						auto glyph_it = font_data.character_glyph_map.find(current_box.char_code);
						VADON_ASSERT(glyph_it != font_data.character_glyph_map.end(), "Invalid data!");

						FontGlyph& current_glyph = glyph_it->second;
						current_glyph.texture_offset = current_space.position;

						if (Vadon::Math::Vector::any(Vadon::Math::Vector::greaterThan(current_glyph.texture_offset + current_glyph.glyph_size, Vadon::Math::Vector2i{ texture_dimension, texture_dimension })))
						{
							// Packing failed, box would overflow, need to retry with larger dimension
							return false;
						}

						if ((current_box.dimensions.x == current_space.size.x) && (current_box.dimensions.y == current_space.size.y))
						{
							// Space matches the box exactly; remove it (swap & pop)
							std::swap(current_space, spaces.back());
							spaces.pop_back();

						}
						else if (current_box.dimensions.y == current_space.size.y)
						{
							// space matches the box height; update it accordingly
							// |-------|---------------|
							// |  box  | updated space |
							// |_______|_______________|
							current_space.position.x += current_box.dimensions.x;
							current_space.size.x -= current_box.dimensions.x;

						}
						else if (current_box.dimensions.x == current_space.size.x)
						{
							// space matches the box width; update it accordingly
							// |---------------|
							// |      box      |
							// |_______________|
							// | updated space |
							// |_______________|
							current_space.position.y += current_box.dimensions.y;
							current_space.size.y -= current_box.dimensions.y;
						}
						else
						{
							// otherwise the box splits the space into two spaces
							// |-------|-----------|
							// |  box  | new space |
							// |_______|___________|
							// | updated space     |
							// |___________________|
							TextureSpace new_space;
							new_space.position.x = current_space.position.x + current_box.dimensions.x;
							new_space.position.y = current_space.position.y;

							new_space.size.x = current_space.size.x - current_box.dimensions.x;
							new_space.size.y = current_box.dimensions.y;

							current_space.position.y += current_box.dimensions.y;
							current_space.size.y -= current_box.dimensions.y;

							spaces.push_back(new_space);
						}						
						break;
					}
				}

				return true;
			};

		if(pack_algorithm_impl(texture_dimension, glyph_boxes, *this) == false)
		{
			// Try again with doubled texture dimension (should be enough)
			texture_dimension = texture_dimension * 2;
			if (pack_algorithm_impl(texture_dimension, glyph_boxes, *this) == false)
			{
				// Something really doesn't want to work...
				return false;
			}
		}

		return true;
	}

	std::vector<size_t> TextSystem::FontData::calculate_line_wrap_offsets(std::string_view text, const TextRenderInfo& render_info) const
	{
		std::vector<size_t> wrap_offsets;

		if (render_info.width < 0.0f)
		{
			// No wrapping, just use line ends
			size_t current_char_index = 0;
			for (char current_character : text)
			{
				if (current_character == '\n')
				{
					wrap_offsets.push_back(current_char_index);
				}
				++current_char_index;
			}
			return wrap_offsets;
		}

		float current_advance = 0.0f;

		auto line_start_it = text.begin();
		auto break_it = text.end();
		for (auto current_char_it = text.begin(); current_char_it != text.end();)
		{
			const char current_character = *current_char_it;
			if (current_character == '\n')
			{
				// Endline character, break
				wrap_offsets.push_back(std::distance(text.begin(), current_char_it));

				++current_char_it;
				line_start_it = current_char_it;

				// Reset variables
				current_advance = 0.0f;
				break_it = text.end();

				continue;
			}

			auto current_glyph_it = character_glyph_map.find(current_character);
			if (current_glyph_it == character_glyph_map.end())
			{
				// FIXME: add "missing" glyph?
				current_glyph_it = character_glyph_map.begin();
			}
			const FontGlyph& current_font_glyph = current_glyph_it->second;

			const float current_horizontal_extent = current_advance + (current_font_glyph.draw_offset.x + (current_font_glyph.glyph_size.x * 0.5f)) * render_info.scale;
			if (current_horizontal_extent > render_info.width)
			{
				// Adding this character will exceed the line width
				// Check if we can break
				if (break_it != text.end())
				{
					// Had a break character, add break there 
					wrap_offsets.push_back(std::distance(text.begin(), break_it));

					// Restart from the character following the break
					// FIXME: could cache the advance we had from the last break position and use it
					current_char_it = break_it + 1;
					line_start_it = current_char_it;

					// Reset variables
					current_advance = 0.0f;
					break_it = text.end();
				}
				else
				{
					// No break character, have to split the word itself
					if (current_char_it == line_start_it)
					{
						// No room even for a single character, so we break right after it
						wrap_offsets.push_back(std::distance(text.begin(), current_char_it));
						++current_char_it;
					}
					else
					{
						// Break after the previous character
						wrap_offsets.push_back(std::distance(text.begin(), current_char_it - 1));
					}

					// Set the new line start
					line_start_it = current_char_it;

					// Reset variables
					current_advance = 0.0f;
					break_it = text.end();
				}
			}
			else
			{
				// Still have room, continue through the text
				if (is_character_a_break_character(current_character) == true)
				{
					// Found a break character
					// FIXME: at the moment we demand that the break char fits as well. Should we ignore that requirement for whitespace?
					break_it = current_char_it;
				}

				// Update the advance
				current_advance += static_cast<float>(current_font_glyph.advance) * render_info.scale;
				++current_char_it;
			}
		}

		return wrap_offsets;
	}

	FontHandle TextSystem::create_font(const FontInfo& font_info, std::span<const unsigned char> font_data_buffer)
	{
		// FreeType code based in part on: https://kevinboone.me/fbtextdemo.html
		// msdfgen logic adapted from https://github.com/Chlumsky/msdfgen/issues/117
		FTFontFaceWrapper font_face;
		if (FT_New_Memory_Face(m_ft_library, font_data_buffer.data(), static_cast<FT_Long>(font_data_buffer.size_bytes()), font_info.face_index, &font_face.ft_face) != 0)
		{
			// TODO: error!
			return FontHandle();
		}

		// Calculate parameters as per the font specs
		const double scale = font_info.size / font_face.ft_face->units_per_EM;
		constexpr float c_pixel_range = 4.0f;
		constexpr float c_glyph_padding = c_pixel_range * 0.5f;
		constexpr size_t c_pixel_size = sizeof(uint8_t) * 4;

		FontData font_data;
		// NOTE: using ascender 
		font_data.ascender = static_cast<float>(font_face.ft_face->ascender * scale);
		font_data.line_height = static_cast<float>(font_face.ft_face->height * scale);

		std::unordered_map<FT_ULong, Vadon::Utilities::DataRange> glyph_data_ranges;
		std::vector<uint8_t> glyph_temp_data_buffer;

		// First pass: gather the raw glyph data
		// NOTE: only gathering printable ASCII
		for (FT_UInt current_char_code = 32; current_char_code <= 126; ++current_char_code)
		{
			const FT_UInt glyph_index = FT_Get_Char_Index(font_face.ft_face, current_char_code);
			if (glyph_index == 0)
			{
				continue;
			}

			// Load character glyph data
			if (FT_Load_Glyph(font_face.ft_face, glyph_index, FT_LOAD_NO_SCALE | FT_LOAD_NO_BITMAP) != 0)
			{
				// TODO: error?
				continue;
			}

			// Valid character, gather data
			auto glyph_it = font_data.character_glyph_map.insert(std::make_pair(current_char_code, FontGlyph())).first;
			FontGlyph& current_glyph = glyph_it->second;

			// Store advance for all glyphs (to ensure we can position the text appropriately)
			current_glyph.advance = static_cast<int32_t>(font_face.ft_face->glyph->advance.x * scale);
			current_glyph.glyph_size = Vadon::Math::Vector2i{ 0, 0 }; // Start by assuming "invalid", set once we have valid data

			const FT_GlyphSlot& ft_glyph = font_face.ft_face->glyph;
			if (ft_glyph->format != FT_GLYPH_FORMAT_OUTLINE || (ft_glyph->outline.n_contours == 0))
			{
				// Whitespace, or does not have valid data for some other reason
				// TODO: some way to also render these?
				continue;
			}

			msdfgen::Shape glyph_shape;
			if(MSDFGenFTContext::readFreetypeOutline(glyph_shape, &ft_glyph->outline, scale) != 0)
			{
				// TODO: error?
				continue;
			}

			if ((glyph_shape.validate() == false) || (glyph_shape.contours.size() == 0))
			{
				// TODO: error?
				continue;
			}

			glyph_shape.normalize();
			glyph_shape.orientContours();

			const msdfgen::Shape::Bounds glyph_bounds = glyph_shape.getBounds();

			// Snap bounds to integer texture coords, add padding
			// (based on msdf-atlas-gen)
			const int glyph_left = static_cast<int>(std::floor(glyph_bounds.l - c_glyph_padding));
			const int glyph_bottom = static_cast<int>(std::floor(glyph_bounds.b - c_glyph_padding));
			const int glyph_right = static_cast<int>(std::ceil(glyph_bounds.r + c_glyph_padding));
			const int glyph_top = static_cast<int>(std::ceil(glyph_bounds.t + c_glyph_padding));

			current_glyph.glyph_size.x = glyph_right - glyph_left;
			current_glyph.glyph_size.y = glyph_top - glyph_bottom;

			// Generate the MSDF
			// FIXME: make all these other parameters tunable?
			msdfgen::edgeColoringSimple(glyph_shape, 3.0);
			msdfgen::Bitmap<float, 3> msdf_bitmap(current_glyph.glyph_size.x, current_glyph.glyph_size.y);
			msdfgen::generateMSDF(msdf_bitmap, glyph_shape, c_pixel_range, 1.0, msdfgen::Vector2(-glyph_left, -glyph_bottom));

			// Cache all the relevant glyph metadata
			Vadon::Utilities::DataRange current_glyph_data_range;

			current_glyph_data_range.count = msdf_bitmap.width() * msdf_bitmap.height() * c_pixel_size;
			current_glyph_data_range.offset = static_cast<int32_t>(glyph_temp_data_buffer.size());

			glyph_data_ranges.insert(std::make_pair(current_char_code, current_glyph_data_range));

			current_glyph.draw_offset.x = static_cast<int32_t>((glyph_left + glyph_right) * 0.5);
			current_glyph.draw_offset.y = static_cast<int32_t>((glyph_bottom + glyph_top) * 0.5);

			// Add the glyph bitmap to the buffer
			glyph_temp_data_buffer.insert(glyph_temp_data_buffer.end(), current_glyph_data_range.count, uint8_t{ 0 });

			for (int msdf_row = 0; msdf_row < msdf_bitmap.height(); ++msdf_row)
			{
				// NOTE: have to invert the Y axis, otherwise the glyphs will be upside down in the atlas
				const size_t dest_row = msdf_bitmap.height() - (msdf_row + 1);
				const size_t row_offset = current_glyph_data_range.offset + (dest_row * msdf_bitmap.width() * c_pixel_size);
				for (int msdf_col = 0; msdf_col < msdf_bitmap.width(); ++msdf_col)
				{
					size_t pixel_offset = row_offset + msdf_col * c_pixel_size;

					glyph_temp_data_buffer[pixel_offset] =
						msdfgen::pixelFloatToByte(msdf_bitmap(msdf_col, msdf_row)[0]);
					glyph_temp_data_buffer[pixel_offset + 1] =
						msdfgen::pixelFloatToByte(msdf_bitmap(msdf_col, msdf_row)[1]);
					glyph_temp_data_buffer[pixel_offset + 2] =
						msdfgen::pixelFloatToByte(msdf_bitmap(msdf_col, msdf_row)[2]);
					glyph_temp_data_buffer[pixel_offset + 3] = 255;
				}
			}
		}

		if (font_data.create_font_atlas() == false)
		{
			// TODO: error!
			return FontHandle();
		}

		std::vector<uint8_t> finalized_font_texture_data(font_data.texture_dimension * font_data.texture_dimension * sizeof(uint8_t) * 4, 0);

		for (const auto& current_glyph_pair : font_data.character_glyph_map)
		{
			const FontGlyph& current_glyph = current_glyph_pair.second;
			if (current_glyph.has_valid_draw_data() == false)
			{
				// "Empty" glyph, we won't add it to the atlas
				continue;
			}

			auto data_range_it = glyph_data_ranges.find(current_glyph_pair.first);
			VADON_ASSERT(data_range_it != glyph_data_ranges.end(), "Invalid data!");

			const Vadon::Utilities::DataRange& current_glyph_data_range = data_range_it->second;
			const int32_t texture_data_base_offset = current_glyph.texture_offset.y * font_data.texture_dimension + current_glyph.texture_offset.x;

			// Go over the data row-by-row
			for (int32_t current_row = 0; current_row < current_glyph.glyph_size.y; ++current_row)
			{
				// Copy the row into the destination
				const int32_t texture_row_offset = texture_data_base_offset + (current_row * font_data.texture_dimension);
				const int32_t glyph_row_offset = current_row * current_glyph.glyph_size.x;

				auto glyph_temp_data_begin = glyph_temp_data_buffer.begin() + current_glyph_data_range.offset + (glyph_row_offset * c_pixel_size);
				auto glyph_temp_data_end = glyph_temp_data_begin + (current_glyph.glyph_size.x * c_pixel_size);
				std::copy(glyph_temp_data_begin, glyph_temp_data_end, finalized_font_texture_data.begin() + (texture_row_offset * c_pixel_size));
			}
		}

		// Create font texture
		{
			Vadon::Render::RHI::TextureDescription texture_desc = {};
			texture_desc.width = static_cast<uint16_t>(font_data.texture_dimension);
			texture_desc.height = static_cast<uint16_t>(font_data.texture_dimension);
			texture_desc.depth = 1;
			texture_desc.mip_count = 1;
			texture_desc.layer_count = 1;
			texture_desc.format = Vadon::Render::RHI::Format::RGBA8_UNORM;
			texture_desc.sample_count = 1;
			texture_desc.usage = Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE;

			Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

			Vadon::Render::RHI::TextureHandle font_texture_handle = rhi_device.create_texture(texture_desc);
			if (font_texture_handle.is_valid() == false)
			{
				return FontHandle();
			}

			// Upload the data to the texture
			{
				// TODO: how to select queue?
				Vadon::Render::RHI::QueueHandle graphics_queue = rhi_device.get_queue(Vadon::Render::RHI::QueueType::GRAPHICS, 0);

				// TODO: create helper function which prepares upload desc from TextureData contents!
				Vadon::Render::RHI::TextureSubresourceUploadDescription subresource_desc = {};
				subresource_desc.data = finalized_font_texture_data.data();
				subresource_desc.slice_count = 1;
				subresource_desc.row_pitch = static_cast<uint32_t>(font_data.texture_dimension * c_pixel_size);
				subresource_desc.slice_pitch = static_cast<uint32_t>(finalized_font_texture_data.size());

				Vadon::Render::RHI::TextureUploadDescription upload_description = {};
				upload_description.texture = font_texture_handle;
				upload_description.subresources = { &subresource_desc, 1 };
				upload_description.after = { Vadon::Render::RHI::AccessFlags::SHADER_RESOURCE, Vadon::Render::RHI::ResourceLayout::SHADER_RESOURCE };

				rhi_device.upload_resource_data(graphics_queue, {}, { &upload_description, 1 });
			}

			font_data.texture_handle = font_texture_handle;
		}

		// All succesful, store the new font
		FontHandle new_font_handle = m_font_pool.add();
		FontData& new_font_data = m_font_pool.get(new_font_handle);
		new_font_data = std::move(font_data);

		return new_font_handle;
	}

	TextRenderData TextSystem::create_text_render_data(std::string_view text, const TextRenderInfo& render_info) const
	{
		TextRenderData render_data;

		const FontData& font_data = m_font_pool.get(render_info.font);
		render_data.font_texture = font_data.texture_handle;

		const float font_texture_dimension = static_cast<float>(font_data.texture_dimension);

		// NOTE: need to offset our texture coords by half a texel to avoid overlaps
		const Vadon::Math::Vector2 half_tex_offset = (Vadon::Math::Vector2_One * 0.5f) / Vadon::Math::Vector2(font_texture_dimension, font_texture_dimension);

		const std::vector<size_t> line_wrap_offsets = font_data.calculate_line_wrap_offsets(text, render_info);
		auto line_wrap_it = line_wrap_offsets.begin();

		// Generate glyphs corresponding to the characters in the text
		// NOTE: glyph offsets grow toward top right, but the "pen" logic uses window coords
		// We start the "pen" from the ascender, then push it down (negative Y) with each line
		Vector2 line_offset(0, -font_data.ascender * render_info.scale);
		size_t current_character_index = 0;
		for (char current_char : text)
		{
			// Generate the vertices from glyph info
			auto current_glyph_it = font_data.character_glyph_map.find(current_char);
			if (current_glyph_it == font_data.character_glyph_map.end())
			{
				// FIXME: have proper "missing glyph" logic!
				current_glyph_it = font_data.character_glyph_map.begin();
			}
			const FontGlyph& current_font_glyph = current_glyph_it->second;

			if (current_font_glyph.has_valid_draw_data() == true)
			{
				TextGlyph& current_render_glyph = render_data.glyphs.emplace_back();

				// Get the parameters for the vertices w.r.t draw origin
				const Vector2 draw_offset = Vector2(current_font_glyph.draw_offset) * render_info.scale;

				current_render_glyph.glyph_rect.position = line_offset + draw_offset;
				current_render_glyph.glyph_rect.size = Vector2(current_font_glyph.glyph_size) * render_info.scale;

				// Get the location in the texture atlas
				current_render_glyph.uv_rect.position = (Vector2(current_font_glyph.texture_offset) / font_texture_dimension) + half_tex_offset;
				current_render_glyph.uv_rect.size = (Vector2(current_font_glyph.glyph_size) / font_texture_dimension) - half_tex_offset;
			}

			if ((line_wrap_it != line_wrap_offsets.end()) && (*line_wrap_it == current_character_index))
			{
				// Reset horizontal offset, advance vertical offset
				line_offset.x = 0.0f;
				line_offset.y -= font_data.line_height * render_info.scale;

				++line_wrap_it;
			}
			else
			{
				// Advance the horizontal offset
				line_offset.x += current_font_glyph.advance * render_info.scale;
			}

			++current_character_index;
		}

		return render_data;
	}

	TextSystem::TextSystem(Vadon::Core::EngineCoreInterface& core)
		: Vadon::Render::TextSystem(core)
	{

	}

	bool TextSystem::initialize()
	{
		if (FT_Init_FreeType(&m_ft_library) != 0)
		{
			return false;
		}

		return true;
	}
}