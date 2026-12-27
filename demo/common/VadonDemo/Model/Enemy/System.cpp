#include <VadonDemo/Model/Enemy/System.hpp>

#include <VadonDemo/Core/Core.hpp>

#include <VadonDemo/Model/Component.hpp>
#include <VadonDemo/Model/Collision/Component.hpp>
#include <VadonDemo/Model/Enemy/Component.hpp>
#include <VadonDemo/Model/Weapon/Component.hpp>

#include <Vadon/ECS/World/World.hpp>

#include <Vadon/Model/Scene/SceneSystem.hpp>
#include <Vadon/Model/Resource/ResourceSystem.hpp>

#include <numbers>

namespace VadonDemo::Model
{
	EnemySystem::EnemySystem(Core::Core& core)
		: m_core(core)
		, m_enemy_dist(0.0f, 2 * std::numbers::pi_v<float>)
	{

	}

	void EnemySystem::register_types(::Vadon::Foundation::TypeMetadataRegistry& metadata_registry)
	{
		EnemyDefinition::register_resource(metadata_registry);
		EnemyMovementDefinition::register_resource(metadata_registry);
		EnemyMovementLookahead::register_resource(metadata_registry);
		EnemyMovementWeaving::register_resource(metadata_registry);
		EnemyWeaponAttackDefinition::register_resource(metadata_registry);
		EnemyContactDamageDefinition::register_resource(metadata_registry);

		EnemyBase::register_component(metadata_registry);
		EnemyMovement::register_component(metadata_registry);
		EnemyWeapon::register_component(metadata_registry);
		EnemyContactDamage::register_component(metadata_registry);
		
		Spawner::register_component(metadata_registry);
	}

	bool EnemySystem::init_collisions(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle entity)
	{
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();
		auto collision_component = component_manager.get_component<Collision>(entity);
		if (collision_component.is_valid() == false)
		{
			return false;
		}

		if (component_manager.has_component<EnemyBase>(entity))
		{
			collision_component->callback = &EnemySystem::enemy_collision_callback;
			collision_component->layers = 1 << static_cast<uint8_t>(CollisionLayer::ENEMIES);
			collision_component->mask = 1 << static_cast<uint8_t>(CollisionLayer::PLAYER);
			return true;
		}

		return false;
	}

	void EnemySystem::enemy_collision_callback(VadonDemo::Core::Core& /*core*/, Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle enemy, Vadon::ECS::EntityHandle collider)
	{
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();
		auto enemy_health = component_manager.get_component<Health>(enemy);
		if (enemy_health.is_valid() == false)
		{
			return;
		}

		if (enemy_health->current_health <= 0.0f)
		{
			// Enemy is no longer alive
			return;
		}

		auto projectile = component_manager.get_component<ProjectileComponent>(collider);
		if (projectile.is_valid() == true)
		{
			// Apply damage
			enemy_health->current_health -= projectile->damage;

			if (projectile->knockback > 0.001f)
			{
				const auto projectile_transform = component_manager.get_component<Transform2D>(collider);
				auto enemy_transform = component_manager.get_component<Transform2D>(enemy);

				const Vadon::Math::Vector2 projectile_to_enemy = Vadon::Math::Vector::normalize(enemy_transform->position - projectile_transform->position);
				enemy_transform->position += (projectile_to_enemy * projectile->knockback);
			}
		}
	}

	bool EnemySystem::validate_sim_state() const
	{
		return false;
	}

	bool EnemySystem::validate_spawner(const Vadon::ECS::TypedComponentHandle<Spawner>& spawner) const
	{
		if (spawner->enemy_prefab.is_valid() == false)
		{
			// TODO: error!
			return false;
		}

		return true;
	}

	void EnemySystem::update(Vadon::ECS::World& ecs_world, float delta_time)
	{
		update_enemies(ecs_world, delta_time);
		update_spawners(ecs_world, delta_time);
	}

	void EnemySystem::update_enemies(Vadon::ECS::World& ecs_world, float delta_time)
	{
		// FIXME: instead of having to do a query, we should just cache the player entity handle!
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();

		Vadon::ECS::EntityHandle player_entity;
		Vadon::Math::Vector2 player_position = Vadon::Math::Vector2_Zero;
		{
			auto player_query = component_manager.run_component_query<Player&, Transform2D&>();
			for (auto player_it = player_query.get_iterator(); player_it.is_valid() == true;)
			{
				player_entity = player_it.get_entity();

				auto player_transform = player_it.get_component<Transform2D>();

				player_position = player_transform->position;
				break;
			}
		}

		const Core::GlobalConfiguration& global_config = m_core.get_global_config();
		const float teleport_radius_sq = Vadon::Math::Vector::length_squared(Vadon::Math::Vector2(global_config.viewport_size) * 0.55f);

		auto enemy_query = component_manager.run_component_query<EnemyBase&, Transform2D*, Velocity2D*, EnemyMovement*>();
		for (auto enemy_it = enemy_query.get_iterator(); enemy_it.is_valid() == true; enemy_it.next())
		{
			auto velocity_component = enemy_it.get_component<Velocity2D>();
			const auto movement_component = enemy_it.get_component<EnemyMovement>();
			if ((player_entity.is_valid() == true) && (velocity_component.is_valid() == true) && (movement_component.is_valid() == true))
			{
				Vadon::Model::ResourceSystem& resource_system = m_core.get_engine_core().get_system<Vadon::Model::ResourceSystem>();
				const EnemyMovementDefinition* movement_def = resource_system.get_resource(movement_component->def_handle);

				velocity_component->velocity = movement_def->get_movement_direction(ecs_world, enemy_it.get_entity(), player_entity, delta_time) * velocity_component->top_speed;
			}
			else if (velocity_component.is_valid() == true)
			{
				velocity_component->velocity = Vadon::Math::Vector2_Zero;
			}

			auto transform_component = enemy_it.get_component<Transform2D>();
			if (transform_component.is_valid() == true)
			{
				const Vadon::Math::Vector2 enemy_to_player = player_position - transform_component->position;
				const float enemy_dist_sq = Vadon::Math::Vector::length_squared(enemy_to_player);
				if (enemy_dist_sq > teleport_radius_sq)
				{
					const Vadon::Math::Vector2 new_position = player_position + (enemy_to_player * 0.9f);
					transform_component->position = new_position;
					transform_component->teleported = true;
				}
			}
		}

		Vadon::Model::ResourceSystem& resource_system = m_core.get_engine_core().get_system<Vadon::Model::ResourceSystem>();
		auto enemy_weapon_query = component_manager.run_component_query<EnemyWeapon&, WeaponVolleyComponent*>();
		for (auto weapon_it = enemy_weapon_query.get_iterator(); weapon_it.is_valid() == true; weapon_it.next())
		{
			auto enemy_weapon_component = weapon_it.get_component<EnemyWeapon>();
			auto weapon_volley_component = weapon_it.get_component<WeaponVolleyComponent>();

			if (weapon_volley_component.is_valid() == true)
			{
				// Enemy fires in volleys
				if (weapon_volley_component->fire_count > 0)
				{
					// We are still firing a volley
					continue;
				}

				// Update reload timer
				enemy_weapon_component->reload_timer -= delta_time;
				if (enemy_weapon_component->reload_timer <= 0.0f)
				{
					if (enemy_weapon_component->def_handle.is_valid() == false)
					{
						if (enemy_weapon_component->definition.is_valid() == false)
						{
							continue;
						}

						enemy_weapon_component->def_handle = resource_system.load_resource(enemy_weapon_component->definition);
					}

					const EnemyWeaponAttackDefinition* attack_def = resource_system.get_resource(enemy_weapon_component->def_handle);
					weapon_volley_component->fire_count = std::max(attack_def->projectile_count, 1);
					enemy_weapon_component->reload_timer = std::max(enemy_weapon_component->reload_timer + attack_def->reload_time, 0.0f);
				}
			}
		}
	}

	void EnemySystem::update_spawners(Vadon::ECS::World& ecs_world, float delta_time)
	{
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();

		// FIXME: instead of having to do a query, we should just cache the player entity handle!
		Vadon::Math::Vector2 player_position = Vadon::Math::Vector2_Zero;

		{
			auto player_query = component_manager.run_component_query<Player&, Transform2D&>();
			for (auto player_it = player_query.get_iterator(); player_it.is_valid() == true;)
			{
				const auto player_transform = player_it.get_component<Transform2D>();
				player_position = player_transform->position;
				break;
			}
		}

		const Core::GlobalConfiguration& global_config = m_core.get_global_config();
		const float spawn_radius = Vadon::Math::Vector::length(Vadon::Math::Vector2(global_config.viewport_size) * 0.5f);

		// NOTE: currently all spawners just keep spawning once the delay counts down
		// Need to implement limits on enemy numbers and a priority system
		// Can put all spawners that timed out into a FIFO list
		auto spawner_query = component_manager.run_component_query<Spawner&>();
		for (auto spawner_it = spawner_query.get_iterator(); spawner_it.is_valid() == true; spawner_it.next())
		{
			auto current_spawner = spawner_it.get_component<Spawner>();

			// Check if spawner is ready to activate
			// TODO: move delay to def, use component with timer, remove component once activated
			if (current_spawner->activation_delay > 0.0f)
			{
				current_spawner->activation_delay -= delta_time;
			}
			else
			{
				// Update level up timer
				if (current_spawner->current_level < current_spawner->max_level)
				{
					current_spawner->level_up_timer -= delta_time;
					if (current_spawner->level_up_timer <= 0.0f)
					{
						++current_spawner->current_level;
						current_spawner->level_up_timer = std::max(current_spawner->level_up_timer + current_spawner->level_up_delay, 0.0f);
					}
				}

				current_spawner->spawn_timer -= delta_time;
				if (current_spawner->spawn_timer <= 0.0f)
				{
					current_spawner->spawn_timer = std::max(current_spawner->spawn_timer + current_spawner->min_spawn_delay, 0.0f);

					for (int32_t spawned_enemy_index = 0; spawned_enemy_index < current_spawner->current_spawn_count; ++spawned_enemy_index)
					{
						const float rand_angle = m_enemy_dist(m_core.get_model().get_random_engine());

						// Spawn relative to player
						const Vadon::Math::Vector2 new_enemy_pos = player_position + Vadon::Math::Vector2(std::cosf(rand_angle), std::sinf(rand_angle)) * spawn_radius;
						spawn_enemy(ecs_world, current_spawner, new_enemy_pos);
					}
				}
			}
		}
	}

	void EnemySystem::spawn_enemy(Vadon::ECS::World& ecs_world, const Vadon::ECS::TypedComponentHandle<Spawner>& spawner, const Vadon::Math::Vector2& position)
	{
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();
		Vadon::Model::SceneSystem& scene_system = m_core.get_engine_core().get_system<Vadon::Model::SceneSystem>();

		const Vadon::Model::SceneHandle enemy_prefab_scene = scene_system.load_scene(spawner->enemy_prefab);
		const Vadon::ECS::EntityHandle spawned_enemy = scene_system.instantiate_scene(enemy_prefab_scene, ecs_world);

		// FIXME: make a parent entity for enemies?
		// Could be the enemy subsystem
		Vadon::ECS::EntityHandle root_entity = Model::get_root_entity(ecs_world);
		ecs_world.get_entity_manager().add_child_entity(root_entity, spawned_enemy);

		auto transform_component = component_manager.get_component<Transform2D>(spawned_enemy);

		if (transform_component.is_valid() == true)
		{
			// Spawn relative to player
			transform_component->position = position;
		}

		// Init health
		// FIXME: could use event for this!
		auto health_component = component_manager.get_component<Health>(spawned_enemy);
		if (health_component.is_valid() == true)
		{
			health_component->current_health = health_component->max_health;
		}

		auto movement_component = component_manager.get_component<EnemyMovement>(spawned_enemy);
		if (movement_component.is_valid() == true)
		{
			if (movement_component->definition.is_valid() == true)
			{
				Vadon::Model::ResourceSystem& resource_system = m_core.get_engine_core().get_system<Vadon::Model::ResourceSystem>();
				movement_component->def_handle = resource_system.load_resource(movement_component->definition);
			}
		}

		m_core.entity_added(ecs_world, spawned_enemy);
	}

	void EnemySystem::enemy_player_contact(Vadon::ECS::World& ecs_world, Vadon::ECS::EntityHandle player, Vadon::ECS::EntityHandle enemy)
	{
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();

		// TODO: at the moment we are only checking damage, so if the player is already dead, we early out
		// Need other branches, e.g enemy which slows player
		auto player_component = component_manager.get_component<Player>(player);
		if (player_component->damage_timer > 0.0f)
		{
			// Player took damage previously, still timing out
			return;
		}

		auto player_health = component_manager.get_component<Health>(player);
		if (player_health.is_valid() == false)
		{
			return;
		}

		if (player_health->current_health <= 0.0f)
		{
			// Player is no longer alive
			return;
		}

		auto contact_damage = component_manager.get_component<EnemyContactDamage>(enemy);
		if (contact_damage.is_valid() == false)
		{
			return;
		}

		if (contact_damage->definition.is_valid() == false)
		{
			return;
		}

		// FIXME: Cache handle instead of having to check each time?
		Vadon::Model::ResourceSystem& resource_system = m_core.get_engine_core().get_system<Vadon::Model::ResourceSystem>();
		EnemyContactDamageDefHandle contact_damage_def_handle = resource_system.load_resource(contact_damage->definition);

		const EnemyContactDamageDefinition* contact_damage_def = resource_system.get_resource(contact_damage_def_handle);

		// Apply damage
		player_health->current_health -= contact_damage_def->damage;

		// Restart damage timer
		// TODO: this will only allow the player to take damage from the first thing they collided with!
		// May need to revise to give certain damage sources priority!
		player_component->damage_timer = player_component->damage_delay;
	}
}