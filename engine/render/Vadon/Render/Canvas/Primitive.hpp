#ifndef VADON_RENDER_CANVAS_PRIMITIVE_HPP
#define VADON_RENDER_CANVAS_PRIMITIVE_HPP
#include <Vadon/Render/Canvas/Material.hpp>
#include <Vadon/Render/RHI/Resource/Texture.hpp>
#include <Vadon/Render/Utilities/Vector.hpp>
#include <Vadon/Render/Utilities/Rectangle.hpp>
#include <vector>
namespace Vadon::Render::Canvas
{
	struct PrimitiveBase
	{
		Vadon::Render::Canvas::MaterialHandle material;
		RenderState render_state;
	};

	struct TriangleVertex
	{
		Vector2 position = { 0,0 };
		Vector2 uv = { 0, 0 };
		Vadon::Math::ColorRGBA color = Vadon::Math::Color_White;
	};

	struct Triangle : public PrimitiveBase
	{
		TriangleVertex points[3];
		Vadon::Render::RHI::TextureHandle texture;
	};

	// Utility primitive for when we just want to have a colored quad
	// Optionally an "outline" instead of the filled rectangle
	struct Rectangle : public PrimitiveBase
	{
		Render::Rectangle dimensions = { .position = Vector2_Zero, .size = Vector2_One };
		float rotation = 0.0f;

		Vadon::Math::ColorRGBA color = Vadon::Math::Color_White;
		bool filled = true; // TODO: replace with flags?
		float thickness = 1.0f;
	};

	struct Circle : public PrimitiveBase
	{
		Vector2 position = { 0,0 };
		float radius = 1.0f;
		Vadon::Math::ColorRGBA color = Vadon::Math::Color_White;
		Render::Rectangle uv_dimensions = { .position = Vector2_Zero, .size = Vector2_One };
	};

	// Utility primitive for when we just want a textured quad
	struct Sprite : public PrimitiveBase
	{
		Render::Rectangle dimensions = { .position = Vector2_Zero, .size = Vector2_One };
		float rotation = 0.0f;

		Render::Rectangle uv_dimensions = { .position = Vector2_Zero, .size = Vector2_One };
		Vadon::Math::ColorRGBA color = Vadon::Math::Color_White;

		Vadon::Render::RHI::TextureHandle texture;
	};

	using SpriteList = std::vector<Sprite>;
}
#endif