#include <VadonDemo/Render/RenderSystem.hpp>

#include <VadonDemo/Core/Core.hpp>
#include <VadonDemo/Core/GameCore.hpp>
#include <VadonDemo/Platform/PlatformInterface.hpp>
#include <VadonDemo/UI/UISystem.hpp>

#include <VadonApp/Core/Application.hpp>
#include <VadonApp/Platform/PlatformInterface.hpp>
#include <VadonApp/UI/Developer/GUI.hpp>

#include <Vadon/ECS/World/World.hpp>

#include <Vadon/Render/Canvas/CanvasSystem.hpp>

#include <Vadon/Render/Frame/FrameSystem.hpp>
#include <Vadon/Render/Frame/CommandBuffer.hpp>
#include <Vadon/Render/Frame/Draw.hpp>

#include <Vadon/Render/RHI/RHISystem.hpp>
#include <Vadon/Render/RHI/Device/Device.hpp>

namespace
{
	constexpr ::Vadon::Foundation::UUID c_main_render_graph_uuid = Vadon::Utilities::UUIDLiteral("1f2b8c20-2315-4ce1-a2ae-7d37f951cbce").result;

	constexpr ::Vadon::Foundation::UUID c_main_rt_uuid = Vadon::Utilities::UUIDLiteral("5c14f8da-903a-4a2b-89dc-3a4eb12b8f0d").result;
	constexpr ::Vadon::Foundation::UUID c_window_back_buffer_uuid = Vadon::Utilities::UUIDLiteral("4e861209-e110-473d-b51e-e804032513ef").result;

	constexpr ::Vadon::Foundation::UUID c_clear_pass_uuid = Vadon::Utilities::UUIDLiteral("e500453c-4572-4a05-b044-22ab8b28baab").result;
	constexpr ::Vadon::Foundation::UUID c_canvas_pass_uuid = Vadon::Utilities::UUIDLiteral("f3f237ae-44b9-4c56-9c1d-ab644d36cde8").result;
	constexpr ::Vadon::Foundation::UUID c_copy_main_rt_pass_uuid = Vadon::Utilities::UUIDLiteral("db425b40-db2b-4843-a7e1-84e751b0334c").result;
	constexpr ::Vadon::Foundation::UUID c_dev_gui_pass_uuid = Vadon::Utilities::UUIDLiteral("f2833773-73f8-42d0-a766-f3a2a881621b").result;
}

namespace VadonDemo::Render
{
	RenderSystem::~RenderSystem() = default;

	Vadon::Render::Canvas::RenderContext& RenderSystem::get_canvas_context()
	{
		Render& common_render = m_game_core.get_core().get_render();
		return common_render.get_context(m_canvas_context);
	}

	Vadon::Math::Vector2i RenderSystem::map_to_game_viewport(const Vadon::Math::Vector2i& position) const
	{
		// NOTE: the rendered view is scaled to the window
		// We need to map that back to the viewport space
		const Core::GlobalConfiguration& global_config = m_game_core.get_core().get_global_config();
		return ((Vadon::Math::Vector2(position) - m_game_view_rect.position) / m_game_view_rect.size) * Vadon::Math::Vector2(global_config.viewport_size);
	}

	void RenderSystem::load_texture_resource(TextureResourceID texture_id)
	{
		if (texture_id.is_valid() == false)
		{
			return;
		}
	
		VadonDemo::Render::Render& common_render = m_game_core.get_core().get_render();
		common_render.init_texture_resource(texture_id);
	}

	void RenderSystem::load_shader_resource(ShaderResourceID shader_id)
	{
		if (shader_id.is_valid() == false)
		{
			return;
		}

		VadonDemo::Render::Render& common_render = m_game_core.get_core().get_render();
		common_render.init_shader_resource(shader_id);
	}

	RenderSystem::RenderSystem(Core::GameCore& game_core)
		: m_game_core(game_core)
	{

	}

	bool RenderSystem::initialize()
	{
		VadonApp::Platform::WindowHandle main_window = m_game_core.get_platform_interface().get_main_window();

		VadonApp::Core::Application& engine_app = m_game_core.get_engine_app();
		VadonApp::Platform::PlatformInterface& platform_interface = engine_app.get_system<VadonApp::Platform::PlatformInterface>();
		const Vadon::Math::Vector2i window_size = platform_interface.get_window_drawable_size(main_window);

		Vadon::Core::EngineCoreInterface& engine_core = engine_app.get_engine_core();
		Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

		// Init render window
		{
			Vadon::Render::RHI::WindowDescription render_window_desc = {};
			render_window_desc.queue = rhi_device.get_queue(Vadon::Render::RHI::QueueType::GRAPHICS, 0);
			render_window_desc.platform_handle = platform_interface.get_platform_window_handle(main_window);
			render_window_desc.width = static_cast<uint16_t>(window_size.x);
			render_window_desc.height = static_cast<uint16_t>(window_size.y);
			render_window_desc.format = Vadon::Render::RHI::WindowFormat::DEFAULT;

			m_render_window = rhi_device.create_window(render_window_desc);

			if (m_render_window.is_valid() == false)
			{
				return false;
			}
		}

		// Init main RT
		{
			Vadon::Render::RHI::TextureDescription main_rt_desc = {};
			main_rt_desc.type = Vadon::Render::RHI::TextureType::TEXTURE_2D;
			main_rt_desc.format = Vadon::Render::RHI::Format::RGBA8_UNORM;
			main_rt_desc.usage = Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE | Vadon::Render::RHI::TextureUsage::RENDER_TARGET;
			main_rt_desc.width = 1024;
			main_rt_desc.height = 768;
			main_rt_desc.depth = 1;
			main_rt_desc.mip_count = 1;
			main_rt_desc.layer_count = 1;
			main_rt_desc.sample_count = 1;

			m_main_render_target = rhi_device.create_texture(main_rt_desc);
			if (m_main_render_target.is_valid() == false)
			{
				return false;
			}
		}

		{
			const Vadon::Render::RHI::QueueHandle graphics_queue = rhi_device.get_queue(Vadon::Render::RHI::QueueType::GRAPHICS, 0);

			for (size_t frame_index = 0; frame_index < m_frame_data.frames.size(); ++frame_index)
			{
				RHIFrame& current_frame = m_frame_data.frames[frame_index];
				current_frame.command_allocator = rhi_device.create_command_allocator(graphics_queue);
				current_frame.command_list = rhi_device.create_command_list(current_frame.command_allocator);
			}

			{
				Vadon::Render::RHI::FenceDescription frame_fence_desc = {};
				m_frame_data.frame_fence = rhi_device.create_fence(frame_fence_desc);
			}
		}

		// Initialize canvas context
		{
			const Core::GlobalConfiguration& global_config = m_game_core.get_core().get_global_config();
			VADON_ASSERT(Vadon::Math::Vector::all(Vadon::Math::Vector::greaterThan(global_config.viewport_size, Vadon::Math::Vector2i{ 0, 0 })), "Invalid viewport dimensions!");

			Render& common_render = m_game_core.get_core().get_render();
			m_canvas_context = common_render.create_canvas_context();

			Vadon::Render::Canvas::RenderContext& render_context = common_render.get_context(m_canvas_context);

			Vadon::Render::Canvas::Viewport canvas_viewport;
			canvas_viewport.target = m_main_render_target;

			render_context.viewports.push_back(canvas_viewport);

			render_context.camera.view_rectangle.size = global_config.viewport_size;
		}

		// Initialize view rect
		{
			update_view_rect(window_size);
		}

		if (init_frame_graph() == false)
		{
			return false;
		}

		m_game_core.get_core().add_entity_event_callback(
			[this](Vadon::ECS::World& /*ecs_world*/, const VadonDemo::Core::EntityEvent& event)
			{
				switch (event.type)
				{
				case VadonDemo::Core::EntityEventType::ADDED:
					init_entity(event.entity);
					break;
				case VadonDemo::Core::EntityEventType::REMOVED:
					remove_entity(event.entity);
					break;
				}
			}
		);

		return true;
	}

	bool RenderSystem::init_frame_graph()
	{
		// TODO: find way to have more dynamic frame graph?
		Vadon::Render::FrameGraphInfo graph_info = {};
		graph_info.label = "Main Render Graph";
		graph_info.uuid = c_main_render_graph_uuid;

		Vadon::Render::FrameSystem& frame_system = m_game_core.get_engine_core().get_system<Vadon::Render::FrameSystem>();
		m_frame_graph = frame_system.create_graph(graph_info);

		{
			Vadon::Render::FrameResource main_rt_resource = {};
			main_rt_resource.texture = m_main_render_target;
			main_rt_resource.uuid = c_main_rt_uuid;

			frame_system.add_graph_resource(m_frame_graph, main_rt_resource);
		}

		// NOTE: adding just a placeholder resource for now, will update handle per-frame
		{
			Vadon::Render::FrameResource window_back_buffer_resource = {};
			window_back_buffer_resource.uuid = c_window_back_buffer_uuid;

			frame_system.add_graph_resource(m_frame_graph, window_back_buffer_resource);
		}

		{
			Vadon::Render::RenderPass clear_pass = {};
			clear_pass.uuid = c_clear_pass_uuid;
			clear_pass.targets.push_back(c_main_rt_uuid);
			clear_pass.targets.push_back(c_window_back_buffer_uuid);
			clear_pass.execution = [this](Vadon::Render::CommandBuffer& command_buffer)
				{
					Vadon::Render::RHI::ClearTargetDescription clear_desc = {};
					clear_desc.value.color = Vadon::Math::Color_Black;
					clear_desc.planes = Vadon::Render::RHI::PlaneFlags::COLOR;
					clear_desc.target_index = 0;

					Vadon::Render::RHI::ClearTargetDescription rt_clear_descs[2];
					rt_clear_descs[0] = clear_desc;

					clear_desc.target_index = 1;
					rt_clear_descs[1] = clear_desc;

					command_buffer.clear_targets(rt_clear_descs, {});
				};

			frame_system.add_graph_render_pass(m_frame_graph, clear_pass);
		}

		// NOTE: when drawing canvas, we use a viewport that matches the main RT
		{
			Vadon::Render::CustomPass canvas_pass = {};
			canvas_pass.uuid = c_canvas_pass_uuid;
			canvas_pass.parent_uuid = c_clear_pass_uuid;
			canvas_pass.execution = [this](Vadon::Render::CommandBuffer& command_buffer)
				{
					Vadon::Core::EngineCoreInterface& engine_core = m_game_core.get_engine_core();
					Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

					const Vadon::Render::RHI::TextureDescription main_rt_desc = rhi_device.get_texture_description(m_main_render_target);

					Vadon::Render::Canvas::RenderContext& render_context = get_canvas_context();
					Vadon::Render::Canvas::Viewport& canvas_viewport = render_context.viewports.back();

					const Vadon::Math::Vector2 main_rt_dims = Vadon::Math::Vector2{ main_rt_desc.width, main_rt_desc.height };
					canvas_viewport.viewport_params.rectangle.size = main_rt_dims;

					Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();
					canvas_system.render(render_context, command_buffer);
				};

			frame_system.add_graph_custom_pass(m_frame_graph, canvas_pass);
		}

		{
			Vadon::Render::RenderPass copy_main_rt_pass = {};
			copy_main_rt_pass.uuid = c_copy_main_rt_pass_uuid;
			copy_main_rt_pass.parent_uuid = c_canvas_pass_uuid;
			copy_main_rt_pass.resources.push_back(c_main_rt_uuid);
			copy_main_rt_pass.targets.push_back(c_window_back_buffer_uuid);
			copy_main_rt_pass.execution = [this](Vadon::Render::CommandBuffer& command_buffer)
				{
					Vadon::Core::EngineCoreInterface& engine_core = m_game_core.get_engine_core();
					Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

					const Vadon::Render::RHI::WindowDescription window_desc = rhi_device.get_window_description(m_render_window);
					const Vadon::Render::RHI::TextureDescription main_rt_desc = rhi_device.get_texture_description(m_main_render_target);

					const Vadon::Math::Vector2 main_rt_dims = Vadon::Math::Vector2{ main_rt_desc.width, main_rt_desc.height };
					const Vadon::Math::Vector2 window_dims = Vadon::Math::Vector2{ window_desc.width, window_desc.height };

					const Vadon::Math::Vector2 window_main_rt_scale = window_dims / main_rt_dims;
					const float viewport_scale = std::max(1.0f, std::min(window_main_rt_scale.x, window_main_rt_scale.y));

					Vadon::Render::Viewport viewport;
					viewport.rectangle.size = main_rt_dims * viewport_scale;
					viewport.rectangle.position = (window_dims - viewport.rectangle.size) * 0.5f;

					command_buffer.set_viewports({ &viewport, 1 });

					Vadon::Render::ScissorRectangle scissor;
					scissor.position = { 0, 0 };
					scissor.size = window_dims;

					command_buffer.set_scissors({ &scissor, 1 });

					const Render& common_render = m_game_core.get_core().get_render();
					const FullscreenCopyRootConstants root_constants = common_render.get_copy_root_constants(m_main_render_target);

					Vadon::Render::DrawCommand draw_command = {};
					draw_command.base_index = 0;
					draw_command.index_count = 0;
					draw_command.base_instance = 0;
					draw_command.instance_count = 1;
					draw_command.base_vertex = 0;
					draw_command.vertex_count = 3;
					draw_command.root_constants = command_buffer.allocate_data(&root_constants, sizeof(FullscreenCopyRootConstants));
					draw_command.shader = m_game_core.get_core().get_render().get_copy_shader();

					command_buffer.draw_command(draw_command);
				};

			frame_system.add_graph_render_pass(m_frame_graph, copy_main_rt_pass);
		}

		// Dev GUI (drawn directly to the main window)
		{
			Vadon::Render::CustomPass dev_gui_pass = {};
			dev_gui_pass.uuid = c_dev_gui_pass_uuid;
			dev_gui_pass.parent_uuid = c_copy_main_rt_pass_uuid;
			dev_gui_pass.execution = [this](Vadon::Render::CommandBuffer& command_buffer)
				{
					if (m_game_core.get_ui_system().is_dev_gui_enabled() == false)
					{
						return;
					}

					VadonApp::Core::Application& engine_app = m_game_core.get_engine_app();
					VadonApp::UI::Developer::GUISystem& dev_gui_system = engine_app.get_system<VadonApp::UI::Developer::GUISystem>();

					Vadon::Core::EngineCoreInterface& engine_core = m_game_core.get_engine_core();
					Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

					const Vadon::Render::RHI::WindowDescription window_desc = rhi_device.get_window_description(m_render_window);

					VadonApp::UI::Developer::GUIRenderContext gui_render_context = {};
					gui_render_context.target = m_window_texture.texture;
					gui_render_context.viewport.rectangle.size = Vadon::Math::Vector2{ window_desc.width, window_desc.height };

					dev_gui_system.render(command_buffer, gui_render_context);
				};

			frame_system.add_graph_custom_pass(m_frame_graph, dev_gui_pass);
		}

		if (m_frame_graph.is_valid() == false)
		{
			return false;
		}

		return true;
	}

	void RenderSystem::update_view_rect(const Vadon::Math::Vector2i& window_size)
	{
		Vadon::Math::Vector2 clamped_window_size = Vadon::Math::Vector::max(window_size, Vadon::Math::Vector2i{ 1, 1 });
		
		const Core::GlobalConfiguration& global_config = m_game_core.get_core().get_global_config();
		const Vadon::Math::Vector2 viewport_dims = Vadon::Math::Vector2{ global_config.viewport_size };

		const Vadon::Math::Vector2 window_viewport_scale = clamped_window_size / viewport_dims;
		const float viewport_scale = std::max(1.0f, std::min(window_viewport_scale.x, window_viewport_scale.y));

		m_game_view_rect.size = viewport_dims * viewport_scale;
		m_game_view_rect.position = (clamped_window_size - m_game_view_rect.size) * 0.5f;
	}

	void RenderSystem::init_entity(Vadon::ECS::EntityHandle entity)
	{
		Vadon::ECS::World& ecs_world = m_game_core.get_ecs_world();
		Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();
		auto canvas_component = component_manager.get_component<CanvasComponent>(entity);

		VadonDemo::Render::Render& common_render = m_game_core.get_core().get_render();
		if (canvas_component.is_valid() == true)
		{
			common_render.init_canvas_entity(ecs_world, entity, m_canvas_context);
		}

		auto sprite_component = component_manager.get_component<SpriteTilingComponent>(entity);
		if (sprite_component.is_valid() == true)
		{
			load_texture_resource(sprite_component->texture);
			common_render.init_sprite_tiling_entity(ecs_world, entity);
		}
	}
	
	void RenderSystem::update()
	{
		process_platform_events();

		// Update common render system
		VadonDemo::Render::Render& common_render = m_game_core.get_core().get_render();
		common_render.update(m_frame_data.frame_counter);

		// Update sprite tiling (needs the camera view rectangle)
		Vadon::Core::EngineCoreInterface& engine_core = m_game_core.get_engine_core();

		{
			Vadon::ECS::World& ecs_world = m_game_core.get_ecs_world();
			auto sprite_query = ecs_world.get_component_manager().run_component_query<CanvasComponent&, SpriteTilingComponent&>();

			const Vadon::Render::Canvas::RenderContext& render_context = get_canvas_context();
			Vadon::Render::Rectangle culling_rect = render_context.camera.view_rectangle;
			culling_rect.size /= render_context.camera.zoom;

			for (auto sprite_it = sprite_query.get_iterator(); sprite_it.is_valid() == true; sprite_it.next())
			{
				auto current_sprite_component = sprite_it.get_component<SpriteTilingComponent>();
				const auto current_canvas_component = sprite_it.get_component<CanvasComponent>();

				common_render.update_sprite_tiling_entity(current_canvas_component, current_sprite_component, culling_rect);
			}
		}

		// Execute the frame graph
		Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();
		Vadon::Render::FrameSystem& frame_system = engine_core.get_system<Vadon::Render::FrameSystem>();

		const uint64_t queued_frame_index = m_frame_data.frame_counter % m_frame_data.get_queued_frame_count();
		const RHIFrame& queued_frame = m_frame_data.frames[queued_frame_index];

		// Wait for the fence in case we have the max number of frames in-flight, then reset command allocator
		rhi_device.wait_fence(m_frame_data.frame_fence, m_frame_data.frame_counter >= m_frame_data.get_queued_frame_count() ? 1 + m_frame_data.frame_counter - m_frame_data.get_queued_frame_count() : 0);
		rhi_device.reset_command_allocator(queued_frame.command_allocator);

		Vadon::Render::RHI::CommandList* rhi_command_list = rhi_device.get_command_list(queued_frame.command_list);
		rhi_command_list->begin();

		// Get window texture, transition to RT
		const Vadon::Render::RHI::AccessLayoutStage window_rt_state = { Vadon::Render::RHI::AccessFlags::RENDER_TARGET, Vadon::Render::RHI::ResourceLayout::RENDER_TARGET };
		{
			m_window_texture = rhi_device.get_window_next_texture(m_render_window, m_frame_data.frame_counter);

			Vadon::Render::RHI::TextureBarrier window_texture_barrier = {};
			window_texture_barrier.texture = m_window_texture.texture;
			window_texture_barrier.after = window_rt_state;

			Vadon::Render::RHI::BarrierDescription window_barrier = {};
			window_barrier.textures = { &window_texture_barrier, 1 };

			rhi_command_list->barrier(window_barrier);

			// Also update the texture state so the barrier tracking works correctly
			Vadon::Render::RHI::TextureSubresourceStateUpdate state_update = {};
			state_update.state = window_rt_state;
			rhi_device.set_texture_subresource_states(m_window_texture.texture, state_update);
		}

		Vadon::Render::CommandBuffer* command_buffer = frame_system.create_command_buffer();

		// Update the back buffer handle in the frame graph
		frame_system.update_graph_texture(m_frame_graph, c_window_back_buffer_uuid, m_window_texture.texture);

		// Fill command buffer via the graph
		frame_system.execute_graph(m_frame_graph, *command_buffer);

		// Fill command list from the buffer
		command_buffer->dispatch(*rhi_command_list);

		// Transition window texture to Present
		{
			Vadon::Render::RHI::TextureBarrier window_texture_barrier = {};
			window_texture_barrier.texture = m_window_texture.texture;
			window_texture_barrier.before = window_rt_state;
			window_texture_barrier.after = { Vadon::Render::RHI::AccessFlags::NONE, Vadon::Render::RHI::ResourceLayout::PRESENT, Vadon::Render::RHI::PipelineStageFlags::NONE };

			Vadon::Render::RHI::BarrierDescription window_barrier = {};
			window_barrier.textures = { &window_texture_barrier, 1 };

			rhi_command_list->barrier(window_barrier);

			// Also update the texture state so the barrier tracking works correctly
			Vadon::Render::RHI::TextureSubresourceStateUpdate state_update = {};
			state_update.state = window_texture_barrier.after;
			rhi_device.set_texture_subresource_states(m_window_texture.texture, state_update);
		}

		rhi_command_list->end();

		// Submit the RHI command list
		Vadon::Render::RHI::QueueHandle graphics_queue = rhi_device.get_queue(Vadon::Render::RHI::QueueType::GRAPHICS, 0);
		{
			Vadon::Render::RHI::FenceSubmitDescription texture_acquired_fence = {};
			texture_acquired_fence.fence = m_window_texture.acquire_semaphore;
			texture_acquired_fence.stages = Vadon::Render::RHI::PipelineStageFlags::RENDER_TARGET;

			Vadon::Render::RHI::FenceSubmitDescription rendering_finished_fence = {};
			rendering_finished_fence.fence = m_window_texture.release_semaphore;

			Vadon::Render::RHI::QueueSubmitDescription submit_desc = {};
			submit_desc.wait_fences = { &texture_acquired_fence, 1 };
			submit_desc.command_lists = { &queued_frame.command_list, 1 };
			submit_desc.signal_fences = { &rendering_finished_fence, 1 };

			rhi_device.queue_submit(graphics_queue, submit_desc);
		}

		// Present to the main window
		rhi_device.present_window(m_render_window, m_window_texture);

		// After present, signal the frame fence
		{
			Vadon::Render::RHI::FenceSubmitDescription signal_fence = {};
			signal_fence.fence = m_frame_data.frame_fence;
			signal_fence.value = 1 + m_frame_data.frame_counter;

			Vadon::Render::RHI::QueueSubmitDescription submit_desc = {};
			submit_desc.signal_fences = { &signal_fence, 1 };

			rhi_device.queue_submit(graphics_queue, submit_desc);
		}

		rhi_device.return_command_list(rhi_command_list);

		delete command_buffer;
		++m_frame_data.frame_counter;
	}

	void RenderSystem::process_platform_events()
	{
		VadonApp::Core::Application& engine_app = m_game_core.get_engine_app();
		VadonApp::Platform::PlatformInterface& platform_interface = engine_app.get_system<VadonApp::Platform::PlatformInterface>();

		// Handle window move & resize (affects rendering so it has to happen at the appropriate time)
		for (const VadonApp::Platform::PlatformEvent& current_event : platform_interface.poll_events())
		{
			const VadonApp::Platform::PlatformEventType current_event_type = Vadon::Utilities::to_enum<VadonApp::Platform::PlatformEventType>(static_cast<int32_t>(current_event.index()));
			switch (current_event_type)
			{
			case VadonApp::Platform::PlatformEventType::WINDOW:
			{
				const VadonApp::Platform::WindowEvent& window_event = std::get<VadonApp::Platform::WindowEvent>(current_event);
				switch (window_event.type)
				{
				case VadonApp::Platform::WindowEventType::MOVED:
				case VadonApp::Platform::WindowEventType::RESIZED:
				case VadonApp::Platform::WindowEventType::SIZE_CHANGED:
				{
					// Get drawable size							
					VadonApp::Platform::WindowHandle main_window = m_game_core.get_platform_interface().get_main_window();
					const Vadon::Math::Vector2i drawable_size = engine_app.get_system<VadonApp::Platform::PlatformInterface>().get_window_drawable_size(main_window);

					Vadon::Core::EngineCoreInterface& engine_core = m_game_core.get_engine_core();
					Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

					const uint16_t new_width = static_cast<uint16_t>(drawable_size.x);
					const uint16_t new_height = static_cast<uint16_t>(drawable_size.y);

					rhi_device.resize_window(m_render_window, new_width, new_height);

					// Update the game viewport
					update_view_rect(drawable_size);
				}
				break;
				}
			}
			break;
			}
		}
	}

	void RenderSystem::remove_entity(Vadon::ECS::EntityHandle entity)
	{
		Vadon::ECS::World& ecs_world = m_game_core.get_ecs_world();
		m_game_core.get_core().get_render().remove_canvas_entity(ecs_world, entity);
	}
}