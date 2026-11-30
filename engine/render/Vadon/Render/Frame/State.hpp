#ifndef VADON_RENDER_FRAME_STATE_HPP
#define VADON_RENDER_FRAME_STATE_HPP
#include <Vadon/Math/Rectangle.hpp>
#include <span>
namespace Vadon::Render
{
	using ScissorRectangle = Vadon::Math::RectangleInt;

	struct Viewport
	{
		Vadon::Math::Rectangle rectangle;
		Vadon::Math::Vector2 depth_min_max;
	};
}
#endif