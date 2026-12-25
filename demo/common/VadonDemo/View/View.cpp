#include <VadonDemo/View/View.hpp>

#include <VadonDemo/Core/Core.hpp>
#include <VadonDemo/Model/Component.hpp>
#include <VadonDemo/Model/Weapon/Component.hpp>
#include <VadonDemo/View/Component.hpp>
#include <VadonDemo/Render/Component.hpp>

#include <Vadon/ECS/Component/Registry.hpp>
#include <Vadon/ECS/World/World.hpp>

#include <Vadon/Model/Animation/EntityAnimation.hpp>

#include <Vadon/Render/Canvas/CanvasSystem.hpp>
#include <Vadon/Render/Canvas/CommandBuffer.hpp>

#include <Vadon/Model/Resource/ResourceSystem.hpp>
#include <Vadon/Model/Scene/SceneSystem.hpp>

namespace
{
	// FIXME: this is used to determine whether we need alpha blending
	// Should we somehow move this to the Render system?
	bool color_has_transparency(const Vadon::Math::ColorRGBA& color)
	{
		return (color.value >> 24) < 0xFF;
	}

	Vadon::ECS::EntityHandle recursive_find_entity_by_id(Vadon::ECS::World& ecs_world, const Vadon::ECS::EntityHandle& root_entity, const Vadon::Model::SceneID& scene_id, const ::Vadon::Foundation::UUID& entity_id)
	{
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();
		auto scene_component = component_manager.get_component<Vadon::Model::SceneComponent>(root_entity);
		if (scene_component.is_valid() == true)
		{
			if (scene_component->scene_info.scene_id == scene_id)
			{
				if (scene_component->scene_info.entity_id == entity_id)
				{
					return root_entity;
				}
			}
			else if (scene_component->parent_scene_info.scene_id == scene_id)
			{
				if (scene_component->parent_scene_info.entity_id == entity_id)
				{
					return root_entity;
				}
			}
		}

		const Vadon::ECS::EntityManager& entity_manager = ecs_world.get_entity_manager();
		const Vadon::ECS::EntityList child_entities = entity_manager.get_children(root_entity);
		for (const Vadon::ECS::EntityHandle& current_child : child_entities)
		{
			const Vadon::ECS::EntityHandle found_child = recursive_find_entity_by_id(ecs_world, current_child, scene_id, entity_id);
			if (found_child.is_valid() == true)
			{
				return found_child;
			}
		}

		return Vadon::ECS::EntityHandle{};
	}

	// FIXME: move all this logic to a shared API!
	// FIXME2: this needs more improvement, can give the wrong result if an Entity
	// dynamically added multiple instantiations of the same sub-scene
	Vadon::ECS::EntityHandle find_entity_in_scene(Vadon::ECS::World& ecs_world, const Vadon::ECS::EntityHandle& start_entity, const ::Vadon::Foundation::UUID& entity_id)
	{
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();
		auto scene_component = component_manager.get_component<Vadon::Model::SceneComponent>(start_entity);
		if (scene_component.is_valid() == false)
		{
			// No scene component, so we can't find the entity
			return Vadon::ECS::EntityHandle{};
		}

		Vadon::ECS::EntityHandle search_root_entity;

		const Vadon::ECS::EntityManager& entity_manager = ecs_world.get_entity_manager();
		if (scene_component->parent_scene_info.scene_id.is_valid() == true)
		{
			// Entity is in a sub-scene, so we need to find the root of the sub-scene
			Vadon::ECS::EntityHandle parent_entity = start_entity;
			while (true)
			{
				Vadon::ECS::EntityHandle next_parent = entity_manager.get_entity_parent(parent_entity);
				if (next_parent.is_valid() == false)
				{
					// This should not happen, but for now assume we are at the root
					break;
				}

				auto parent_scene_component = component_manager.get_component<Vadon::Model::SceneComponent>(next_parent);
				if (parent_scene_component.is_valid() == false)
				{
					// This should not happen, but for now assume we are at the root
					break;
				}

				if (parent_scene_component->parent_scene_info.scene_id != scene_component->parent_scene_info.scene_id)
				{
					// Next parent would be the owner scene, so we are at the root
					break;
				}

				parent_entity = next_parent;
			}

			search_root_entity = parent_entity;
		}
		else
		{
			// Assume we are the scene root
			search_root_entity = start_entity;
		}

		return recursive_find_entity_by_id(ecs_world, search_root_entity, scene_component->scene_info.scene_id, entity_id);
	}
}

namespace VadonDemo::View
{
	void View::register_types(::Vadon::Foundation::TypeMetadataRegistry& metadata_registry)
	{
		RenderResource::register_resource(metadata_registry);
		Shape::register_resource(metadata_registry);
		Sprite::register_resource(metadata_registry);

		Vadon::ECS::ComponentRegistry::register_tag_type<EntityDirtyTag>();

		TransformComponent::register_component(metadata_registry);
		ModelTransformComponent::register_component(metadata_registry);
		RenderComponent::register_component(metadata_registry);
		DamageComponent::register_component(metadata_registry);
		VFXComponent::register_component(metadata_registry);
		VFXTimerComponent::register_component(metadata_registry);
	}

	void View::extract_model_state(Vadon::ECS::World& ecs_world)
	{
		m_prev_model_time = m_current_model_time;
		m_current_model_time = m_core.get_model().get_elapsed_time();

		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();
		auto transform_query = component_manager.run_component_query<Model::Transform2D&, ModelTransformComponent&>();
		for (auto transform_it = transform_query.get_iterator(); transform_it.is_valid() == true; transform_it.next())
		{
			const auto model_transform = transform_it.get_component<Model::Transform2D>();
			auto view_model_transform = transform_it.get_component<ModelTransformComponent>();

			if (model_transform->teleported == false)
			{
				view_model_transform->prev_transform = view_model_transform->current_transform;

				view_model_transform->current_transform.position = model_transform->position;
				view_model_transform->current_transform.rotation = model_transform->rotation;
				view_model_transform->current_transform.scale = model_transform->scale;
			}
			else
			{
				view_model_transform->current_transform.position = model_transform->position;
				view_model_transform->current_transform.rotation = model_transform->rotation;
				view_model_transform->current_transform.scale = model_transform->scale;

				view_model_transform->prev_transform = view_model_transform->current_transform;
			}
		}

		// TODO: any other state to extract?
	}

	void View::lerp_view_state(Vadon::ECS::World& ecs_world, float lerp_factor)
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();
		const float neg_lerp_factor = 1.0f - lerp_factor;

		// FIXME: is this correct for the view?
		// Floating point precision will probably be horrible...
		const float interpolated_time = (m_current_model_time * lerp_factor) + (m_prev_model_time * neg_lerp_factor);
		const float view_delta_time = interpolated_time - m_last_interpolated_time;

		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();

		// Interpolate transforms
		{
			auto transform_query = component_manager.run_component_query<TransformComponent&, ModelTransformComponent&>();
			for (auto transform_it = transform_query.get_iterator(); transform_it.is_valid() == true; transform_it.next())
			{
				auto current_transform = transform_it.get_component<TransformComponent>();
				const auto model_transform = transform_it.get_component<ModelTransformComponent>();

				current_transform->position = model_transform->current_transform.position * lerp_factor + model_transform->prev_transform.position * neg_lerp_factor;
				current_transform->rotation = model_transform->current_transform.rotation * lerp_factor + model_transform->prev_transform.rotation * neg_lerp_factor;
				current_transform->scale = model_transform->current_transform.scale * lerp_factor + model_transform->prev_transform.scale * neg_lerp_factor;
			}
		}

		// Update animations
		{
			Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();

			auto animation_query = component_manager.run_component_query<Vadon::Model::AnimationComponent&>();
			for (auto animation_it = animation_query.get_iterator(); animation_it.is_valid() == true; animation_it.next())
			{
				auto anim_component = animation_it.get_component<Vadon::Model::AnimationComponent>();
				if (anim_component->anim_handle.is_valid() == false)
				{
					// FIXME: move this to when the entity is initialized!
					if (anim_component->animation.is_valid() == true)
					{
						anim_component->anim_handle = resource_system.load_resource(anim_component->animation);
						VADON_ASSERT(anim_component->anim_handle.is_valid() == true, "Failed to load entity animation!");

						Vadon::Model::EntityAnimation* entity_animation = resource_system.get_resource(anim_component->anim_handle);

						for (const Vadon::Model::AnimationID& current_anim_id : entity_animation->animations)
						{
							const Vadon::Model::AnimationHandle current_anim_handle = resource_system.load_resource(current_anim_id);
							VADON_ASSERT(anim_component->anim_handle.is_valid() == true, "Failed to load entity animation!");

							entity_animation->animation_handles.push_back(current_anim_handle);
						}
					}
				}

				if (anim_component->anim_handle.is_valid() == true)
				{
					const Vadon::Model::EntityAnimation* entity_animation = resource_system.get_resource(anim_component->anim_handle);
					if (anim_component->player.get_animation().is_valid() == false)
					{
						// Default to the first animation
						anim_component->player.set_animation(engine_core, entity_animation->animation_handles.front());
						anim_component->player.reset();
					}

					anim_component->player.update(engine_core, view_delta_time);

					const Vadon::Model::AnimationID& anim_id = entity_animation->animations.front();

					const Vadon::Model::AnimationSample anim_sample = anim_component->player.get_sample();

					for (const Vadon::Model::AnimationChannelSample& current_channel : anim_sample.channels)
					{
						for (const Vadon::Model::EntityAnimationEntry& entity_anim_entry : entity_animation->entries)
						{
							if (entity_anim_entry.animation != anim_id)
							{
								continue;
							}
							if (entity_anim_entry.channel != current_channel.id)
							{
								continue;
							}

							const Vadon::ECS::EntityHandle target_entity = find_entity_in_scene(ecs_world, animation_it.get_entity(), entity_anim_entry.entity);
							if (target_entity.is_valid() == false)
							{
								// TODO: warning/error?
								continue;
							}

							const Vadon::Utilities::TypeID component_type_id = Vadon::Utilities::TypeRegistry::get_type_id(entity_anim_entry.component);
							Vadon::ECS::ComponentHandle component = component_manager.get_component(target_entity, component_type_id);

							if (component.is_valid() == false)
							{
								// TODO: warning/error?
								continue;
							}

							Vadon::Utilities::TypeRegistry::set_property(component.get_raw(), component_type_id, entity_anim_entry.property, current_channel.value);
							break;
						}
					}

					// Set entity as dirty to ensure its view state is updated
					// FIXME: do this in a more targeted way to ensure we only update what is needed!
					component_manager.set_entity_tag<EntityDirtyTag>(animation_it.get_entity(), true);
				}
			}
		}

		// Update VFX timers
		{
			auto vfx_timer_query = component_manager.run_component_query<VFXTimerComponent&>();
			for (auto vfx_timer_it = vfx_timer_query.get_iterator(); vfx_timer_it.is_valid() == true; vfx_timer_it.next())
			{
				auto timer_component = vfx_timer_it.get_component<VFXTimerComponent>();

				timer_component->remaining_lifetime -= view_delta_time;

				if (timer_component->remaining_lifetime <= 0.0f)
				{
					m_core.entity_removed(ecs_world, vfx_timer_it.get_entity());
					ecs_world.remove_entity(vfx_timer_it.get_entity());
				}
			}
		}

		// Update canvas items with new transform
		// FIXME: some other way to do this? Decouple transform updates and Render components?
		{
			auto render_query = component_manager.run_component_query<TransformComponent&, Render::CanvasComponent&>();
			for (auto render_it = render_query.get_iterator(); render_it.is_valid() == true; render_it.next())
			{
				const auto view_transform = render_it.get_component<TransformComponent>();
				auto canvas_component = render_it.get_component<Render::CanvasComponent>();

				if (canvas_component->canvas_item.is_valid() == false)
				{
					// Canvas item not yet initialized!
					continue;
				}

				// Update canvas item transform
				Vadon::Render::Canvas::Transform canvas_transform;
				canvas_transform.position = view_transform->position;
				canvas_transform.rotation = view_transform->rotation;
				canvas_transform.scale = view_transform->scale;

				canvas_system.set_item_transform(canvas_component->canvas_item, canvas_transform);
			}
		}

		m_last_interpolated_time = interpolated_time;
	}

	void View::update_entity_transform(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle view_entity)
	{
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();

		auto view_transform = component_manager.get_component<TransformComponent>(view_entity);
		const auto model_transform = component_manager.get_component<Model::Transform2D>(view_entity);
		auto view_model_transform = component_manager.get_component<ModelTransformComponent>(view_entity);

		if ((model_transform.is_valid() == true) && (view_model_transform.is_valid() == true))
		{
			if (view_transform.is_valid() == true)
			{
				// Set transform to that of model
				view_transform->position = model_transform->position;
				view_transform->rotation = model_transform->rotation;
				view_transform->scale = model_transform->scale;
			}

			// Set both previous and current transform to be the same (to prevent "snapping")
			view_model_transform->prev_transform.position = model_transform->position;
			view_model_transform->prev_transform.rotation = model_transform->rotation;
			view_model_transform->prev_transform.scale = model_transform->scale;

			view_model_transform->current_transform = view_model_transform->prev_transform;
		}

		auto canvas_component = component_manager.get_component<Render::CanvasComponent>(view_entity);
		if ((canvas_component.is_valid() == false) || (canvas_component->canvas_item.is_valid() == false))
		{
			// Canvas item not yet initialized
			return;
		}

		Vadon::Render::Canvas::Transform new_transform;
		if (view_transform.is_valid() == true)
		{
			new_transform.position = view_transform->position;
			new_transform.rotation = view_transform->rotation;
			new_transform.scale = view_transform->scale;
		}

		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();
		canvas_system.set_item_transform(canvas_component->canvas_item, new_transform);
	}

	void View::update_entity_draw_data(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle view_entity)
	{
		auto render_component = ecs_world.get_component_manager().get_component<RenderComponent>(view_entity);
		if (render_component.is_valid() == true)
		{
			update_entity_draw_data(ecs_world, view_entity, render_component);
		}
	}
	
	void View::remove_entity(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle view_entity)
	{
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();
		auto view_render_component = component_manager.get_component<RenderComponent>(view_entity);

		if (view_render_component.is_valid() == false)
		{
			// Did not have a render component, so not our concern
			return;
		}

		auto canvas_component = component_manager.get_component<Render::CanvasComponent>(view_entity);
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
		
		Vadon::Render::Canvas::CommandBuffer& item_command_buffer = canvas_system.get_item_command_buffer(canvas_component->canvas_item);
		item_command_buffer.clear();
	}

	RenderResourceHandle View::load_render_resource(RenderResourceID resource_id) const
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();

		return resource_system.load_resource(resource_id);
	}

	void View::load_resource_data(RenderResourceID resource_id)
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();

		const RenderResourceHandle resource_handle = load_render_resource(resource_id);
		RenderResource* view_render_resource = resource_system.get_resource(resource_handle);

		if (view_render_resource->batch.is_valid() == false)
		{
			Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

			view_render_resource->batch = canvas_system.create_batch();
			view_render_resource->batch_range = Vadon::Utilities::DataRange();
		}

		if (view_render_resource->batch_range.is_valid() == true)
		{
			// Resource already loaded
			return;
		}

		const Vadon::Model::ResourceInfo resource_info = resource_system.get_resource_info(resource_handle);
		if (resource_info.type_id == Vadon::Utilities::TypeRegistry::get_type_id<Shape>())
		{
			load_shape_resource(static_cast<Shape*>(view_render_resource));
		}
		else if (resource_info.type_id == Vadon::Utilities::TypeRegistry::get_type_id<Sprite>())
		{
			load_sprite_resource(static_cast<Sprite*>(view_render_resource));
		}
		else
		{
			VADON_UNREACHABLE;
		}
	}

	void View::reset_resource_data(RenderResourceID resource_id)
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();

		const RenderResourceHandle resource_handle = load_render_resource(resource_id);
		RenderResource* view_render_resource = resource_system.get_resource(resource_handle);
		if (view_render_resource->batch_range.is_valid() == false)
		{
			// Nothing to do
			return;
		}

		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();
		Vadon::Render::Canvas::CommandBuffer& batch_command_buffer = canvas_system.get_batch_command_buffer(view_render_resource->batch);

		batch_command_buffer.clear();

		view_render_resource->batch_range = Vadon::Utilities::DataRange();
	}

	View::View(VadonDemo::Core::Core& core)
		: m_core(core)
		, m_random_engine(std::random_device{}())
		, m_texture_dist(0, 3)
		, m_prev_model_time(0.0f)
		, m_current_model_time(0.0f)
		, m_last_interpolated_time(0.0f)
	{
	}

	bool View::initialize()
	{
		// TODO: anything?
		return true;
	}

	void View::global_config_updated()
	{
		// TODO: anything?
	}

	void View::load_shape_resource(Shape* shape)
	{
		VADON_ASSERT(shape->batch_range.is_valid() == false, "Shape already loaded!");

		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

		Vadon::Render::Canvas::CommandBuffer& command_buffer = canvas_system.get_batch_command_buffer(shape->batch);

		Vadon::Render::Canvas::RenderState render_state = {};
		render_state.alpha_blend = false;

		if (color_has_transparency(shape->color) == true)
		{
			// Make sure batch sets render state for alpha blend
			render_state.alpha_blend = true;
		}

		shape->batch_range.offset = static_cast<int32_t>(command_buffer.get_size());

		switch (Vadon::Utilities::to_enum<ShapeType>(shape->type))
		{
		case ShapeType::TRIANGLE:
		{
			Vadon::Render::Canvas::Triangle triangle;
			triangle.points[0].position = Vadon::Math::Vector2{0, 0.5f } * shape->radius;
			triangle.points[0].color = shape->color;

			triangle.points[1].position = Vadon::Math::Vector2{ 0.5f , -0.5f } * shape->radius;
			triangle.points[1].color = shape->color;

			triangle.points[2].position = Vadon::Math::Vector2{ -0.5f, -0.5f } * shape->radius;
			triangle.points[2].color = shape->color;

			triangle.render_state = render_state;

			command_buffer.draw_triangle(triangle);
			shape->batch_range.count = 1;
		}
		break;
		case ShapeType::RECTANGLE:
		{
			Vadon::Render::Canvas::Rectangle box_rectangle;
			box_rectangle.render_state = render_state;

			box_rectangle.color = shape->color;
			box_rectangle.dimensions.size = Vadon::Math::Vector2{ 1.0f, 1.0f } * shape->radius;
			box_rectangle.filled = true;

			command_buffer.draw_rectangle(box_rectangle);
			shape->batch_range.count = 1;
		}
		break;
		case ShapeType::DIAMOND:
		{
			Vadon::Render::Canvas::Triangle diamond_half_triangle;
			diamond_half_triangle.render_state = render_state;

			diamond_half_triangle.points[0].position = Vadon::Math::Vector2{ 0, 1.0f } * shape->radius;
			diamond_half_triangle.points[1].position = Vadon::Math::Vector2{ 1.0f, 0 } * shape->radius;
			diamond_half_triangle.points[2].position = Vadon::Math::Vector2{ -1.0f, 0 } * shape->radius;
			
			for (size_t triangle_index = 0; triangle_index < 3; ++triangle_index)
			{
				diamond_half_triangle.points[triangle_index].color = shape->color;
			}

			command_buffer.draw_triangle(diamond_half_triangle);

			diamond_half_triangle.points[0].position = Vadon::Math::Vector2{ -1.0f, 0 } * shape->radius;
			diamond_half_triangle.points[1].position = Vadon::Math::Vector2{ 1.0f, 0 } * shape->radius;
			diamond_half_triangle.points[2].position = Vadon::Math::Vector2{ 0, -1.0f } * shape->radius;

			command_buffer.draw_triangle(diamond_half_triangle);
			shape->batch_range.count = 2;
		}
		break;
		case ShapeType::CIRCLE:
		{
			Vadon::Render::Canvas::Circle circle;
			circle.render_state = render_state;

			circle.position = { 0, 0 };
			circle.radius = 0.5f * shape->radius;
			circle.color = shape->color;

			command_buffer.draw_circle(circle);
			shape->batch_range.count = 1;
		}
		break;
		}
	}

	void View::load_sprite_resource(Sprite* sprite)
	{
		VADON_ASSERT(sprite->batch_range.is_valid() == false, "Sprite already loaded!");

		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

		if (sprite->texture.is_valid() == false)
		{
			// Nothing to draw
			return;
		}

		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();
		VadonDemo::Render::TextureResourceHandle sprite_texture_handle = VadonDemo::Render::TextureResourceHandle::from_resource_handle(resource_system.load_resource(sprite->texture));
		const VadonDemo::Render::TextureResource* sprite_texture = resource_system.get_resource(sprite_texture_handle);
		if (sprite_texture->texture.is_valid() == false)
		{
			// No valid texture loaded
			return;
		}

		// TODO: sprite color to allow transparency, etc?

		Vadon::Render::Canvas::CommandBuffer& command_buffer = canvas_system.get_batch_command_buffer(sprite->batch);

		sprite->batch_range.offset = static_cast<int32_t>(command_buffer.get_size());
		sprite->batch_range.count = 2;

		Vadon::Render::Canvas::Sprite canvas_sprite;
		canvas_sprite.dimensions.size = Vadon::Math::Vector2_One;
		canvas_sprite.uv_dimensions.size = Vadon::Math::Vector2_One;
		canvas_sprite.color = Vadon::Math::Color_White;
		canvas_sprite.texture = sprite_texture->texture;

		command_buffer.draw_sprite(canvas_sprite);
	}

	void View::update_entity_draw_data(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle view_entity, Vadon::ECS::TypedComponentHandle<RenderComponent>& view_render_component)
	{
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();

		auto canvas_component = component_manager.get_component<Render::CanvasComponent>(view_entity);
		if (canvas_component.is_valid() == false)
		{
			return;
		}

		if (canvas_component->canvas_item.is_valid() == false)
		{
			// Nothing to update
			return;
		}

		update_entity_transform(ecs_world, view_entity);

		// Clear the canvas item (we shouldn't show anything if we have no valid data)
		// TODO: show some placeholder instead?
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

		Vadon::Render::Canvas::CommandBuffer& command_buffer = canvas_system.get_item_command_buffer(canvas_component->canvas_item);
		command_buffer.clear();

		if (view_render_component->resource.is_valid() == false)
		{
			return;
		}

		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();
		RenderResourceHandle view_render_resource_handle = RenderResourceHandle::from_resource_handle(resource_system.load_resource(view_render_component->resource));

		if (view_render_component->color != Vadon::Math::Color_White)
		{
			// Entity has material override, so we add custom draw data
			// FIXME: make this system more flexible?
			set_entity_custom_draw_data(view_render_component, canvas_component, view_render_resource_handle);
			return;
		}

		const RenderResource* view_resource = resource_system.get_resource(view_render_resource_handle);	
		if (view_resource->batch_range.is_valid() == false)
		{
			return;
		}

		// Add batch draw command
		command_buffer.add_batch_draw(
			Vadon::Render::Canvas::BatchDrawCommand
			{
				.batch = view_resource->batch,
				.range = view_resource->batch_range
			}
		);
	}

	void View::set_entity_custom_draw_data(Vadon::ECS::TypedComponentHandle<RenderComponent>& view_render_component, Vadon::ECS::TypedComponentHandle<Render::CanvasComponent>& canvas_component, RenderResourceHandle view_render_resource_handle)
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();

		const RenderResource* view_resource = resource_system.get_resource(view_render_resource_handle);

		const Vadon::Model::ResourceInfo resource_info = resource_system.get_resource_info(view_render_resource_handle);
		if (resource_info.type_id == Vadon::Utilities::TypeRegistry::get_type_id<Shape>())
		{
			set_entity_shape_data(view_render_component, canvas_component, static_cast<const Shape*>(view_resource));
		}
		else if (resource_info.type_id == Vadon::Utilities::TypeRegistry::get_type_id<Sprite>())
		{
			set_entity_sprite_data(view_render_component, canvas_component, static_cast<const Sprite*>(view_resource));
		}
		else
		{
			VADON_UNREACHABLE;
		}
	}

	void View::set_entity_shape_data(const Vadon::ECS::TypedComponentHandle<RenderComponent>& view_render_component, Vadon::ECS::TypedComponentHandle<Render::CanvasComponent>& canvas_component, const Shape* shape)
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

		Vadon::Render::Canvas::CommandBuffer& command_buffer = canvas_system.get_item_command_buffer(canvas_component->canvas_item);
		
		const Vadon::Math::ColorRGBA custom_color = Vadon::Math::ColorRGBA::multiply_colors(shape->color, view_render_component->color);

		Vadon::Render::Canvas::RenderState render_state = {};
		render_state.alpha_blend = false;

		if (color_has_transparency(custom_color) == true)
		{
			render_state.alpha_blend = true;
		}

		switch (Vadon::Utilities::to_enum<ShapeType>(shape->type))
		{
		case ShapeType::TRIANGLE:
		{
			Vadon::Render::Canvas::Triangle triangle;
			triangle.render_state = render_state;

			triangle.points[0].position = Vadon::Math::Vector2{ 0, 0.5f } * shape->radius;
			triangle.points[0].color = custom_color;

			triangle.points[1].position = Vadon::Math::Vector2{ 0.5f , -0.5f } * shape->radius;
			triangle.points[1].color = custom_color;

			triangle.points[2].position = Vadon::Math::Vector2{ -0.5f, -0.5f } * shape->radius;
			triangle.points[2].color = custom_color;

			command_buffer.draw_triangle(triangle);
		}
		break;
		case ShapeType::RECTANGLE:
		{
			Vadon::Render::Canvas::Rectangle box_rectangle;
			box_rectangle.render_state = render_state;

			box_rectangle.color = custom_color;
			box_rectangle.dimensions.size = Vadon::Math::Vector2{ 1.0f, 1.0f } *shape->radius;
			box_rectangle.filled = true;

			command_buffer.draw_rectangle(box_rectangle);
		}
		break;
		case ShapeType::DIAMOND:
		{
			Vadon::Render::Canvas::Triangle diamond_half_triangle;
			diamond_half_triangle.render_state = render_state;

			diamond_half_triangle.points[0].position = Vadon::Math::Vector2{ 0, 1.0f } *shape->radius;
			diamond_half_triangle.points[1].position = Vadon::Math::Vector2{ 1.0f, 0 } *shape->radius;
			diamond_half_triangle.points[2].position = Vadon::Math::Vector2{ -1.0f, 0 } *shape->radius;

			for (size_t triangle_index = 0; triangle_index < 3; ++triangle_index)
			{
				diamond_half_triangle.points[triangle_index].color = custom_color;
			}

			command_buffer.draw_triangle(diamond_half_triangle);

			diamond_half_triangle.points[0].position = Vadon::Math::Vector2{ -1.0f, 0 } *shape->radius;
			diamond_half_triangle.points[1].position = Vadon::Math::Vector2{ 1.0f, 0 } *shape->radius;
			diamond_half_triangle.points[2].position = Vadon::Math::Vector2{ 0, -1.0f } *shape->radius;

			command_buffer.draw_triangle(diamond_half_triangle);
		}
		break;
		case ShapeType::CIRCLE:
		{
			Vadon::Render::Canvas::Circle circle;
			circle.render_state = render_state;

			circle.position = { 0, 0 };
			circle.radius = 0.5f * shape->radius;
			circle.color = custom_color;

			command_buffer.draw_circle(circle);
		}
		break;
		}
	}

	void View::set_entity_sprite_data(const Vadon::ECS::TypedComponentHandle<RenderComponent>& view_render_component, Vadon::ECS::TypedComponentHandle<Render::CanvasComponent>& canvas_component, const Sprite* sprite_resource)
	{
		Vadon::Core::EngineCoreInterface& engine_core = m_core.get_engine_core();
		Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

		if (sprite_resource->texture.is_valid() == false)
		{
			// Nothing to draw
			return;
		}

		Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();
		VadonDemo::Render::TextureResourceHandle sprite_texture_handle = VadonDemo::Render::TextureResourceHandle::from_resource_handle(resource_system.load_resource(sprite_resource->texture));
		const VadonDemo::Render::TextureResource* sprite_texture = resource_system.get_resource(sprite_texture_handle);
		if (sprite_texture->texture.is_valid() == false)
		{
			// No valid texture loaded
			return;
		}

		Vadon::Render::Canvas::CommandBuffer& command_buffer = canvas_system.get_item_command_buffer(canvas_component->canvas_item);

		const Vadon::Math::ColorRGBA custom_color = Vadon::Math::ColorRGBA::multiply_colors(Vadon::Math::Color_White, view_render_component->color);

		Vadon::Render::Canvas::RenderState render_state = {};
		render_state.alpha_blend = false;

		if (color_has_transparency(custom_color) == true)
		{
			render_state.alpha_blend = true;
		}

		Vadon::Render::Canvas::Sprite canvas_sprite;
		canvas_sprite.render_state = render_state;

		canvas_sprite.dimensions.size = Vadon::Math::Vector2_One;
		canvas_sprite.uv_dimensions.size = Vadon::Math::Vector2_One;
		canvas_sprite.color = custom_color;
		canvas_sprite.texture = sprite_texture->texture;

		command_buffer.draw_sprite(canvas_sprite);
	}
}