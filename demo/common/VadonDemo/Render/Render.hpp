#ifndef VADONDEMO_RENDER_RENDER_HPP
#define VADONDEMO_RENDER_RENDER_HPP
#include <VadonDemo/VadonDemoCommon.hpp>

#include <VadonDemo/Render/Component.hpp>

#include <Vadon/ECS/Component/Component.hpp>
#include <Vadon/Render/Canvas/Context.hpp>
#include <Vadon/Render/RHI/Resource/Sampler.hpp>
#include <Vadon/Utilities/Container/ObjectPool/Pool.hpp>

#include <unordered_map>
namespace Vadon::Foundation
{
	class TypeMetadataRegistry;
}
namespace Vadon::Core
{
	struct FileSystemPath;
}
namespace Vadon::ECS
{
	class World;
}
namespace Vadon::Render::Canvas
{
	class CanvasSystem;
	struct Camera;
}
namespace VadonDemo::Core
{
	class Core;
}
namespace VadonDemo::Render
{
	struct alignas(16) FullscreenCopyRootConstants
	{
		uint32_t source_index;
		uint32_t sampler_index;
		uint32_t _padding[2];
	};

	class Render
	{
	public:
		static void register_types(::Vadon::Foundation::TypeMetadataRegistry& metadata_registry);

		// NOTE: each new Context will create its own Layer instances
		VADONDEMO_API CanvasContextHandle create_canvas_context();
		VADONDEMO_API Vadon::Render::Canvas::RenderContext& get_context(CanvasContextHandle context_handle);

		VADONDEMO_API void init_canvas_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity, CanvasContextHandle context_handle);
		VADONDEMO_API void update_canvas_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity);
		VADONDEMO_API void remove_canvas_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity);

		VADONDEMO_API void update_layer_definition(CanvasLayerDefHandle layer_def_handle);

		VADONDEMO_API void init_sprite_tiling_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity);
		VADONDEMO_API void update_sprite_tiling_entity(const Vadon::ECS::TypedComponentHandle<CanvasComponent>& canvas_component, Vadon::ECS::TypedComponentHandle<SpriteTilingComponent>& sprite_component, const Vadon::Render::Rectangle& culling_rect);
		VADONDEMO_API void remove_sprite_tiling_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity);

		VADONDEMO_API void init_fullscreen_effect_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity);
		VADONDEMO_API void update_fullscreen_effect_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity);
		VADONDEMO_API void remove_fullscreen_effect_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity);

		VADONDEMO_API bool init_texture_resource(TextureResourceID texture_id) const;
		VADONDEMO_API void unload_texture_resource(TextureResourceID texture_id, uint64_t frame_index);

		VADONDEMO_API bool init_shader_resource(ShaderResourceID shader_id) const;
		VADONDEMO_API void unload_shader_resource(ShaderResourceID shader_id);

		VADONDEMO_API void update(uint64_t frame_index);

		VADONDEMO_API FullscreenCopyRootConstants get_copy_root_constants(Vadon::Render::RHI::TextureHandle source_texture_handle) const;
		Vadon::Render::RHI::GraphicsShaderHandle get_copy_shader() const { return m_fullscreen_copy_shader; }
	private:
		struct CanvasContextData
		{
			Vadon::Render::Canvas::RenderContext render_context;
			std::unordered_map<uint64_t, CanvasLayerDefHandle> layer_definitions;
		};

		struct TextureRemoveEntry
		{
			uint64_t frame_index;
			Vadon::Render::RHI::TextureHandle texture;
		};

		Render(VadonDemo::Core::Core& core);

		bool initialize();
		void global_config_updated();

		Vadon::Render::Canvas::LayerHandle get_context_layer(CanvasContextHandle context_handle, CanvasLayerDefID layer_def_id);
		
		void sort_context_layers(CanvasContextData& context);

		VadonDemo::Core::Core& m_core;

		Vadon::Utilities::ObjectPool<CanvasContext, CanvasContextData> m_context_pool;

		std::vector<TextureRemoveEntry> m_texture_remove_queue;

		Vadon::Render::RHI::SamplerHandle m_fullscreen_copy_sampler;
		Vadon::Render::RHI::GraphicsShaderHandle m_fullscreen_copy_shader;

		friend Core::Core;
	};
}
#endif