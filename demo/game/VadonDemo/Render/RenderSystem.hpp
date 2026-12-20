#ifndef VADONDEMO_RENDER_RENDERSYSTEM_HPP
#define VADONDEMO_RENDER_RENDERSYSTEM_HPP
#include <VadonDemo/Render/Component.hpp>
#include <Vadon/ECS/Entity/Entity.hpp>
#include <Vadon/Render/Frame/Graph.hpp>
#include <Vadon/Render/RHI/Device/Window.hpp>
namespace Vadon::Render::Canvas
{
	struct RenderContext;
}
namespace VadonDemo::Core
{
	class GameCore;
}
namespace VadonDemo::Render
{
	class RenderSystem
	{
	public:
		~RenderSystem();

		Vadon::Render::Canvas::RenderContext& get_canvas_context();

		Vadon::Math::Vector2i map_to_game_viewport(const Vadon::Math::Vector2i& position) const;

		void load_texture_resource(TextureResourceID texture_id);
		void load_shader_resource(ShaderResourceID shader_id);
	private:
		RenderSystem(Core::GameCore& game_core);

		bool initialize();
		bool init_frame_graph();

		void update_view_rect(const Vadon::Math::Vector2i& window_size);

		void init_entity(Vadon::ECS::EntityHandle entity);

		void update();
		void process_platform_events();
		void remove_entity(Vadon::ECS::EntityHandle entity);

		struct RHIFrame
		{
			Vadon::Render::RHI::CommandAllocatorHandle command_allocator;
			Vadon::Render::RHI::CommandListHandle command_list;
		};

		struct RHIFrameData
		{
			std::array<RHIFrame, 3> frames;
			uint64_t frame_counter = 0;
			Vadon::Render::RHI::FenceHandle frame_fence;

			size_t get_queued_frame_count() const { return frames.size(); }
		};

		Core::GameCore& m_game_core;
		Vadon::Render::FrameGraphHandle m_frame_graph;

		RHIFrameData m_frame_data;

		Vadon::Render::RHI::TextureHandle m_main_render_target;
		Vadon::Render::RHI::WindowHandle m_render_window;
		Vadon::Render::RHI::WindowTexture m_window_texture;
		
		Vadon::Math::Rectangle m_game_view_rect; // NOTE: this is the scaled final view rect that the player sees w.r.t the window

		CanvasContextHandle m_canvas_context;

		std::unordered_map<std::string, TextureResource> m_textures;

		friend Core::GameCore;
	};
}
#endif