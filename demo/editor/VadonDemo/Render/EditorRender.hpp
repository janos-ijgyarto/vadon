#ifndef VADONDEMO_RENDER_EDITORRENDER_HPP
#define VADONDEMO_RENDER_EDITORRENDER_HPP
#include <VadonDemo/Render/Component.hpp>
#include <Vadon/ECS/Entity/Entity.hpp>
#include <Vadon/Render/Frame/Graph.hpp>
#include <Vadon/Render/RHI/Device/Window.hpp>
#include <unordered_map>
namespace VadonDemo::Core
{
	class Editor;
}
namespace VadonEditor::Model
{
	class Scene;
}
namespace Vadon::Render::Canvas
{
	struct RenderContext;
}
namespace VadonDemo::Render
{
	class EditorRender
	{
	public:
		CanvasContextHandle get_scene_canvas_context(const VadonEditor::Model::Scene* active_scene);

		// TODO: unload unused resources!
		void init_entity(Vadon::ECS::EntityHandle entity);

		void load_texture_resource_data(TextureResourceID texture_id);
		void load_shader_resource_data(ShaderResourceID shader_id);
	private:
		EditorRender(Core::Editor& editor);

		bool initialize();
		bool init_frame_graph();

		void process_message(const char* data, size_t size);

		bool project_loaded();

		void update();

		void update_entity(Vadon::ECS::EntityHandle entity);
		void remove_entity(Vadon::ECS::EntityHandle entity);

		void update_background_sprite_entity(Vadon::ECS::EntityHandle entity);
		void update_fullscreen_effect_entity(Vadon::ECS::EntityHandle entity);

		void set_layers_dirty() { m_layers_dirty = true; }
		void update_dirty_layers();
		void update_editor_layer();

		Core::Editor& m_editor;
		
		Vadon::Render::FrameGraphHandle m_frame_graph;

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

		// TODO: more flexible system to allow multiple windows, etc.
		Vadon::Render::RHI::TextureHandle m_main_render_target;
		Vadon::Render::RHI::WindowHandle m_render_window;
		Vadon::Render::RHI::WindowTexture m_window_texture;

		RHIFrameData m_frame_data;
		
		std::unordered_map<const VadonEditor::Model::Scene*, CanvasContextHandle> m_scene_canvas_contexts;

		Vadon::Render::Canvas::LayerHandle m_editor_layer;
		Vadon::Render::Canvas::ItemHandle m_editor_item;

		bool m_layers_dirty;

		friend Core::Editor;
	};
}
#endif