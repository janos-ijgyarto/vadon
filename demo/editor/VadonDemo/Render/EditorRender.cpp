#include <VadonDemo/Render/EditorRender.hpp>

#include <VadonDemo/Core/Core.hpp>
#include <VadonDemo/Core/Editor.hpp>

#include <VadonEditor/Model/Resource/ResourceSystem.hpp>
#include <VadonEditor/Model/Scene/SceneSystem.hpp>

#include <Vadon/ECS/World/World.hpp>

#include <Vadon/Model/Resource/ResourceSystem.hpp>

#include <Vadon/Render/Canvas/CanvasSystem.hpp>
#include <Vadon/Render/Canvas/CommandBuffer.hpp>

#include <Vadon/Render/Frame/CommandBuffer.hpp>
#include <Vadon/Render/Frame/Draw.hpp>
#include <Vadon/Render/Frame/FrameSystem.hpp>

#include <Vadon/Render/RHI/RHISystem.hpp>
#include <Vadon/Render/RHI/Device/Device.hpp>

#include <Vadon/Foundation/Editor/Network/Message/Message.hpp>
#include <Vadon/Foundation/Editor/Network/Message/Platform.hpp>

#include <numbers>

namespace
{
    constexpr ::Vadon::Foundation::UUID c_main_render_graph_uuid = Vadon::Utilities::UUIDLiteral("033d1d47-74fb-494a-aee6-58cb1ed876a4").result;
    
    constexpr ::Vadon::Foundation::UUID c_main_rt_uuid = Vadon::Utilities::UUIDLiteral("ba49c71a-d091-4886-ab2e-747d6511009e").result;
    constexpr ::Vadon::Foundation::UUID c_window_back_buffer_uuid = Vadon::Utilities::UUIDLiteral("6f0aa8d0-aaf1-428c-b8a7-d8ead7a83f63").result;

    constexpr ::Vadon::Foundation::UUID c_clear_pass_uuid = Vadon::Utilities::UUIDLiteral("ae4696f8-8136-41c6-ad7b-7a85aa0895c8").result;
    constexpr ::Vadon::Foundation::UUID c_canvas_pass_uuid = Vadon::Utilities::UUIDLiteral("10751914-d791-4e8a-a620-28884ec57f4c").result;
    constexpr ::Vadon::Foundation::UUID c_copy_main_rt_pass_uuid = Vadon::Utilities::UUIDLiteral("30c4536e-ebd1-4d91-b0b3-549c20656107").result;
    constexpr ::Vadon::Foundation::UUID c_dev_gui_pass_uuid = Vadon::Utilities::UUIDLiteral("9b9c5e79-5b6c-4539-be57-ebc3dde62416").result;
}

namespace VadonDemo::Render
{
    CanvasContextHandle EditorRender::get_scene_canvas_context(const VadonEditor::Model::Scene* scene)
    {
        VADON_ASSERT(scene != nullptr, "Scene must not be null!");

        auto scene_context_it = m_scene_canvas_contexts.find(scene);
        if (scene_context_it == m_scene_canvas_contexts.end())
        {
            Render& common_render = m_editor.get_core().get_render();
            CanvasContextHandle new_context = common_render.create_canvas_context();

            // Scene not displayed before, set up new context
            Vadon::Render::Canvas::RenderContext& render_context = common_render.get_context(new_context);

            Vadon::Core::EngineCoreInterface& engine_core = m_editor.get_engine_core();

            // Set up viewport based on main window
            {
                Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();
                const Vadon::Render::RHI::TextureDescription main_rt_desc = rhi_device.get_texture_description(m_main_render_target);

                Vadon::Render::Canvas::Viewport canvas_viewport;
                canvas_viewport.target = m_main_render_target;
                canvas_viewport.viewport_params.rectangle = {
                    .position = { 0, 0 },
                    .size = { main_rt_desc.width, main_rt_desc.height }
                };
                canvas_viewport.viewport_params.depth_min_max = { 0, 1 };

                render_context.viewports.push_back(canvas_viewport);
            }

            scene_context_it = m_scene_canvas_contexts.insert(std::make_pair(scene, new_context)).first;
        }

        return scene_context_it->second;
    }

    void EditorRender::init_entity(Vadon::ECS::EntityHandle entity)
    {
        Vadon::ECS::World& ecs_world = m_editor.get_common_editor().get_ecs_world();
        Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();

        Render& common_render = m_editor.get_core().get_render();

        // TODO: implement better decoupling of the main system from the component-specific logic
        // Have shared code for managing certain resources, but otherwise delegate to subsystems
        // (e.g SpriteTiling could use shared texture logic, the component should just provide parameters)
        auto canvas_component = component_manager.get_component<CanvasComponent>(entity);
        if(canvas_component.is_valid() == true)
        {
            // If Canvas item is set, assume it's already initialized
            // FIXME: check if context is correctly set?
            if (canvas_component->canvas_item.is_valid() == false)
            {
                const VadonEditor::Model::Scene* entity_scene = m_editor.get_common_editor().get_scene_system().find_entity_scene(entity);
                VADON_ASSERT(entity_scene != nullptr, "Cannot find scene!");

                const CanvasContextHandle scene_context = get_scene_canvas_context(entity_scene);
                common_render.init_canvas_entity(ecs_world, entity, scene_context);

                // Enqueue an update for our layers (just in case this entity caused the layer to be added)
                // FIXME: revise so we can track this explicitly and only do it when needed!
                set_layers_dirty();
            }
        }

        auto sprite_component = component_manager.get_component<SpriteTilingComponent>(entity);
        if (sprite_component.is_valid() == true)
        {
            load_texture_resource_data(sprite_component->texture);
            common_render.init_sprite_tiling_entity(ecs_world, entity);
        }

        auto fullscreen_effect_component = component_manager.get_component<FullscreenEffectComponent>(entity);
        if (fullscreen_effect_component.is_valid() == true)
        {
            load_shader_resource_data(fullscreen_effect_component->shader);
            common_render.init_fullscreen_effect_entity(ecs_world, entity);
        }
    }

    void EditorRender::load_texture_resource_data(TextureResourceID texture_id)
    {
        if (texture_id.is_valid() == false)
        {
            return;
        }

        // Reload texture
        VadonDemo::Render::Render& common_render = m_editor.get_core().get_render();
        common_render.init_texture_resource(texture_id);
    }

    void EditorRender::load_shader_resource_data(ShaderResourceID shader_id)
    {
        if (shader_id.is_valid() == false)
        {
            return;
        }

        // Reload shader
        VadonDemo::Render::Render& common_render = m_editor.get_core().get_render();
        common_render.init_shader_resource(shader_id);
    }

    EditorRender::EditorRender(Core::Editor& editor)
        : m_editor(editor)
        , m_layers_dirty(false)
    { }

    bool EditorRender::initialize()
    {
        Vadon::Render::RHI::Device& rhi_device = m_editor.get_engine_core().get_system<Vadon::Render::RHI::RHISystem>().get_device();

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
            VADON_ASSERT(m_main_render_target.is_valid() == true, "Failed to create main RT!");
        }

        if (init_frame_graph() == false)
        {
            return false;
        }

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

        return true;
    }

    bool EditorRender::init_frame_graph()
    {
        // TODO: find way to have more dynamic frame graph?
        Vadon::Render::FrameGraphInfo graph_info = {};
        graph_info.label = "Main Render Graph";
        graph_info.uuid = c_main_render_graph_uuid;

        Vadon::Render::FrameSystem& frame_system = m_editor.get_engine_core().get_system<Vadon::Render::FrameSystem>();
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

        {
            Vadon::Render::CustomPass canvas_pass = {};
            canvas_pass.uuid = c_canvas_pass_uuid;
            canvas_pass.parent_uuid = c_clear_pass_uuid;
            canvas_pass.execution = [this](Vadon::Render::CommandBuffer& command_buffer)
                {
                    if (m_editor.get_view().get_active_scene() == nullptr)
                    {
                        // Nothing to render
                        return;
                    }

                    if (m_layers_dirty == true)
                    {
                        update_dirty_layers();
                    }

                    CanvasContextHandle active_context = get_scene_canvas_context(m_editor.get_view().get_active_scene());
                    Vadon::Render::Canvas::RenderContext render_context;
                    Render& common_render = m_editor.get_core().get_render();
                    {
                        const Vadon::Render::Canvas::RenderContext& active_render_context = common_render.get_context(active_context);
                        render_context = active_render_context;
                    }

                    // Update viewport and camera rectangle
                    // FIXME: could set this just once?
                    {
                        Vadon::Core::EngineCoreInterface& engine_core = m_editor.get_engine_core();
                        Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

                        const Vadon::Render::RHI::TextureDescription main_rt_desc = rhi_device.get_texture_description(m_main_render_target);

                        render_context.camera.view_rectangle.size.x = main_rt_desc.width;
                        render_context.camera.view_rectangle.size.y = main_rt_desc.height;

                        render_context.viewports.back().viewport_params.rectangle.size = render_context.camera.view_rectangle.size;

                        render_context.layers.push_back(m_editor_layer);
                    }

                    // Update sprite tiling (needs the camera view rectangle)
                    {
                        Vadon::ECS::World& ecs_world = m_editor.get_common_editor().get_ecs_world();
                        auto sprite_query = ecs_world.get_component_manager().run_component_query<CanvasComponent&, SpriteTilingComponent&>();

                        Vadon::Render::Rectangle culling_rect = render_context.camera.view_rectangle;
                        culling_rect.size /= render_context.camera.zoom;

                        for (auto sprite_it = sprite_query.get_iterator(); sprite_it.is_valid() == true; sprite_it.next())
                        {
                            auto current_sprite_component = sprite_it.get_component<SpriteTilingComponent>();
                            const auto current_canvas_component = sprite_it.get_component<CanvasComponent>();

                            common_render.update_sprite_tiling_entity(current_canvas_component, current_sprite_component, culling_rect);
                        }
                    }

                    Vadon::Render::Canvas::CanvasSystem& canvas_system = m_editor.get_engine_core().get_system<Vadon::Render::Canvas::CanvasSystem>();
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
                    Vadon::Core::EngineCoreInterface& engine_core = m_editor.get_engine_core();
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

                    const Render& common_render = m_editor.get_core().get_render();
                    const FullscreenCopyRootConstants root_constants = common_render.get_copy_root_constants(m_main_render_target);

                    Vadon::Render::DrawCommand draw_command = {};
                    draw_command.base_index = 0;
                    draw_command.index_count = 0;
                    draw_command.base_instance = 0;
                    draw_command.instance_count = 1;
                    draw_command.base_vertex = 0;
                    draw_command.vertex_count = 3;
                    draw_command.root_constants = command_buffer.allocate_data(&root_constants, sizeof(FullscreenCopyRootConstants));
                    draw_command.shader = m_editor.get_core().get_render().get_copy_shader();

                    command_buffer.draw_command(draw_command);
                };

            frame_system.add_graph_render_pass(m_frame_graph, copy_main_rt_pass);
        }

        {
            Vadon::Render::CustomPass dev_gui_pass = {};
            dev_gui_pass.uuid = c_dev_gui_pass_uuid;
            dev_gui_pass.parent_uuid = c_copy_main_rt_pass_uuid;
            dev_gui_pass.execution = [this](Vadon::Render::CommandBuffer& /*command_buffer*/)
                {
                    // TODO: dev gui!
                };

            frame_system.add_graph_custom_pass(m_frame_graph, dev_gui_pass);
        }

        if (m_frame_graph.is_valid() == false)
        {
            return false;
        }

        return true;
    }

    void EditorRender::process_message(const char* data, size_t size)
    {
        ::Vadon::Foundation::EditorMessageReader message_reader(data, size);
        switch (message_reader.get_current_category())
        {
        case ::Vadon::Foundation::EditorMessageCategory::PLATFORM:
        {
            const char* message_data = message_reader.get_current_message_data();
            const ::Vadon::Foundation::EditorPlatformMessageHeader* platform_message_header = reinterpret_cast<const ::Vadon::Foundation::EditorPlatformMessageHeader*>(message_data);
            switch (platform_message_header->message_type)
            {
            case ::Vadon::Foundation::EditorPlatformMessageType::MANAGER_WINDOW_REQUEST:
            {
                Vadon::Core::EngineCoreInterface& engine_core = m_editor.get_engine_core();
                Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

                const ::Vadon::Foundation::EditorPlatformManagerWindowRequest* window_request = reinterpret_cast<const ::Vadon::Foundation::EditorPlatformManagerWindowRequest*>(message_data);

                // TODO: use ID to make sure this response was for us!
                Vadon::Render::RHI::WindowDescription render_window_desc = {};
                render_window_desc.platform_handle = window_request->handle;
                render_window_desc.queue = rhi_device.get_queue(Vadon::Render::RHI::QueueType::GRAPHICS, 0);
                // FIXME: get starting dimensions?
                render_window_desc.width = 1024;
                render_window_desc.height = 768;
                render_window_desc.format = Vadon::Render::RHI::WindowFormat::DEFAULT;

                m_render_window = rhi_device.create_window(render_window_desc);
                VADON_ASSERT(m_render_window.is_valid() == true, "Failed to create window!");
            }
            break;
            case ::Vadon::Foundation::EditorPlatformMessageType::PLATFORM_EVENT:
            {
                const ::Vadon::Foundation::EditorPlatformEventHeader* platform_event_header = reinterpret_cast<const ::Vadon::Foundation::EditorPlatformEventHeader*>(message_data);
                const char* platform_event_data = message_data + sizeof(::Vadon::Foundation::EditorPlatformEventHeader);
                switch (platform_event_header->event_type)
                {
                case ::Vadon::Foundation::PlatformEventType::WINDOW:
                {
                    // TODO: check whether window ID matches!
                    const ::Vadon::Foundation::PlatformWindowEvent* window_event = reinterpret_cast<const ::Vadon::Foundation::PlatformWindowEvent*>(platform_event_data);
                    using WindowEventType = ::Vadon::Foundation::PlatformWindowEventType;
                    switch (window_event->type)
                    {
                    case WindowEventType::RESIZED:
                    {
                        if (m_render_window.is_valid() == true)
                        {
                            Vadon::Core::EngineCoreInterface& engine_core = m_editor.get_engine_core();
                            Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

                            const uint16_t new_width = static_cast<uint16_t>(window_event->data1);
                            const uint16_t new_height = static_cast<uint16_t>(window_event->data2);

                            rhi_device.resize_window(m_render_window, new_width, new_height);
                        }
                    }
                    break;
                    }
                }
                break;
                }
            }
            break;
            }
        }
        break;
        }
    }
    
    bool EditorRender::project_loaded()
    {
        VadonEditor::Core::Editor& common_editor = m_editor.get_common_editor();
        VadonEditor::Model::SceneSystem& editor_scene_system = common_editor.get_scene_system();

        editor_scene_system.add_entity_event_callback(
            [this](const VadonEditor::Model::EntityEvent& event)
            {
                switch (event.type)
                {
                case VadonEditor::Model::EntityEventType::ADDED:
                    init_entity(event.entity);
                    break;
                case VadonEditor::Model::EntityEventType::REMOVED:
                    remove_entity(event.entity);
                    break;
                }
            }
        );

        editor_scene_system.add_component_event_callback(
            [this](const VadonEditor::Model::ComponentEvent& event)
            {
                if (event.component_type != Vadon::Utilities::TypeRegistry::get_type_id<CanvasComponent>()
                    && event.component_type != Vadon::Utilities::TypeRegistry::get_type_id<SpriteTilingComponent>()
                    && event.component_type != Vadon::Utilities::TypeRegistry::get_type_id<FullscreenEffectComponent>())
                {
                    return;
                }

                switch (event.type)
                {
                case VadonEditor::Model::ComponentEventType::ADDED:
                    init_entity(event.owner);
                    break;
                case VadonEditor::Model::ComponentEventType::EDITED:
                    update_entity(event.owner);
                    break;
                case VadonEditor::Model::ComponentEventType::REMOVED:
                    remove_entity(event.owner);
                    break;
                }
            }
        );

        VadonEditor::Model::ResourceSystem& editor_resource_system = common_editor.get_resource_system();
        editor_resource_system.register_event_callback(
            [this](const VadonEditor::Model::ResourceEvent& resource_event)
            {
                switch (resource_event.type)
                {
                case VadonEditor::Model::ResourceEventType::EDITED:
                {
                    Vadon::Core::EngineCoreInterface& engine_core = m_editor.get_engine_core();
                    Vadon::Model::ResourceSystem& resource_system = engine_core.get_system<Vadon::Model::ResourceSystem>();
                    Vadon::Model::ResourceHandle resource_handle = resource_system.find_resource(resource_event.resource);
                    VADON_ASSERT(resource_handle.is_valid() == true, "Resource not found!");

                    const Vadon::Model::ResourceInfo resource_info = resource_system.get_resource_info(resource_handle);
                    if (Vadon::Utilities::TypeRegistry::is_base_of(Vadon::Utilities::TypeRegistry::get_type_id<CanvasLayerDefinition>(), resource_info.type_id))
                    {
                        VadonDemo::Render::Render& common_render = m_editor.get_core().get_render();
                        common_render.update_layer_definition(CanvasLayerDefHandle::from_resource_handle(resource_handle));

                        set_layers_dirty();
                    }
                    else if (resource_info.type_id == Vadon::Utilities::TypeRegistry::get_type_id<TextureResource>())
                    {
                        const TextureResourceID texture_id = TextureResourceID::from_resource_id(resource_info.id);

                        // First unload the old texture
                        VadonDemo::Render::Render& common_render = m_editor.get_core().get_render();
                        common_render.unload_texture_resource(texture_id, m_frame_data.frame_counter);

                        Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

                        Vadon::ECS::World& ecs_world = m_editor.get_common_editor().get_ecs_world();
                        auto sprite_query = ecs_world.get_component_manager().run_component_query<CanvasComponent&, SpriteTilingComponent&>();

                        for (auto sprite_it = sprite_query.get_iterator(); sprite_it.is_valid() == true; sprite_it.next())
                        {
                            auto current_sprite_component = sprite_it.get_component<SpriteTilingComponent>();
                            if (current_sprite_component->texture != texture_id)
                            {
                                continue;
                            }

                            // Make sure texture is loaded
                            load_texture_resource_data(texture_id);

                            // Clear the canvas item
                            const auto current_canvas_component = sprite_it.get_component<CanvasComponent>();
                            Vadon::Render::Canvas::CommandBuffer& item_command_buffer = canvas_system.get_item_command_buffer(current_canvas_component->canvas_item);
                            item_command_buffer.get_data().clear();

                            // Reset rect (this will force an update)
                            current_sprite_component->reset_rect();
                        }
                    }
                    else if (resource_info.type_id == Vadon::Utilities::TypeRegistry::get_type_id<ShaderResource>())
                    {
                        const ShaderResourceID shader_id = ShaderResourceID::from_resource_id(resource_info.id);

                        // First unload the old shader
                        VadonDemo::Render::Render& common_render = m_editor.get_core().get_render();
                        common_render.unload_shader_resource(shader_id);

                        // Then re-load using new params
                        load_shader_resource_data(shader_id);
                    }
                }
                break;
                }
            }
        );

        // Create editor layer and item (e.g to show viewport rectangle)
        {
            Vadon::Render::Canvas::CanvasSystem& canvas_system = m_editor.get_engine_core().get_system<Vadon::Render::Canvas::CanvasSystem>();

            m_editor_layer = canvas_system.create_layer(Vadon::Render::Canvas::LayerInfo{});

            m_editor_item = canvas_system.create_item(Vadon::Render::Canvas::ItemInfo{ .layer = m_editor_layer });
            update_editor_layer();
        }

        return true;
    }

    void EditorRender::update()
    {
        // Update common render system
        VadonDemo::Render::Render& common_render = m_editor.get_core().get_render();
        common_render.update(m_frame_data.frame_counter);

        // Execute the frame graph
        Vadon::Core::EngineCoreInterface& engine_core = m_editor.get_engine_core();

        if (m_render_window.is_valid() == false)
        {
            // Render window not available yet
            return;
        }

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
            window_texture_barrier.after = { Vadon::Render::RHI::AccessFlags::RENDER_TARGET, Vadon::Render::RHI::ResourceLayout::RENDER_TARGET };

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

    void EditorRender::update_entity(Vadon::ECS::EntityHandle entity)
    {
        Vadon::ECS::World& ecs_world = m_editor.get_common_editor().get_ecs_world();
        Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();

        auto canvas_component = component_manager.get_component<CanvasComponent>(entity);
        if (canvas_component.is_valid() == true)
        {
            m_editor.get_core().get_render().update_canvas_entity(ecs_world, entity);
            set_layers_dirty();
        }

        auto sprite_component = component_manager.get_component<SpriteTilingComponent>(entity);
        if (sprite_component.is_valid() == true)
        {
            if (sprite_component->texture.is_valid() == true)
            {
                load_texture_resource_data(sprite_component->texture);
            }

            // Reset rect to make sure we redraw next frame
            sprite_component->reset_rect();
        }
        
        auto fullscreen_effect_component = component_manager.get_component<FullscreenEffectComponent>(entity);
        if (fullscreen_effect_component.is_valid() == true)
        {            
            m_editor.get_core().get_render().update_fullscreen_effect_entity(ecs_world, entity);
        }
    }

    void EditorRender::remove_entity(Vadon::ECS::EntityHandle entity)
    {
        Vadon::ECS::World& ecs_world = m_editor.get_common_editor().get_ecs_world();
        Vadon::ECS::ComponentManager& component_manager = ecs_world.get_component_manager();

        auto canvas_component = component_manager.get_component<CanvasComponent>(entity);
        if (canvas_component.is_valid() == true)
        {
            m_editor.get_core().get_render().remove_canvas_entity(ecs_world, entity);
        }

        auto sprite_component = component_manager.get_component<SpriteTilingComponent>(entity);
        if (sprite_component.is_valid() == true)
        {
            m_editor.get_core().get_render().remove_sprite_tiling_entity(ecs_world, entity);
        }

        auto fullscreen_effect_component = component_manager.get_component<FullscreenEffectComponent>(entity);
        if (fullscreen_effect_component.is_valid() == true)
        {
            m_editor.get_core().get_render().remove_fullscreen_effect_entity(ecs_world, entity);
        }
    }

    void EditorRender::update_background_sprite_entity(Vadon::ECS::EntityHandle entity)
    {
        Vadon::ECS::World& ecs_world = m_editor.get_common_editor().get_ecs_world();

        auto sprite_component = ecs_world.get_component_manager().get_component<SpriteTilingComponent>(entity);
        VADON_ASSERT(sprite_component.is_valid() == true, "Missing component!");
        
        // Make the rect empty so we're forced to recalculate next frame
        sprite_component->reset_rect();
    }

    void EditorRender::update_fullscreen_effect_entity(Vadon::ECS::EntityHandle entity)
    {
        Vadon::ECS::World& ecs_world = m_editor.get_common_editor().get_ecs_world();

        m_editor.get_core().get_render().update_fullscreen_effect_entity(ecs_world, entity);
    }

    void EditorRender::update_dirty_layers()
    {
        // The editor needs to display the layers in a specific way, so after using the common code path, we "fix up" for the editor afterward
        m_layers_dirty = false;

        Vadon::Core::EngineCoreInterface& engine_core = m_editor.get_engine_core();
        Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();
        VadonDemo::Render::Render& common_render = m_editor.get_core().get_render();

        for (auto context_pair : m_scene_canvas_contexts)
        {
            Vadon::Render::Canvas::RenderContext& current_context = common_render.get_context(context_pair.second);
            for (Vadon::Render::Canvas::LayerHandle current_layer_handle : current_context.layers)
            {
                const Vadon::Render::Canvas::LayerInfo current_layer_info = canvas_system.get_layer_info(current_layer_handle);

                // NOTE: filtering out "view agnostic" flag, in-editor we want to see how things are positioned w.r.t the viewport
                const auto flags_integral = Vadon::Utilities::to_integral(current_layer_info.flags) & ~Vadon::Utilities::to_integral(Vadon::Render::Canvas::LayerFlags::VIEW_AGNOSTIC);

                canvas_system.set_layer_flags(current_layer_handle, Vadon::Utilities::to_enum<Vadon::Render::Canvas::LayerFlags>(flags_integral));
            }
        }
    }

    void EditorRender::update_editor_layer()
    {
        Vadon::Core::EngineCoreInterface& engine_core = m_editor.get_engine_core();
        Vadon::Render::Canvas::CanvasSystem& canvas_system = engine_core.get_system<Vadon::Render::Canvas::CanvasSystem>();

        Vadon::Render::Canvas::CommandBuffer& item_command_buffer = canvas_system.get_item_command_buffer(m_editor_item);
        item_command_buffer.get_data().clear();

        // Add viewport
        {
            const Vadon::Math::Vector2& viewport_size = m_editor.get_core().get_global_config().viewport_size;

            Vadon::Render::Canvas::Rectangle viewport_rectangle;
            viewport_rectangle.color = Vadon::Math::ColorRGBA::from_rgba_vector(Vadon::Math::ColorVector{ 0.0f, 0.0f, 1.0f, 1.0f });
            viewport_rectangle.dimensions.size = viewport_size;
            viewport_rectangle.thickness = 1.0f;
            viewport_rectangle.filled = false;

            item_command_buffer.draw_rectangle(viewport_rectangle);
        }
    }
}