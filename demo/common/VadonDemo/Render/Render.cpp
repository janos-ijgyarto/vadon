#include <VadonDemo/Render/Render.hpp>

#include <VadonDemo/Core/Core.hpp>

#include <VadonDemo/Render/Component.hpp>

#include <Vadon/ECS/World/World.hpp>

#include <Vadon/Model/Resource/ResourceSystem.hpp>

#include <Vadon/Render/Canvas/CanvasSystem.hpp>
#include <Vadon/Render/Canvas/CommandBuffer.hpp>

#include <Vadon/Render/RHI/RHISystem.hpp>
#include <Vadon/Render/RHI/Device/Device.hpp>

#include <Vadon/Render/Utilities/EmbeddedShader.hpp>

// TODO: implement base shaders for general-purpose fullscreen effects!
#include <VadonDemo/Render/CopyShader_VS.hpp>
#include <VadonDemo/Render/CopyShader_PS.hpp>

namespace
{
	Vadon::Render::Canvas::LayerFlags get_layer_flags_from_def(const VadonDemo::Render::CanvasLayerDefinition& layer_def)
	{
		Vadon::Render::Canvas::LayerFlags flags = Vadon::Render::Canvas::LayerFlags::NONE;
		if (layer_def.view_agnostic == true)
		{
			flags = Vadon::Render::Canvas::LayerFlags::VIEW_AGNOSTIC;
		}

		return flags;
	}
}

namespace VadonDemo::Render
{
	void Render::register_types(::Vadon::Foundation::TypeMetadataRegistry& metadata_registry)
	{
		CanvasLayerDefinition::register_resource(metadata_registry);
		TextureResource::register_resource(metadata_registry);
		ShaderResource::register_resource(metadata_registry);

		CanvasComponent::register_component(metadata_registry);
		SpriteTilingComponent::register_component(metadata_registry);
		FullscreenEffectComponent::register_component(metadata_registry);
	}

	CanvasContextHandle Render::create_canvas_context()
	{
		return m_context_pool.add();
	}

	Vadon::Render::Canvas::RenderContext& Render::get_context(CanvasContextHandle context_handle)
	{
		return m_context_pool.get(context_handle).render_context;
	}

	void Render::init_canvas_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity, CanvasContextHandle context_handle)
	{
		VADON_ASSERT(context_handle.is_valid() == true, "Must provide valid canvas context!"); 
		auto canvas_component = ecs_world.get_component_manager().get_component<CanvasComponent>(entity);
		VADON_ASSERT(canvas_component.is_valid() == true, "Entity does not have canvas component!");

		canvas_component->context_handle = context_handle;

		const Vadon::Render::Canvas::LayerHandle context_layer = get_context_layer(context_handle, canvas_component->layer_def);

		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();
		canvas_component->canvas_item = canvas_system.create_item(Vadon::Render::Canvas::ItemInfo{ .layer = context_layer, .z_order = canvas_component->z_order });
	}
		
	void Render::update_canvas_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity)
	{
		auto canvas_component = ecs_world.get_component_manager().get_component<CanvasComponent>(entity);
		if (canvas_component.is_valid() == false)
		{
			return;
		}

		VADON_ASSERT(canvas_component->context_handle.is_valid() == true, "Component must have valid canvas context!");
		VADON_ASSERT(canvas_component->canvas_item.is_valid() == true, "Component must have valid canvas item!");

		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();
		
		const Vadon::Render::Canvas::LayerHandle context_layer = get_context_layer(canvas_component->context_handle, canvas_component->layer_def);
		canvas_system.set_item_layer(canvas_component->canvas_item, context_layer);

		// Update item state
		canvas_system.set_item_visible(canvas_component->canvas_item, canvas_component->visible);
		canvas_system.set_item_z_order(canvas_component->canvas_item, canvas_component->z_order);
	}

	void Render::remove_canvas_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity)
	{
		auto canvas_component = ecs_world.get_component_manager().get_component<CanvasComponent>(entity);
		if (canvas_component.is_valid() == false)
		{
			return;
		}

		if (canvas_component->canvas_item.is_valid() == false)
		{
			return;
		}

		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();
		canvas_system.remove_item(canvas_component->canvas_item);
		canvas_component->canvas_item.invalidate();
	}

	void Render::update_layer_definition(CanvasLayerDefHandle layer_def_handle)
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();
		const CanvasLayerDefinition* layer_definition = resource_system.get_resource(layer_def_handle);

		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

		for (auto context_pair : m_context_pool)
		{
			CanvasContextData* current_context = context_pair.second;
			for (Vadon::Render::Canvas::LayerHandle current_context_layer : current_context->render_context.layers)
			{
				auto layer_def_it = current_context->layer_definitions.find(current_context_layer.handle.to_uint());
				VADON_ASSERT(layer_def_it != current_context->layer_definitions.end(), "Cannot find layer definition!");
				if (layer_def_it->second == layer_def_handle)
				{
					canvas_system.set_layer_flags(current_context_layer, get_layer_flags_from_def(*layer_definition));
					sort_context_layers(*current_context);
					break;
				}
			}
		}
	}

	void Render::init_sprite_tiling_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity)
	{
		auto sprite_component = ecs_world.get_component_manager().get_component<SpriteTilingComponent>(entity);
		VADON_ASSERT(sprite_component.is_valid() == true, "Cannot find component!");

		// TODO: any other initialization?
		sprite_component->reset_rect();
	}

	void Render::update_sprite_tiling_entity(const Vadon::ECS::TypedComponentHandle<CanvasComponent>& canvas_component, Vadon::ECS::TypedComponentHandle<SpriteTilingComponent>& sprite_component, const Vadon::Render::Rectangle& culling_rect)
	{
		if (canvas_component->canvas_item.is_valid() == false)
		{
			return;
		}

		if (sprite_component->texture.is_valid() == false)
		{
			return;
		}

		const Vadon::Render::Vector2 extent = culling_rect.size * 0.5f;
		const Vadon::Render::Vector2 min = culling_rect.position - extent;
		const Vadon::Render::Vector2 max = culling_rect.position + extent;

		const Vadon::Render::Vector2i min_index = glm::floor(min / sprite_component->tile_size);
		const Vadon::Render::Vector2i max_index = Vadon::Render::Vector2i(glm::floor(max / sprite_component->tile_size)) + Vadon::Render::Vector2i{ 1, 1 };

		if ((sprite_component->tile_rect.position == min_index) && (sprite_component->tile_rect.size == (max_index - min_index)))
		{
			// Sprite hasn't changed
			return;
		}

		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

		Vadon::Render::Canvas::CommandBuffer& command_buffer = canvas_system.get_item_command_buffer(canvas_component->canvas_item);
		command_buffer.clear();

		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();

		const TextureResourceHandle texture_handle = resource_system.load_resource(sprite_component->texture);
		const TextureResource* sprite_texture = resource_system.get_resource(texture_handle);
		if (sprite_texture->texture.is_valid() == false)
		{
			// No valid sprite texture
			return;
		}

		Vadon::Render::Canvas::Sprite sprite;
		sprite.dimensions.size = sprite_component->tile_size;
		sprite.texture = sprite_texture->texture;
		const Vadon::Render::Vector2 tile_offset = sprite_component->tile_size * 0.5f;
		for (int current_x = min_index.x; current_x < max_index.x; ++current_x)
		{
			for (int current_y = min_index.y; current_y < max_index.y; ++current_y)
			{
				sprite.dimensions.position = Vadon::Render::Vector2(current_x, current_y) * sprite_component->tile_size + tile_offset;
				command_buffer.draw_sprite(sprite);
			}
		}

		sprite_component->tile_rect.position = min_index;
		sprite_component->tile_rect.size = max_index - min_index;
	}

	void Render::remove_sprite_tiling_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity)
	{
		// TODO: reference counting for resources so we unload a texture once nothing is referencing it
		auto canvas_component = ecs_world.get_component_manager().get_component<CanvasComponent>(entity);
		if (canvas_component.is_valid() == true)
		{
			Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
			Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

			Vadon::Render::Canvas::CommandBuffer& command_buffer = canvas_system.get_item_command_buffer(canvas_component->canvas_item);
			command_buffer.clear();
		}
	}

	void Render::init_fullscreen_effect_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity)
	{
		auto fullscreen_component = ecs_world.get_component_manager().get_component<FullscreenEffectComponent>(entity);
		VADON_ASSERT(fullscreen_component.is_valid() == true, "Entity does not have fullscreen component!");

		// TODO: anything?
	}

	void Render::update_fullscreen_effect_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity)
	{
		auto fullscreen_component = ecs_world.get_component_manager().get_component<FullscreenEffectComponent>(entity);
		if (fullscreen_component.is_valid() == false)
		{
			return;
		}

		VADON_ASSERT(fullscreen_component->shader.is_valid() == true, "Component must have valid shader!");

		// TODO: anything to do?
	}

	void Render::remove_fullscreen_effect_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity)
	{
		auto fullscreen_component = ecs_world.get_component_manager().get_component<FullscreenEffectComponent>(entity);
		if (fullscreen_component.is_valid() == false)
		{
			return;
		}

		if (fullscreen_component->shader.is_valid() == false)
		{
			return;
		}

		// TODO: implement refcounting where if the shader is no longer referenced, we unload it
	}

	bool Render::init_texture_resource(TextureResourceID texture_id) const
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();

		const TextureResourceHandle texture_handle = resource_system.load_resource(texture_id);
		TextureResource* texture_resource = resource_system.get_resource(texture_handle);
		if(texture_resource->texture.is_valid() == true)
		{ 
			// Texture already loaded
			return true;
		}

		if (texture_resource->texture_file.is_valid() == false)
		{
			// Nothing to do
			return false;
		}

		TextureResource resource_data;

		const Vadon::Core::FileInfo texture_file_info = resource_system.get_file_resource_info(texture_resource->texture_file);
		if (texture_file_info.is_valid() == false)
		{
			return false;
		}

		Vadon::Core::RawFileDataBuffer texture_file_buffer;
		if (resource_system.load_file_resource_data(texture_resource->texture_file, texture_file_buffer) == false)
		{
			return false;
		}

		Vadon::Render::RHI::RHISystem& rhi_system = engine_core.get_system<Vadon::Render::RHI::RHISystem>();

		std::unique_ptr<const Vadon::Render::RHI::TextureData> texture_data;
		{
			const Vadon::Render::RHI::TextureData* texture_data_ptr = rhi_system.load_dds_texture(texture_file_buffer.data(), texture_file_buffer.size());
			if (texture_data_ptr == nullptr)
			{
				// TODO: log error?
				return false;
			}

			texture_data.reset(texture_data_ptr);
		}

		Vadon::Render::RHI::TextureDescription texture_desc = {};
		texture_desc.type = texture_data->get_type();
		texture_desc.format = texture_data->get_format();
		texture_desc.usage = Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE;

		texture_desc.width = static_cast<uint16_t>(texture_data->get_width());
		texture_desc.height = static_cast<uint16_t>(texture_data->get_height());
		texture_desc.depth = static_cast<uint16_t>(texture_data->get_depth());
		texture_desc.mip_count = static_cast<uint16_t>(texture_data->get_mip_count());
		texture_desc.layer_count = static_cast<uint16_t>(texture_data->get_layer_count());
		texture_desc.sample_count = 1;

		Vadon::Render::RHI::Device& rhi_device = rhi_system.get_device();
		Vadon::Render::RHI::TextureHandle rhi_texture_handle = rhi_device.create_texture(texture_desc);
		
		// Upload the data to the texture
		{
			// TODO: how to select queue?
			Vadon::Render::RHI::QueueHandle graphics_queue = rhi_device.get_queue(Vadon::Render::RHI::QueueType::GRAPHICS, 0);

			std::vector<Vadon::Render::RHI::TextureSubresourceUploadDescription> subresource_descs;
			subresource_descs.reserve(texture_desc.layer_count * texture_desc.mip_count);
			for (uint16_t layer_index = 0; layer_index < texture_desc.layer_count; ++layer_index)
			{
				for (uint16_t mip_index = 0; mip_index < texture_desc.mip_count; ++mip_index)
				{
					// FIXME: allow using multiple layers/mips?
					const Vadon::Render::RHI::TextureLayerData layer_data = texture_data->get_layer_data(mip_index, layer_index);
					if (layer_data.is_valid() == false)
					{
						// TODO: log error?
						return false;
					}

					Vadon::Render::RHI::TextureSubresourceUploadDescription current_desc = {};
					current_desc.data = layer_data.data;
					current_desc.slice_count = 1;
					current_desc.row_pitch = layer_data.row_pitch;
					current_desc.slice_pitch = layer_data.slice_pitch;

					subresource_descs.push_back(current_desc);
				}
			}

			Vadon::Render::RHI::TextureUploadDescription upload_description = {};
			upload_description.texture = rhi_texture_handle;
			upload_description.subresources = { subresource_descs.data(), subresource_descs.size() };
			upload_description.after = { Vadon::Render::RHI::AccessFlags::SHADER_RESOURCE, Vadon::Render::RHI::ResourceLayout::SHADER_RESOURCE };

			rhi_device.upload_resource_data(graphics_queue, {}, { &upload_description, 1 });
		}

		texture_resource->texture = rhi_texture_handle;
		return true;
	}

	void Render::unload_texture_resource(TextureResourceID texture_id, uint64_t frame_index)
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();

		const TextureResourceHandle texture_handle = resource_system.load_resource(texture_id);
		TextureResource* texture_resource = resource_system.get_resource(texture_handle);
		if (texture_resource->texture.is_valid() == false)
		{
			// Nothing to do
			return;
		}

		// Unload previous texture
		TextureRemoveEntry remove_entry = {};
		remove_entry.frame_index = frame_index;
		remove_entry.texture = texture_resource->texture;

		texture_resource->texture.invalidate();

		m_texture_remove_queue.push_back(remove_entry);
	}

	bool Render::init_shader_resource(ShaderResourceID /*shader_id*/) const
	{
		// TODO!
		return false;
	}

	void Render::unload_shader_resource(ShaderResourceID /*shader_id*/)
	{
		// TODO!
	}

	void Render::update(uint64_t frame_index)
	{
		constexpr uint64_t c_deferred_remove_delay = 3;
		
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::RHI::RHISystem& rhi_system = engine_core.get_system<Vadon::Render::RHI::RHISystem>();
		Vadon::Render::RHI::Device& rhi_device = rhi_system.get_device();

		for (size_t entry_index = 0; entry_index < m_texture_remove_queue.size();)
		{
			TextureRemoveEntry& current_entry = m_texture_remove_queue[entry_index];
			if (frame_index > (current_entry.frame_index + c_deferred_remove_delay))
			{
				rhi_device.remove_texture(current_entry.texture);
				m_texture_remove_queue[entry_index] = m_texture_remove_queue.back();
				m_texture_remove_queue.pop_back();
			}
			else
			{
				++entry_index;
			}
		}
	}

	FullscreenCopyRootConstants Render::get_copy_root_constants(Vadon::Render::RHI::TextureHandle source_texture_handle) const
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::RHI::RHISystem& rhi_system = engine_core.get_system<Vadon::Render::RHI::RHISystem>();
		Vadon::Render::RHI::Device& rhi_device = rhi_system.get_device();

		FullscreenCopyRootConstants constants = {};
		constants.source_index = rhi_device.get_texture_heap_index(source_texture_handle, Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE);
		constants.sampler_index = rhi_device.get_sampler_heap_index(m_fullscreen_copy_sampler);

		return constants;
	}

	Render::Render(VadonDemo::Core::Core& core)
		: m_core(core)
	{

	}

	bool Render::initialize()
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::RHI::RHISystem& rhi_system = engine_core.get_system<Vadon::Render::RHI::RHISystem>();
		Vadon::Render::RHI::Device& rhi_device = rhi_system.get_device();

		const Vadon::Render::RHI::DeviceDescription device_desc = rhi_device.get_description();

		// Fullscreen copy shader
		{
			Vadon::Render::RHI::ShaderStageDescription shader_stages[2] = {};
			{
				const Vadon::Render::EmbeddedShaderData vs_data = VADON_GET_EMBEDDED_SHADER_DATA(ShaderVS);
				const size_t vs_index = vs_data.get_shader_index(Vadon::Render::RHI::DeviceDescription::get_graphics_api_name(device_desc.graphics_api));
				VADON_ASSERT(vs_index != size_t(-1), "Shader not compiled!");

				shader_stages[0].stage = Vadon::Render::RHI::PipelineStageFlags::VERTEX_SHADER;
				shader_stages[0].bytecode = std::span<const char>(vs_data.shader_data + vs_data.get_shader_data_offset(vs_index), vs_data.shader_data_sizes[vs_index]);
			}

			{
				const Vadon::Render::EmbeddedShaderData ps_data = VADON_GET_EMBEDDED_SHADER_DATA(ShaderPS);
				const size_t ps_index = ps_data.get_shader_index(Vadon::Render::RHI::DeviceDescription::get_graphics_api_name(device_desc.graphics_api));
				VADON_ASSERT(ps_index != size_t(-1), "Shader not compiled!");

				shader_stages[1].stage = Vadon::Render::RHI::PipelineStageFlags::PIXEL_SHADER;
				shader_stages[1].bytecode = std::span<const char>(ps_data.shader_data + ps_data.get_shader_data_offset(ps_index), ps_data.shader_data_sizes[ps_index]);
			}

			// FIXME: get RT info from config?
			Vadon::Render::RHI::ShaderRenderTargetInfo shader_rts[] = {
				{
					.format = Vadon::Render::RHI::Format::RGBA8_UNORM,
					.write_mask = Vadon::Render::RHI::BlendColorWriteMask::COLOR_RGBA
				}
			};

			// First create default shader
			Vadon::Render::RHI::GraphicsShaderDescription shader_desc = {};
			shader_desc.stages = shader_stages;
			shader_desc.input_assembly.topology = Vadon::Render::RHI::Topology::TRIANGLE_LIST;
			shader_desc.output_merger.render_targets = shader_rts;
			shader_desc.rasterizer.fill_mode = Vadon::Render::RHI::RasterizerFillMode::SOLID;

			m_fullscreen_copy_shader = rhi_device.create_graphics_shader(shader_desc);
			if (m_fullscreen_copy_shader.is_valid() == false)
			{
				return false;
			}
		}

		// Copy sampler
		{
			Vadon::Render::RHI::SamplerDescription sampler_description = {};
			sampler_description.filters.min = Vadon::Render::RHI::SamplerFilter::LINEAR;
			sampler_description.filters.mag = Vadon::Render::RHI::SamplerFilter::LINEAR;
			sampler_description.filters.mip = Vadon::Render::RHI::SamplerFilter::LINEAR;

			sampler_description.address_modes.u = Vadon::Render::RHI::SamplerAddressMode::CLAMP_TO_EDGE;
			sampler_description.address_modes.v = Vadon::Render::RHI::SamplerAddressMode::CLAMP_TO_EDGE;
			sampler_description.address_modes.w = Vadon::Render::RHI::SamplerAddressMode::CLAMP_TO_EDGE;

			m_fullscreen_copy_sampler = rhi_device.create_sampler(sampler_description);
		}

		return true;
	}

	void Render::global_config_updated()
	{
		// TODO: anything?
	}

	Vadon::Render::Canvas::LayerHandle Render::get_context_layer(CanvasContextHandle context_handle, CanvasLayerDefID layer_def_id)
	{
		if (layer_def_id.is_valid() == false)
		{
			return Vadon::Render::Canvas::LayerHandle();
		}

		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();
		const CanvasLayerDefHandle layer_def_handle = resource_system.load_resource(layer_def_id);

		CanvasContextData& context_data = m_context_pool.get(context_handle);
		VADON_ASSERT(context_data.layer_definitions.size() == context_data.render_context.layers.size(), "Mismatch between layers and definitions!");
		for (const auto& layer_pair : context_data.layer_definitions)
		{
			if (layer_def_handle == layer_pair.second)
			{
				Vadon::Render::Canvas::LayerHandle layer_handle;
				layer_handle.handle.from_uint(layer_pair.first);
				return layer_handle;
			}
		}

		// Layer not in context, add it
		const CanvasLayerDefinition* layer_definition = resource_system.get_resource(layer_def_handle);

		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();
		const Vadon::Render::Canvas::LayerFlags layer_flags = get_layer_flags_from_def(*layer_definition);

		Vadon::Render::Canvas::LayerHandle new_layer_handle = canvas_system.create_layer(Vadon::Render::Canvas::LayerInfo{ .flags = layer_flags });
		context_data.layer_definitions[new_layer_handle.handle.to_uint()] = layer_def_handle;
		context_data.render_context.layers.push_back(new_layer_handle);

		sort_context_layers(context_data);

		return new_layer_handle;
	}

	void Render::sort_context_layers(CanvasContextData& context)
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();
		std::sort(context.render_context.layers.begin(), context.render_context.layers.end(),
			[&context, &resource_system](const Vadon::Render::Canvas::LayerHandle& lhs, const Vadon::Render::Canvas::LayerHandle& rhs)
			{
				auto lhs_def_it = context.layer_definitions.find(lhs.handle.to_uint());
				VADON_ASSERT(lhs_def_it != context.layer_definitions.end(), "Cannot find layer definition!");
				auto rhs_def_it = context.layer_definitions.find(rhs.handle.to_uint());
				VADON_ASSERT(rhs_def_it != context.layer_definitions.end(), "Cannot find layer definition!");

				const CanvasLayerDefinition* lhs_definition = resource_system.get_resource(lhs_def_it->second);
				const CanvasLayerDefinition* rhs_definition = resource_system.get_resource(rhs_def_it->second);

				// Lower priority should go first, since last to be drawn is placed on top
				return lhs_definition->priority < rhs_definition->priority;
			}
		);
	}
}