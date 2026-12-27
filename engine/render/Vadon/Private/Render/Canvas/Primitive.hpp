#ifndef VADON_PRIVATE_RENDER_CANVAS_PRIMITIVE_HPP
#define VADON_PRIVATE_RENDER_CANVAS_PRIMITIVE_HPP
#include <Vadon/Render/Canvas/Primitive.hpp>
#include <Vadon/Private/Render/Utilities/Vector.hpp>

#include <Vadon/Utilities/Enum/EnumClass.hpp>
namespace Vadon::Private::Render::Canvas
{
	using Triangle = Vadon::Render::Canvas::Triangle;
	using Rectangle = Vadon::Render::Canvas::Rectangle;
	using Circle = Vadon::Render::Canvas::Circle;
	using Sprite = Vadon::Render::Canvas::Sprite;
	using SpriteList = Vadon::Render::Canvas::SpriteList;

	enum class PrimitiveType : uint32_t
	{
		TRIANGLE,
		RECTANGLE_FILL,
		RECTANGLE_OUTLINE,
		CIRCLE,
		SPRITE,
		INVALID
	};

	struct alignas(16) PrimitiveHeader
	{
		uint32_t info;
		uint32_t textures[3];
	};

	// TODO: might be easier to just use a union?
	struct PrimitiveInfo
	{
		PrimitiveType type = PrimitiveType::INVALID;
		uint32_t layer = 0;
		uint32_t material = 0;
		uint32_t textures[3];

		static constexpr uint32_t c_layer_index_width = 8;
		static constexpr uint32_t c_material_index_width = 16;

		static constexpr uint32_t c_layer_index_mask = (1 << c_layer_index_width) - 1;
		static constexpr uint32_t c_material_index_mask = (1 << c_material_index_width) - 1;

		PrimitiveHeader to_header() const
		{
			PrimitiveHeader header = {};
			header.info = layer & c_layer_index_mask;

			header.info |= (material & c_material_index_mask) << c_layer_index_width;
			header.info |= Vadon::Utilities::to_integral(type) << (c_layer_index_width + c_material_index_width);

			memcpy(header.textures, textures, sizeof(textures[0]));

			return header;
		}
	};

	struct alignas(16) PrimitiveVertex
	{
		Vector2 position = { 0, 0 };
		Vector2 uv = { 0, 0 };
	};

	struct alignas(16) TrianglePrimitiveData
	{
		PrimitiveVertex points[3];
		Vector3u color = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
		uint32_t _padding;
	};

	struct alignas(16) PrimitiveRectangle
	{
		Vector2 position = { 0, 0 };
		Vector2 size = { 0, 0 };
	};

	struct alignas(16) CirclePrimitiveData
	{
		Vector2 position = { 0, 0 };
		uint32_t color;
		float radius;
		PrimitiveRectangle uv_dimensions;
	};

	// NOTE: this is only used during the command buffer phase,
	// the shader interprets filled vs outline rectangles as different primitives
	enum class RectanglePrimitiveFlags : uint32_t
	{
		FILLED = 1 << 0,
		DEFAULT = FILLED
	};

	struct alignas(16) RectanglePrimitiveData
	{
		PrimitiveRectangle dimensions;

		uint32_t color = 0xFFFFFFFF;
		float thickness = 1.0f;
		float rotation = 0.0f;
		uint32_t _padding;
	};

	struct alignas(16) SpritePrimitiveData
	{
		uint32_t color = 0xFFFFFFF;
		float rotation = 0.0f;
		float _padding[2];

		PrimitiveRectangle dimensions;
		PrimitiveRectangle uv_dimensions;
	};
}
#endif