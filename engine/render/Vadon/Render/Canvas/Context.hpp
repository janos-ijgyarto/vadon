#ifndef VADON_RENDER_CANVAS_CONTEXT_HPP
#define VADON_RENDER_CANVAS_CONTEXT_HPP
#include <Vadon/Render/Canvas/Layer.hpp>
#include <Vadon/Render/Utilities/Rectangle.hpp>

#include <Vadon/Render/Frame/State.hpp>

#include <Vadon/Render/RHI/Resource/Texture.hpp>

namespace Vadon::Render::Canvas
{
	struct Camera
	{
		Vadon::Render::Rectangle view_rectangle;
		float zoom = 1.0f;
	};

	struct Viewport
	{
		Vadon::Render::Viewport viewport_params;
		Vadon::Render::RHI::TextureHandle target;
	};

	struct RenderContext
	{
		Camera camera;
		std::vector<LayerHandle> layers;
		std::vector<Viewport> viewports;
	};
}
#endif