#if defined(VADON_DEVELOPER_GUI_IMGUI)
#include <VadonApp/Private/UI/Developer/ImGui/GUI.hpp>

#include <VadonApp/Core/Application.hpp>

#include <VadonApp/Platform/PlatformInterface.hpp>

#include <VadonApp/Private/UI/Developer/ImGui/GUIElements.hpp>
#include <VadonApp/Private/UI/Developer/ImGui/Fonts/fontawesome-webfont.inl>

#include <VadonApp/Platform/Input/Keyboard.hpp>

#include <VadonApp/UI/Developer/IconsFontAwesome7.h>

#include <Vadon/Math/Matrix.hpp>

#include <Vadon/Render/Frame/CommandBuffer.hpp>
#include <Vadon/Render/Frame/Draw.hpp>

#include <Vadon/Render/RHI/RHISystem.hpp>
#include <Vadon/Render/RHI/Device/Device.hpp>
#include <Vadon/Render/RHI/Resource/Sampler.hpp>

#include <Vadon/Render/Utilities/EmbeddedShader.hpp>

#include <Vadon/Utilities/Data/Alignment.hpp>
#include <Vadon/Utilities/Data/DataUtilities.hpp>
#include <Vadon/Utilities/Data/Visitor.hpp>

#include <Vadon/Utilities/Debugging/Assert.hpp>

#include <VadonApp/Private/UI/Developer/ImGui/GUIShader_VS.hpp>
#include <VadonApp/Private/UI/Developer/ImGui/GUIShader_PS.hpp>

#ifndef IM_ASSERT
#define IM_ASSERT(Expr) VADON_ASSERT(Expr, "Dear ImGui error!")
#endif

#include <imgui.h>
#include <imgui_stdlib.h> // NOTE: required to allow using std::string with input text

namespace VadonApp::Private::UI::Developer::ImGUI
{
    namespace
    {
        ImGuiStyleVar get_imgui_style_var(VadonApp::UI::Developer::GUIStyleVar index)
        {
            switch (index)
            {
            case VadonApp::UI::Developer::GUIStyleVar::CHILD_BORDER_SIZE:
                return ImGuiStyleVar_ChildBorderSize;
            }

            return ImGuiStyleVar_COUNT;
        }

        ImGuiWindowFlags get_imgui_window_flags(VadonApp::UI::Developer::WindowFlags flags)
        {
            // TODO: implement other flags and proper conversion!
            ImGuiWindowFlags imgui_flags = ImGuiWindowFlags_None;
            if (Vadon::Utilities::to_bool(flags & VadonApp::UI::Developer::WindowFlags::HORIZONTAL_SCROLLBAR))
            {
                imgui_flags |= ImGuiWindowFlags_HorizontalScrollbar;
            }

            return imgui_flags;
        }

        ImGuiInputTextFlags get_imgui_input_text_flags(VadonApp::UI::Developer::InputFlags flags)
        {
            // TODO: implement other flags and proper conversion!
            ImGuiInputTextFlags imgui_flags = ImGuiInputTextFlags_None;
            if (Vadon::Utilities::to_bool(flags & VadonApp::UI::Developer::InputFlags::ENTER_RETURNS_TRUE))
            {
                imgui_flags |= ImGuiInputTextFlags_EnterReturnsTrue;
            }
            else if (Vadon::Utilities::to_bool(flags & VadonApp::UI::Developer::InputFlags::READ_ONLY))
            {
                imgui_flags |= ImGuiInputTextFlags_ReadOnly;
            }

            return imgui_flags;
        }

        ImGuiMouseButton_ get_imgui_mouse_button(VadonApp::Platform::MouseButton mouse_button)
        {
            switch (mouse_button)
            {
            case VadonApp::Platform::MouseButton::LEFT:
                return ImGuiMouseButton_::ImGuiMouseButton_Left;
            case VadonApp::Platform::MouseButton::MIDDLE:
                return ImGuiMouseButton_::ImGuiMouseButton_Middle;
            case VadonApp::Platform::MouseButton::RIGHT:
                return ImGuiMouseButton_::ImGuiMouseButton_Right;
            }

            return ImGuiMouseButton_::ImGuiMouseButton_COUNT;
        }

        ImGuiKey get_imgui_key(VadonApp::Platform::KeyCode key_code)
        {
            switch (key_code)
            {
            case VadonApp::Platform::KeyCode::RETURN:
                return ImGuiKey_Enter;
            case VadonApp::Platform::KeyCode::ESCAPE:
                return ImGuiKey_Escape;
            case VadonApp::Platform::KeyCode::BACKSPACE:
                return ImGuiKey_Backspace;
            case VadonApp::Platform::KeyCode::SPACE:
                return ImGuiKey_Space;
            case VadonApp::Platform::KeyCode::KEY_0:
                return ImGuiKey_0;
            case VadonApp::Platform::KeyCode::KEY_1:
                return ImGuiKey_1;
            case VadonApp::Platform::KeyCode::KEY_2:
                return ImGuiKey_2;
            case VadonApp::Platform::KeyCode::KEY_3:
                return ImGuiKey_3;
            case VadonApp::Platform::KeyCode::KEY_4:
                return ImGuiKey_4;
            case VadonApp::Platform::KeyCode::KEY_5:
                return ImGuiKey_5;
            case VadonApp::Platform::KeyCode::KEY_6:
                return ImGuiKey_6;
            case VadonApp::Platform::KeyCode::KEY_7:
                return ImGuiKey_7;
            case VadonApp::Platform::KeyCode::KEY_8:
                return ImGuiKey_8;
            case VadonApp::Platform::KeyCode::KEY_9:
                return ImGuiKey_9;
            case VadonApp::Platform::KeyCode::KEY_a:
                return ImGuiKey_A;
            case VadonApp::Platform::KeyCode::KEY_b:
                return ImGuiKey_B;
            case VadonApp::Platform::KeyCode::KEY_c:
                return ImGuiKey_C;
            case VadonApp::Platform::KeyCode::KEY_d:
                return ImGuiKey_D;
            case VadonApp::Platform::KeyCode::KEY_e:
                return ImGuiKey_E;
            case VadonApp::Platform::KeyCode::KEY_f:
                return ImGuiKey_F;
            case VadonApp::Platform::KeyCode::KEY_g:
                return ImGuiKey_G;
            case VadonApp::Platform::KeyCode::KEY_h:
                return ImGuiKey_H;
            case VadonApp::Platform::KeyCode::KEY_i:
                return ImGuiKey_I;
            case VadonApp::Platform::KeyCode::KEY_j:
                return ImGuiKey_J;
            case VadonApp::Platform::KeyCode::KEY_k:
                return ImGuiKey_K;
            case VadonApp::Platform::KeyCode::KEY_l:
                return ImGuiKey_L;
            case VadonApp::Platform::KeyCode::KEY_m:
                return ImGuiKey_M;
            case VadonApp::Platform::KeyCode::KEY_n:
                return ImGuiKey_N;
            case VadonApp::Platform::KeyCode::KEY_o:
                return ImGuiKey_O;
            case VadonApp::Platform::KeyCode::KEY_p:
                return ImGuiKey_P;
            case VadonApp::Platform::KeyCode::KEY_q:
                return ImGuiKey_Q;
            case VadonApp::Platform::KeyCode::KEY_r:
                return ImGuiKey_R;
            case VadonApp::Platform::KeyCode::KEY_s:
                return ImGuiKey_S;
            case VadonApp::Platform::KeyCode::KEY_t:
                return ImGuiKey_T;
            case VadonApp::Platform::KeyCode::KEY_u:
                return ImGuiKey_U;
            case VadonApp::Platform::KeyCode::KEY_v:
                return ImGuiKey_V;
            case VadonApp::Platform::KeyCode::KEY_w:
                return ImGuiKey_W;
            case VadonApp::Platform::KeyCode::KEY_x:
                return ImGuiKey_X;
            case VadonApp::Platform::KeyCode::KEY_y:
                return ImGuiKey_Y;
            case VadonApp::Platform::KeyCode::KEY_z:
                return ImGuiKey_Z;
            case VadonApp::Platform::KeyCode::INSERT:
                return ImGuiKey_Insert;
            case VadonApp::Platform::KeyCode::HOME:
                return ImGuiKey_Home;
            case VadonApp::Platform::KeyCode::PAGE_UP:
                return ImGuiKey_PageUp;
            case VadonApp::Platform::KeyCode::DELETE_KEY:
                return ImGuiKey_Delete;
            case VadonApp::Platform::KeyCode::END:
                return ImGuiKey_End;
            case VadonApp::Platform::KeyCode::PAGE_DOWN:
                return ImGuiKey_PageDown;
            case VadonApp::Platform::KeyCode::RIGHT:
                return ImGuiKey_RightArrow;
            case VadonApp::Platform::KeyCode::LEFT:
                return ImGuiKey_LeftArrow;
            case VadonApp::Platform::KeyCode::DOWN:
                return ImGuiKey_DownArrow;
            case VadonApp::Platform::KeyCode::UP:
                return ImGuiKey_UpArrow;
            }
            return ImGuiKey_None;
        }

        VadonApp::Platform::Cursor get_platform_cursor(ImGuiMouseCursor_ imgui_cursor)
        {
            switch (imgui_cursor)
            {
            case ImGuiMouseCursor_Arrow:
                return VadonApp::Platform::Cursor::ARROW;
            case ImGuiMouseCursor_TextInput:
                return VadonApp::Platform::Cursor::TEXT_INPUT;
            case ImGuiMouseCursor_ResizeAll:
                return VadonApp::Platform::Cursor::RESIZE_ALL;
            case ImGuiMouseCursor_ResizeNS:
                return VadonApp::Platform::Cursor::RESIZE_NS;
            case ImGuiMouseCursor_ResizeEW:
                return VadonApp::Platform::Cursor::RESIZE_EW;
            case ImGuiMouseCursor_ResizeNESW:
                return VadonApp::Platform::Cursor::RESIZE_NESW;
            case ImGuiMouseCursor_ResizeNWSE:
                return VadonApp::Platform::Cursor::RESIZE_NWSE;
            case ImGuiMouseCursor_Hand:
                return VadonApp::Platform::Cursor::HAND;
            case ImGuiMouseCursor_NotAllowed:
                return VadonApp::Platform::Cursor::NOT_ALLOWED;
            }

            return VadonApp::Platform::Cursor::ARROW;
        }

        int32_t get_imgui_treenode_flags(GUISystem::TreeNodeFlags flags)
        {
            int32_t imgui_flags = ImGuiTreeNodeFlags_::ImGuiTreeNodeFlags_None;
            VADON_START_BITMASK_SWITCH(flags)
            {
            case GUISystem::TreeNodeFlags::SELECTED:
                imgui_flags |= ImGuiTreeNodeFlags_Selected;
                break;
            case GUISystem::TreeNodeFlags::FRAMED:
                imgui_flags |= ImGuiTreeNodeFlags_Framed;
                break;
            case GUISystem::TreeNodeFlags::DEFAULT_OPEN:
                imgui_flags |= ImGuiTreeNodeFlags_DefaultOpen;
                break;
            case GUISystem::TreeNodeFlags::OPEN_ON_DOUBLE_CLICK:
                imgui_flags |= ImGuiTreeNodeFlags_OpenOnDoubleClick;
                break;
            case GUISystem::TreeNodeFlags::OPEN_ON_ARROW:
                imgui_flags |= ImGuiTreeNodeFlags_OpenOnArrow;
                break;
            case GUISystem::TreeNodeFlags::LEAF:
                imgui_flags |= ImGuiTreeNodeFlags_Leaf;
                break;
            case GUISystem::TreeNodeFlags::BULLET:
                imgui_flags |= ImGuiTreeNodeFlags_Bullet;
                break;
            }

            return imgui_flags;
        }

        void imgui_process_text_input_event(const VadonApp::Platform::TextInputEvent& text_event)
        {
            ImGuiIO& io = ImGui::GetIO();
            io.AddInputCharactersUTF8(text_event.text);
        }

        struct alignas(16) ImGuiRootConstants
        {
            uint32_t texture_index;
            uint32_t sampler_index;
            uint32_t vertex_buffer;
            uint32_t vertex_offset;
        };

        struct alignas(16) ShaderVertexConstants
        {
            Vadon::Math::Matrix4 model_view_projection;
        };
    }

    struct GUISystem::Internal
    {
        static constexpr uint32_t c_init_streamer_capacity = 4096;

        GUISystem& m_gui_system;

        Vadon::Render::RHI::GraphicsShaderHandle m_shader;
        Vadon::Render::RHI::StreamerHandle m_streamer;
        Vadon::Render::RHI::TextureHandle m_fonts_texture;
        Vadon::Render::RHI::SamplerHandle m_sampler;

        std::unordered_map<size_t, Vadon::Render::RHI::TextureHandle> m_texture_lookup;
        size_t m_texture_counter;

        Vadon::Render::RHI::BufferOffset m_streamed_draw_data;
        uint32_t m_streamed_constants_offset;

        Internal(GUISystem& gui_system)
            : m_gui_system(gui_system)
        {

        }

        void render(Vadon::Render::CommandBuffer& command_buffer, const GUIRenderContext& context)
        {
            ImDrawData* imgui_draw_data = ImGui::GetDrawData();
            if (imgui_draw_data->DisplaySize.x <= 0.0f || imgui_draw_data->DisplaySize.y <= 0.0f)
            {
                // Nothing to draw
                return;
            }

            Vadon::Core::EngineCoreInterface& engine_core = m_gui_system.get_application().get_engine_core();
            Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

            // Update constant buffer
            {
                // Setup orthographic projection matrix into our constant buffer
                // Our visible imgui space lies from draw_data->DisplayPos (top left) to draw_data->DisplayPos+data_data->DisplaySize (bottom right). DisplayPos is (0,0) for single viewport apps.
                float L = imgui_draw_data->DisplayPos.x;
                float R = imgui_draw_data->DisplayPos.x + imgui_draw_data->DisplaySize.x;
                float T = imgui_draw_data->DisplaySize.y;
                float B = imgui_draw_data->DisplaySize.y + imgui_draw_data->DisplaySize.y;

                ShaderVertexConstants constant_buffer_data;
                constant_buffer_data.model_view_projection =
                {
                    { 2.0f / (R - L),   0.0f,           0.0f,       0.0f },
                    { 0.0f,         2.0f / (T - B),     0.0f,       0.0f },
                    { 0.0f,         0.0f,           0.5f,       0.0f },
                    { (R + L) / (L - R),  (T + B) / (B - T),    0.5f,       1.0f },
                };

                m_streamed_constants_offset = rhi_device.stream_constant_data(m_streamer, &m_streamed_constants_offset, static_cast<uint32_t>(sizeof(ShaderVertexConstants)));
            }

            uint32_t total_draw_command_num = 0;
            for (int cmd_list_index = 0; cmd_list_index < imgui_draw_data->CmdListsCount; ++cmd_list_index)
            {
                total_draw_command_num += imgui_draw_data->CmdLists[cmd_list_index]->CmdBuffer.Size;
            }

            // First collect batches for all vertices and indices (need the offsets for the root constants)
            // Place vertices first, then indices, so we can provide offsets for each draw command
            std::vector<Vadon::Render::RHI::DataBatch> draw_data_batches;
            draw_data_batches.resize(imgui_draw_data->CmdListsCount * 2);

            uint64_t vertex_data_size = 0;
            for (int cmd_list_index = 0; cmd_list_index < imgui_draw_data->CmdListsCount; ++cmd_list_index)
            {
                const ImDrawList* current_imgui_command_list = imgui_draw_data->CmdLists[cmd_list_index];

                // Gather vertices
                {
                    Vadon::Render::RHI::DataBatch& vertex_batch = draw_data_batches[cmd_list_index];
                    vertex_batch.data = current_imgui_command_list->VtxBuffer.Data;
                    vertex_batch.size = current_imgui_command_list->VtxBuffer.Size * sizeof(ImDrawVert);

                    vertex_data_size += vertex_batch.size;
                }

                // Gather indices
                {
                    Vadon::Render::RHI::DataBatch& index_batch = draw_data_batches[imgui_draw_data->CmdListsCount + cmd_list_index];
                    index_batch.data = current_imgui_command_list->IdxBuffer.Data;
                    index_batch.size = current_imgui_command_list->IdxBuffer.Size * sizeof(ImDrawIdx);
                }
            }

            Vadon::Render::RenderPassCommand render_pass_command = {};
            render_pass_command.targets = std::span<const Vadon::Render::RHI::TextureHandle>(&context.target, 1);

            Vadon::Render::RHI::StreamBufferDataDescription stream_buffer_desc = {};
            stream_buffer_desc.batches = draw_data_batches;
            stream_buffer_desc.alignment = std::max(static_cast<uint32_t>(alignof(ImDrawVert)), static_cast<uint32_t>(alignof(ImDrawIdx)));

            m_streamed_draw_data = rhi_device.stream_buffer_data(m_streamer, stream_buffer_desc);

            command_buffer.begin_render_pass(render_pass_command);

            command_buffer.set_viewports(std::span<const Vadon::Render::Viewport>(&context.viewport, 1));

            // Set the vertex shader constants buffer
            {
                Vadon::Render::RHI::SetRootBufferDescription vs_constants_desc = {};
                vs_constants_desc.buffer = rhi_device.get_streamer_constant_buffer(m_streamer);
                vs_constants_desc.root_index = 0;
                vs_constants_desc.usage = Vadon::Render::RHI::BufferUsage::CONSTANT;
                vs_constants_desc.offset = m_streamed_constants_offset;

                command_buffer.set_root_buffer(vs_constants_desc);
            }

            // Vertex data needs the global offset in streamer buffer
            // For index buffer, we can offset when we set the buffer
            uint32_t vertex_offset = static_cast<uint32_t>(m_streamed_draw_data.offset);
            uint32_t index_offset = 0;

            ImVec2 clip_off = imgui_draw_data->DisplayPos;

            Vadon::Render::DrawCommand draw_command = {};
            draw_command.shader = m_shader;
            draw_command.base_instance = 0;
            draw_command.instance_count = 1;
            draw_command.base_vertex = 0; // NOTE: we'll use vertex pulling instead of a vbuffer!
            draw_command.index_buffer = { 
                .type = Vadon::Render::RHI::IndexType::UINT16,
                .buffer = m_streamed_draw_data.buffer,
                .offset = m_streamed_draw_data.offset + vertex_data_size 
            };

            ImGuiRootConstants root_constants = {};
            root_constants.sampler_index = rhi_device.get_sampler_heap_index(m_sampler);
            root_constants.vertex_buffer = rhi_device.get_buffer_heap_index(m_streamed_draw_data.buffer, Vadon::Render::RHI::BufferUsage::SHADER_RESOURCE);

            for (int cmd_list_index = 0; cmd_list_index < imgui_draw_data->CmdListsCount; ++cmd_list_index)
            {
                const ImDrawList* current_imgui_command_list = imgui_draw_data->CmdLists[cmd_list_index];

                for (int32_t command_index = 0; command_index < current_imgui_command_list->CmdBuffer.Size; ++command_index)
                {
                    const ImDrawCmd& current_imgui_command = current_imgui_command_list->CmdBuffer.Data[command_index];

                    ImVec2 clip_min(current_imgui_command.ClipRect.x - clip_off.x, current_imgui_command.ClipRect.y - clip_off.y);
                    ImVec2 clip_max(current_imgui_command.ClipRect.z - clip_off.x, current_imgui_command.ClipRect.w - clip_off.y);

                    Vadon::Render::ScissorRectangle scissor_rect = {
                        Vadon::Math::Vector2i(clip_min.x, clip_min.y),
                        Vadon::Math::Vector2i(clip_max.x - clip_min.x, clip_max.y - clip_min.y)
                    };

                    command_buffer.set_scissors(std::span<Vadon::Render::ScissorRectangle>(&scissor_rect, 1));

                    if (current_imgui_command.UserCallback != nullptr)
                    {
                        // TODO: user callbacks?
                    }
                    else
                    {
                        // If all else fails, fall back on fonts texture and hope for the best...
                        // FIXME: proper fallback texture?
                        Vadon::Render::RHI::TextureHandle draw_texture = m_fonts_texture;
                        {
                            auto texture_it = m_texture_lookup.find(*static_cast<size_t*>(current_imgui_command.GetTexID()));
                            if (texture_it != m_texture_lookup.end())
                            {
                                draw_texture = texture_it->second;
                            }
                        }

                        root_constants.texture_index = rhi_device.get_texture_heap_index(draw_texture, Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE);
                        root_constants.vertex_offset = vertex_offset + current_imgui_command.VtxOffset;

                        draw_command.index_count = current_imgui_command.ElemCount;
                        draw_command.base_index = index_offset + current_imgui_command.IdxOffset;
                        draw_command.root_constants = command_buffer.allocate_data(&root_constants, sizeof(ImGuiRootConstants));

                        command_buffer.draw_command(draw_command);
                    }
                }

                vertex_offset += current_imgui_command_list->VtxBuffer.Size;
                index_offset += current_imgui_command_list->IdxBuffer.Size;
            }

            command_buffer.end_render_pass();

            // FIXME: this is not ideal!
            // Instead, GUI should have its own "RenderContext" which contains a streamer
            // Once the client is done with a frame, it can handle ending the streamer frame
            command_buffer.end_streamer_frame(m_streamer);
        }

        size_t register_texture(Vadon::Render::RHI::TextureHandle texture_handle)
        {
            const size_t texture_id = m_texture_counter++;
            m_texture_lookup[texture_id] = texture_handle;

            return texture_id;
        }
    };

    GUISystem::GUISystem(VadonApp::Core::Application& application)
        : VadonApp::Private::UI::Developer::GUISystem(application)
        , m_internal(std::make_unique<Internal>(*this))
    {
    }

    GUISystem::~GUISystem() = default;

    bool GUISystem::initialize()
    {
        // Setup Dear ImGui context
        // TODO: config options?
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        //io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
        //io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

        // Setup Dear ImGui style
        ImGui::StyleColorsDark();
        //ImGui::StyleColorsLight();

        // Setup Platform/Renderer backends
        if (init_platform() == false)
        {
            return false;
        }

        // Load Fonts
        // - If no fonts are loaded, dear imgui will use the default font. You can also load multiple fonts and use ImGui::PushFont()/PopFont() to select them.
        // - AddFontFromFileTTF() will return the ImFont* so you can store it if you need to select the font among multiple.
        // - If the file cannot be loaded, the function will return NULL. Please handle those errors in your application (e.g. use an assertion, or display an error and quit).
        // - The fonts will be rasterized at a given size (w/ oversampling) and stored into a texture when calling ImFontAtlas::Build()/GetTexDataAsXXXX(), which ImGui_ImplXXXX_NewFrame below will call.
        // - Use '#define IMGUI_ENABLE_FREETYPE' in your imconfig file to use Freetype for higher quality font rendering.
        // - Read 'docs/FONTS.md' for more instructions and details.
        // - Remember that in C/C++ if you want to include a backslash \ in a string literal you need to write a double backslash \\ !
        io.Fonts->AddFontDefault();

        // Set up FontAwesome fonts
        {
            const float base_font_size = 13.0f; // 13.0f is the size of the default font. Change to the font size you use.
            const float icon_font_size_pixels = base_font_size * 2.0f / 3.0f; // FontAwesome fonts need to have their sizes reduced by 2.0f/3.0f in order to align correctly
                
            // merge in icons from Font Awesome
            static const ImWchar icons_ranges[] = { ICON_MIN_FA, ICON_MAX_FA, 0 };
            ImFontConfig icons_config;
            icons_config.MergeMode = true;
            icons_config.PixelSnapH = true;
            icons_config.GlyphMinAdvanceX = icon_font_size_pixels;
            io.Fonts->AddFontFromMemoryCompressedTTF(font_awesome_webfont_compressed_data, font_awesome_webfont_compressed_size, icon_font_size_pixels, &icons_config, icons_ranges);
            // use FONT_ICON_FILE_NAME_FAR if you want regular instead of solid
        }

        //io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\segoeui.ttf", 18.0f);
        //io.Fonts->AddFontFromFileTTF("../../misc/fonts/DroidSans.ttf", 16.0f);
        //io.Fonts->AddFontFromFileTTF("../../misc/fonts/Roboto-Medium.ttf", 16.0f);
        //io.Fonts->AddFontFromFileTTF("../../misc/fonts/Cousine-Regular.ttf", 15.0f);
        //ImFont* font = io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\ArialUni.ttf", 18.0f, NULL, io.Fonts->GetGlyphRangesJapanese());
        //IM_ASSERT(font != NULL);

        if (!init_renderer())
        {
            return false;
        }

        // TODO: use configuration?

        log_message("ImGui initialized successfully!\n");
        return true;
    }

    void GUISystem::shutdown()
    {
        ImGui::DestroyContext();
        log_message("ImGui shut down successfully!\n");
    }

    GUISystem::IOFlags GUISystem::get_io_flags() const
    {
        IOFlags flags = IOFlags::NONE;
        ImGuiIO& io = ImGui::GetIO();

        if (io.WantCaptureMouse == true)
        {
            flags |= IOFlags::MOUSE_CAPTURE;
        }

        if (io.WantCaptureKeyboard == true)
        {
            flags |= IOFlags::KEYBOARD_CAPTURE;
        }

        if (io.WantTextInput == true)
        {
            flags |= IOFlags::TEXT_INPUT;
        }

        return flags;
    }

    GUIStyle GUISystem::get_style() const
    {
        ImGuiStyle& style = ImGui::GetStyle();
        return GUIStyle{
            .frame_padding = { style.FramePadding.x, style.FramePadding.y }
        };
    }

    void GUISystem::set_platform_window(VadonApp::Platform::WindowHandle window_handle)
    {
        // TODO: make use of the platform window?
        // ImGui doesn't actually use it, and for now we always assume just one window
        m_platform_data.window_handle = window_handle;
    }

    void GUISystem::set_platform_parameters(const GUIPlatformParameters& platform_params)
    {
        m_platform_data.performance_frequency = platform_params.performance_frequency;
        m_platform_data.mouse_global_state = platform_params.mouse_global_state;
    }

    void GUISystem::set_clipboard_text(std::string_view text)
    {
        m_platform_data.clipboard_text = text;
    }

    GUIPlatformState GUISystem::gather_platform_interface_state()
    {
        GUIPlatformState platform_state = {};

        VadonApp::Platform::PlatformInterface& platform_interface = m_application.get_system<VadonApp::Platform::PlatformInterface>();

        platform_state.window.focused = platform_interface.is_window_focused(m_platform_data.window_handle);
        if (platform_state.window.focused)
        {
            platform_state.mouse.position = platform_interface.get_global_mouse_state().position;
        }

        const VadonApp::Platform::WindowFlags platform_window_flags = platform_interface.get_window_flags(m_platform_data.window_handle);

        if (Vadon::Utilities::enum_has_any_flag(platform_window_flags, VadonApp::Platform::WindowFlags::MINIMIZED) == false)
        {
            platform_state.window.minimized = false;

            platform_state.window.position = platform_interface.get_window_position(m_platform_data.window_handle);
            platform_state.window.size = platform_interface.get_window_size(m_platform_data.window_handle);
            platform_state.window.drawable_size = platform_interface.get_window_drawable_size(m_platform_data.window_handle);
        }
        else
        {
            platform_state.window.minimized = true;
        }

        platform_state.performance_counter = platform_interface.get_performance_counter();

        return platform_state;
    }

    void GUISystem::apply_platform_interface_feedback(const GUIPlatformFeedback& feedback)
    {
        VadonApp::Platform::PlatformInterface& platform_interface = m_application.get_system<VadonApp::Platform::PlatformInterface>();

        if (feedback.show_cursor == true)
        {
            platform_interface.show_cursor(true);
            platform_interface.set_cursor(feedback.requested_cursor);
        }
        else
        {
            platform_interface.show_cursor(false);
        }

        if (feedback.warp_mouse == true)
        {
            platform_interface.warp_mouse(m_platform_data.window_handle, feedback.mouse_warp_pos);
        }
    }

    void GUISystem::start_frame(const GUIPlatformState& platform_state)
    {
        update_platform_state(platform_state);

        // Start the new ImGui frame
        // FIXME: some way to make sure user correctly used begin & end before this?
        ImGui::NewFrame();
    }

    void GUISystem::end_frame()
    {
        // Prepare the draw data, thus ending the frame
        ImGui::Render();
    }

    void GUISystem::render(Vadon::Render::CommandBuffer& command_buffer, const GUIRenderContext& context)
    {
        m_internal->render(command_buffer, context);
    }

    void GUISystem::show_demo_window(bool* open)
    {
        ImGui::ShowDemoWindow(open);
    }

    void GUISystem::push_id(std::string_view string_id)
    {
        ImGui::PushID(string_id.data());
    }

    void GUISystem::push_id(const void* pointer_id)
    {
        ImGui::PushID(pointer_id);
    }

    void GUISystem::push_id(int32_t int_id)
    {
        ImGui::PushID(int_id);
    }

    void GUISystem::pop_id()
    {
        ImGui::PopID();
    }

    GUISystem::ID GUISystem::get_id(std::string_view string_id)
    {
        return ImGui::GetID(string_id.data());
    }

    GUISystem::ID GUISystem::get_id(const void* pointer_id)
    {
        return ImGui::GetID(pointer_id);
    }

    void GUISystem::begin_disabled(bool disabled)
    {
        ImGui::BeginDisabled(disabled);
    }

    void GUISystem::end_disabled()
    {
        ImGui::EndDisabled();
    }

    Vadon::Math::Vector2 GUISystem::get_available_content_region() const
    {
        const ImVec2 content_region = ImGui::GetContentRegionAvail();
        return Vadon::Math::Vector2{ content_region.x, content_region.y };
    }

    Vadon::Math::Vector2 GUISystem::calculate_text_size(std::string_view text, std::string_view text_end, bool hide_after_double_hash, float wrap_width) const
    {
        const ImVec2 text_size = ImGui::CalcTextSize(text.data(), text_end.empty() ? nullptr : text_end.data(), hide_after_double_hash, wrap_width);
        return Vadon::Math::Vector2{ text_size.x, text_size.y };
    }

    void GUISystem::push_item_width(float item_width)
    {
        ImGui::PushItemWidth(item_width);
    }

    void GUISystem::pop_item_width()
    {
        ImGui::PopItemWidth();
    }

    void GUISystem::set_next_item_width(float item_width)
    {
        ImGui::SetNextItemWidth(item_width);
    }

    void GUISystem::push_style_var(GUIStyleVar index, float value)
    {
        ImGui::PushStyleVar(get_imgui_style_var(index), value);
    }

    void GUISystem::push_style_var(GUIStyleVar index, const Vadon::Math::Vector2& value)
    {
        ImGui::PushStyleVar(get_imgui_style_var(index), ImVec2(value.x, value.y));
    }

    void GUISystem::pop_style_var(int count)
    {
        ImGui::PopStyleVar(count);
    }

    bool GUISystem::begin_window(Window& window)
    {
        // TODO: add window initialization?
        //ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_FirstUseEver);
        //ImGui::SetNextWindowSize(ImVec2(0, 0), ImGuiCond_FirstUseEver);

        const bool enable_close = Vadon::Utilities::to_bool(window.flags & WindowFlags::ENABLE_CLOSE);
        if (enable_close == false)
        {
            return ImGui::Begin(window.title.c_str());
        }

        return ImGui::Begin(window.title.c_str(), &window.open);
    }

    void GUISystem::end_window()
    {
        ImGui::End();
    }

    bool GUISystem::is_window_focused() const
    {
        return ImGui::IsWindowFocused();
    }

    bool GUISystem::is_window_hovered() const
    {
        return ImGui::IsWindowHovered();
    }

    bool GUISystem::begin_child_window(const ChildWindow& window)
    {
        if (window.string_id.empty() == true)
        {
            return ImGui::BeginChild(window.int_id, ImVec2(window.size.x, window.size.y), window.border, get_imgui_window_flags(window.flags));
        }
        else
        {
            return ImGui::BeginChild(window.string_id.c_str(), ImVec2(window.size.x, window.size.y), window.border, get_imgui_window_flags(window.flags));
        }
    }

    void GUISystem::end_child_window()
    {
        ImGui::EndChild();
    }

    bool GUISystem::begin_popup(Window& popup)
    {
        return ImGui::BeginPopup(popup.title.c_str());
    }

    bool GUISystem::begin_popup_modal(Window& popup)
    {
        // TODO: flags to set whether to pass in pointer to open flag
        return ImGui::BeginPopupModal(popup.title.c_str(), nullptr);
    }

    void GUISystem::end_popup()
    {
        ImGui::EndPopup();
    }

    void GUISystem::open_popup(std::string_view id)
    {
        ImGui::OpenPopup(id.data());
    }

    void GUISystem::close_current_popup()
    {
        ImGui::CloseCurrentPopup();
    }

    bool GUISystem::begin_popup_context_item(std::string_view id)
    {
        return ImGui::BeginPopupContextItem(id.empty() == false ? id.data() : nullptr);
    }

    bool GUISystem::begin_main_menu_bar()
    {
        return ::ImGui::BeginMainMenuBar();
    }

    void GUISystem::end_main_menu_bar()
    {
        ::ImGui::EndMainMenuBar();
    }

    bool GUISystem::begin_menu_bar()
    {
        return ::ImGui::BeginMenuBar();
    }

    void GUISystem::end_menu_bar()
    {
        ::ImGui::EndMenuBar();
    }

    bool GUISystem::begin_menu(std::string_view label, bool enabled)
    {
        return ::ImGui::BeginMenu(label.data(), enabled);
    }

    void GUISystem::end_menu()
    {
        ::ImGui::EndMenu();
    }

    bool GUISystem::add_menu_item(const MenuItem& menu_item)
    {
        return ImGui::MenuItem(menu_item.label.c_str(), nullptr, menu_item.selected, menu_item.enabled);
    }

    bool GUISystem::push_tree_node(std::string_view label, TreeNodeFlags flags)
    {
        return ImGui::TreeNodeEx(label.data(), get_imgui_treenode_flags(flags));
    }

    bool GUISystem::push_tree_node(std::string_view id, std::string_view label, TreeNodeFlags flags)
    {
        return ImGui::TreeNodeEx(id.data(), get_imgui_treenode_flags(flags), label.data());
    }

    bool GUISystem::push_tree_node(const void* id, std::string_view label, TreeNodeFlags flags)
    {
        return ImGui::TreeNodeEx(id, get_imgui_treenode_flags(flags), label.data());
    }

    void GUISystem::pop_tree_node()
    {
        ImGui::TreePop();
    }

    bool GUISystem::draw_input_int(InputInt& input_int)
    {
        return ImGui::InputInt(input_int.label.c_str(), &input_int.input, 1, 100, get_imgui_input_text_flags(input_int.flags));
    }

    bool GUISystem::draw_input_int2(InputInt2& input_int)
    {
        // FIXME: is this safe to use this way?
        return ImGui::InputInt2(input_int.label.c_str(), &input_int.input.x, get_imgui_input_text_flags(input_int.flags));
    }

    bool GUISystem::draw_input_float(InputFloat& input_float)
    {
        return ImGui::InputFloat(input_float.label.c_str(), &input_float.input, 0.0f, 0.0f, "%.3f", get_imgui_input_text_flags(input_float.flags));
    }

    bool GUISystem::draw_input_float2(InputFloat2& input_float)
    {
        // FIXME: is this safe to use this way?
        return ImGui::InputFloat2(input_float.label.c_str(), &input_float.input.x, "%.3f", get_imgui_input_text_flags(input_float.flags));
    }

    bool GUISystem::draw_input_float3(InputFloat3& input_float)
    {
        // FIXME: is this safe to use this way?
        return ImGui::InputFloat3(input_float.label.c_str(), &input_float.input.x, "%.3f", get_imgui_input_text_flags(input_float.flags));
    }

    bool GUISystem::draw_input_text(InputText& input_text) 
    {
        if (input_text.multiline)
        {
            return ImGui::InputTextMultiline(input_text.label.c_str(), &input_text.input);
        }
        else
        {
            return ImGui::InputText(input_text.label.c_str(), &input_text.input, get_imgui_input_text_flags(input_text.flags));
        }
    }

    bool GUISystem::draw_slider_int(SliderInt& slider)
    {
        return ImGui::SliderInt(slider.label.c_str(), &slider.value, slider.min, slider.max, slider.format.empty() ? "%d" : slider.format.c_str());
    }

    bool GUISystem::draw_slider_int2(SliderInt2& slider)
    {
        // FIXME: is this safe to use this way?
        return ImGui::SliderInt2(slider.label.c_str(), &slider.value.x, slider.min, slider.max, slider.format.empty() ? "%d" : slider.format.c_str());
    }

    bool GUISystem::draw_slider_float(SliderFloat& slider)
    {
        return ImGui::SliderFloat(slider.label.c_str(), &slider.value, slider.min, slider.max, slider.format.empty() ? "%.3f" : slider.format.c_str());
    }

    bool GUISystem::draw_slider_float2(SliderFloat2& slider)
    {
        // FIXME: is this safe to use this way?
        return ImGui::SliderFloat2(slider.label.c_str(), &slider.value.x, slider.min, slider.max, slider.format.empty() ? "%.3f" : slider.format.c_str());
    }

    bool GUISystem::draw_color_edit(ColorEdit& color_edit, bool read_only)
    {
        // TODO: have ColorEdit cache the vector format so we don't have to convert every frame?
        const uint32_t original_color = color_edit.value.value;
        ImVec4 imgui_color_vec = ImGui::ColorConvertU32ToFloat4(original_color);
        ImGuiColorEditFlags flags = read_only ? (ImGuiColorEditFlags_NoPicker | ImGuiColorEditFlags_NoOptions | ImGuiColorEditFlags_NoInputs) : ImGuiColorEditFlags_None;
        if (ImGui::ColorEdit4(color_edit.label.c_str(), &imgui_color_vec.x, flags) == true)
        {
            color_edit.value.value = ImGui::ColorConvertFloat4ToU32(imgui_color_vec);
            return true;
        }

        return false;
    }

    bool GUISystem::draw_selectable(std::string_view label, bool is_selected)
    {
        return ImGui::Selectable(label.data(), is_selected);
    }

    bool GUISystem::draw_button(const Button& button)
    {
        return ImGui::Button(button.label.c_str());
    }

    bool GUISystem::draw_checkbox(Checkbox& checkbox)
    {
        return ImGui::Checkbox(checkbox.label.c_str(), &checkbox.checked);
    }

    bool GUISystem::draw_list_box(ListBox& list_box, bool* double_clicked)
    {
        if (double_clicked)
        {
            *double_clicked = false;
        }

        if (ImGui::BeginListBox(list_box.label.c_str(), ImVec2{ list_box.size.x, list_box.size.y }))
        {
            int32_t current_item_index = 0;
            for (const std::string& current_item : list_box.items)
            {
                const bool is_selected = (current_item_index == list_box.selected_item);
                if (ImGui::Selectable(current_item.c_str(), is_selected))
                {
                    list_box.selected_item = current_item_index;
                }

                if (double_clicked)
                {
                    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))
                    {
                        *double_clicked = true;
                    }
                }

                if (is_selected)
                {
                    ImGui::SetItemDefaultFocus();
                }

                ++current_item_index;
            }
            ImGui::EndListBox();
            return true;
        }

        return false;
    }

    bool GUISystem::draw_combo_box(ComboBox& combo_box)
    {
        const char* preview_item = (combo_box.has_valid_selection() == false) ? nullptr : combo_box.items[combo_box.selected_item].c_str();
        if (ImGui::BeginCombo(combo_box.label.c_str(), preview_item) == true)
        {
            int32_t current_item_index = 0;
            for (const std::string& current_item : combo_box.items)
            {
                const bool is_selected = (current_item_index == combo_box.selected_item);
                if (ImGui::Selectable(current_item.c_str(), is_selected) == true)
                {
                    combo_box.selected_item = current_item_index;
                }
                if (is_selected)
                {
                    ImGui::SetItemDefaultFocus();   // Set the initial focus when opening the combo (scrolling + for keyboard navigation support in the upcoming navigation branch)
                }
                ++current_item_index;
            }
            ImGui::EndCombo();
            return true;
        }

        return false;
    }

    bool GUISystem::begin_list_box(std::string_view label, const Vadon::Math::Vector2& size)
    {
        return ImGui::BeginListBox(label.data(), ImVec2{ size.x, size.y });
    }

    void GUISystem::end_list_box()
    {
        ImGui::EndListBox();
    }

    bool GUISystem::begin_table(const Table& table)
    {
        // FIXME: make flags modifiable!
        return ImGui::BeginTable(table.label.c_str(), table.column_count, ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY, ImVec2(table.outer_size.x, table.outer_size.y));
    }

    void GUISystem::next_table_column()
    {
        ImGui::TableNextColumn();
    }

    void GUISystem::end_table()
    {
        ImGui::EndTable();
    }

    void GUISystem::add_separator()
    {
        ImGui::Separator();
    }

    void GUISystem::add_text(std::string_view text)
    {
        ImGui::Text(text.data());
    }

    void GUISystem::add_text_unformatted(std::string_view text)
    {
        ImGui::TextUnformatted(text.data(), std::to_address(text.end()));
    }

    void GUISystem::add_text_wrapped(std::string_view text)
    {
        ImGui::TextWrapped(text.data());
    }

    void GUISystem::add_separator_text(std::string_view text)
    {
        ImGui::SeparatorText(text.data());
    }

    void GUISystem::draw_clipped_text_list(const TextBuffer& text_buffer)
    {
        ImGuiListClipper clipper;
        const int line_count = static_cast<int>(text_buffer.line_offsets.size());
        clipper.Begin(line_count);
        while (clipper.Step() == true)
        {
            for (int line_index = clipper.DisplayStart; line_index < clipper.DisplayEnd; ++line_index)
            {
                const char* line_start = text_buffer.buffer.data() + text_buffer.line_offsets[line_index];
                const char* line_end = ((line_index + 1) < line_count) ? (text_buffer.buffer.data() + text_buffer.line_offsets[line_index + 1] - 1) : std::to_address(text_buffer.buffer.end());
                ImGui::TextUnformatted(line_start, line_end);
            }
        }
        clipper.End();
    }

    void GUISystem::set_item_tooltip(std::string_view tooltip_text)
    {
        ImGui::SetItemTooltip(tooltip_text.data());
    }

    void GUISystem::same_line()
    {
        ImGui::SameLine();
    }

    void GUISystem::set_scroll_x(float ratio)
    {
        ImGui::SetScrollHereX(ratio);
    }

    void GUISystem::set_scroll_y(float ratio)
    {
        ImGui::SetScrollHereY(ratio);
    }

    bool GUISystem::is_item_hovered() const
    {
        return ImGui::IsItemHovered();
    }

    bool GUISystem::is_item_active() const
    {
        return ImGui::IsItemActive();
    }

    bool GUISystem::is_item_focused() const
    {
        return ImGui::IsItemFocused();
    }

    bool GUISystem::is_item_clicked(VadonApp::Platform::MouseButton mouse_button) const
    {
        return ImGui::IsItemClicked(get_imgui_mouse_button(mouse_button));
    }

    bool GUISystem::is_item_toggled_open() const
    {
        return ImGui::IsItemToggledOpen();
    }

    bool GUISystem::is_item_edited() const
    {
        return ImGui::IsItemEdited();
    }

    bool GUISystem::is_key_down(VadonApp::Platform::KeyCode key) const
    {
        return ImGui::IsKeyDown(get_imgui_key(key));
    }

    bool GUISystem::is_key_pressed(VadonApp::Platform::KeyCode key, bool repeat) const
    {
        return ImGui::IsKeyPressed(get_imgui_key(key), repeat);
    }

    bool GUISystem::is_key_released(VadonApp::Platform::KeyCode key) const
    {
        return ImGui::IsKeyReleased(get_imgui_key(key));
    }

    bool GUISystem::is_mouse_down(VadonApp::Platform::MouseButton button) const
    {
        return ImGui::IsMouseDown(get_imgui_mouse_button(button));
    }

    bool GUISystem::is_mouse_clicked(VadonApp::Platform::MouseButton button, bool repeat) const
    {
        return ImGui::IsMouseClicked(get_imgui_mouse_button(button), repeat);
    }

    bool GUISystem::is_mouse_released(VadonApp::Platform::MouseButton button) const
    {
        return ImGui::IsMouseReleased(get_imgui_mouse_button(button));
    }

    bool GUISystem::is_mouse_double_clicked(VadonApp::Platform::MouseButton button) const
    {
        return ImGui::IsMouseDoubleClicked(get_imgui_mouse_button(button));
    }

    bool GUISystem::init_platform()
    {
        ImGuiIO& io = ImGui::GetIO();
        IM_ASSERT(io.BackendPlatformUserData == nullptr);

        // Setup backend capabilities flags
        io.BackendPlatformUserData = nullptr;
        io.BackendPlatformName = "imgui_impl_platform_engineapp";
        io.BackendFlags |= ImGuiBackendFlags_HasMouseCursors;       // We can honor GetMouseCursor() values (optional)
        io.BackendFlags |= ImGuiBackendFlags_HasSetMousePos;        // We can honor io.WantSetMousePos requests (optional, rarely used)

        io.SetClipboardTextFn = &GUISystem::set_clipboard_text;
        io.GetClipboardTextFn = &GUISystem::get_clipboard_text;
        io.ClipboardUserData = this;

        // From 2.0.5: Set SDL hint to receive mouse click events on window focus, otherwise SDL doesn't emit the event.
        // Without this, when clicking to gain focus, our widgets wouldn't activate even though they showed as hovered.
        // (This is unfortunately a global SDL setting, so enabling it might have a side-effect on your application.
        // It is unlikely to make a difference, but if your app absolutely needs to ignore the initial on-focus click:
        // you can ignore SDL_MOUSEBUTTONDOWN events coming right after a SDL_WINDOWEVENT_FOCUS_GAINED)
#ifdef SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH
        SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
#endif

        // From 2.0.22: Disable auto-capture, this is preventing drag and drop across multiple windows (see #5710)
#ifdef SDL_HINT_MOUSE_AUTO_CAPTURE
        SDL_SetHint(SDL_HINT_MOUSE_AUTO_CAPTURE, "0");
#endif

        return true;
    }

    bool GUISystem::init_renderer()
    {
        Vadon::Core::EngineCoreInterface& engine_core = m_application.get_engine_core();

        Vadon::Render::RHI::Device& rhi_device = engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();
        const Vadon::Render::RHI::DeviceDescription device_desc = rhi_device.get_description();

        ImGuiIO& io = ImGui::GetIO();
        IM_ASSERT(io.BackendRendererUserData == nullptr);

        // Setup backend capabilities flags
        io.BackendRendererUserData = nullptr;
        io.BackendRendererName = "imgui_impl_renderer_vadon";
        io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;  // We can honor the ImDrawCmd::VtxOffset field, allowing for large meshes.

        // Create shaders
        {
            Vadon::Render::RHI::ShaderStageDescription shader_stages[2] = {};
            // FIXME: this is a bit hacky, ideally we shouldn't need to check!
            // Instead, have a "null entry"?
            if (device_desc.graphics_api != Vadon::Render::RHI::GraphicsAPI::NULL_API)
            {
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
            }

            // FIXME: get RT info from config?
            Vadon::Render::RHI::ShaderRenderTargetInfo shader_rts[] = {
                {
                    .format = Vadon::Render::RHI::Format::RGBA8_UNORM,
                    .color_blend = { Vadon::Render::RHI::BlendFactor::SRC_ALPHA, Vadon::Render::RHI::BlendFactor::ONE_MINUS_SRC_ALPHA, Vadon::Render::RHI::BlendOperation::ADD },
                    .write_mask = Vadon::Render::RHI::BlendColorWriteMask::COLOR_RGBA,
                    .blend_enabled = true
                }
            };

            Vadon::Render::RHI::GraphicsShaderDescription shader_desc = {};
            shader_desc.stages = shader_stages;
            shader_desc.output_merger.render_targets = shader_rts;

            m_internal->m_shader = rhi_device.create_graphics_shader(shader_desc);
            if (m_internal->m_shader.is_valid() == false)
            {
                log_error("Developer GUI: failed to create shader!\n");
                return false;
            }
        }

        // Create streamer
        {
            // Have enough room for both constant buffer and draw vertices
            Vadon::Render::RHI::StreamerDescription streamer_desc = {};
            streamer_desc.constant_buffer_size = static_cast<uint32_t>(4 * Vadon::Utilities::align_up(sizeof(ShaderVertexConstants), 256)); // FIXME: get alignment requirement from device!
            streamer_desc.dynamic_buffer_description.usage = Vadon::Render::RHI::BufferUsage::INDEX | Vadon::Render::RHI::BufferUsage::SHADER_RESOURCE | Vadon::Render::RHI::BufferUsage::BYTE_ADDRESS;
            streamer_desc.queued_frames = 3;
            streamer_desc.capacity = Internal::c_init_streamer_capacity * (sizeof(ImDrawVert) + sizeof(ImDrawIdx));

            m_internal->m_streamer = rhi_device.create_streamer(streamer_desc);
        }

        // Create fonts texture
        {
            // Build texture atlas
            unsigned char* pixels;
            int width, height;
            io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);

            // Upload texture to graphics system
            {
                Vadon::Render::RHI::TextureDescription texture_desc = {};
                texture_desc.type = Vadon::Render::RHI::TextureType::TEXTURE_2D;
                texture_desc.format = Vadon::Render::RHI::Format::RGBA8_UNORM;
                texture_desc.usage = Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE;

                texture_desc.width = static_cast<uint16_t>(width);
                texture_desc.height = static_cast<uint16_t>(height);
                texture_desc.depth = 1;
                texture_desc.mip_count = 1;
                texture_desc.layer_count = 1;
                texture_desc.sample_count = 1;

                m_internal->m_fonts_texture = rhi_device.create_texture(texture_desc);

                Vadon::Render::RHI::TextureSubresourceUploadDescription texture_subresource_uploads[1] = {};
                Vadon::Render::RHI::TextureSubresourceUploadDescription& fonts_texture_subresource = texture_subresource_uploads[0];

                // FIXME: get the per-pixel size from format!
                fonts_texture_subresource.data = pixels;
                fonts_texture_subresource.slice_count = 1;
                fonts_texture_subresource.row_pitch = sizeof(uint32_t) * width;
                fonts_texture_subresource.slice_pitch = sizeof(uint32_t) * width * height;

                Vadon::Render::RHI::TextureUploadDescription texture_uploads[1] = {};
                Vadon::Render::RHI::TextureUploadDescription& fonts_texture_upload = texture_uploads[0];
                fonts_texture_upload.subresources = texture_subresource_uploads;
                fonts_texture_upload.texture = m_internal->m_fonts_texture;
                fonts_texture_upload.after = { Vadon::Render::RHI::AccessFlags::SHADER_RESOURCE, Vadon::Render::RHI::ResourceLayout::SHADER_RESOURCE };

                rhi_device.upload_resource_data(rhi_device.get_queue(Vadon::Render::RHI::QueueType::GRAPHICS, 0), std::span<Vadon::Render::RHI::BufferUploadDescription>(), texture_uploads);

                // Store texture in the lookup
                const size_t fonts_texture_id = m_internal->register_texture(m_internal->m_fonts_texture);

                // Give ImGui the texture ID for fonts
                io.Fonts->SetTexID((ImTextureID)fonts_texture_id);
            }

            // Prepare sampler
            // (Bilinear sampling is required by default. Set 'io.Fonts->Flags |= ImFontAtlasFlags_NoBakedLines' or 'style.AntiAliasedLinesUseTex = false' to allow point/nearest sampling)
            {
                Vadon::Render::RHI::SamplerDescription sampler_description = {};
                sampler_description.filters.min = Vadon::Render::RHI::SamplerFilter::LINEAR;
                sampler_description.filters.mag = Vadon::Render::RHI::SamplerFilter::LINEAR;
                sampler_description.filters.mip = Vadon::Render::RHI::SamplerFilter::LINEAR;

                m_internal->m_sampler = rhi_device.create_sampler(sampler_description);
            }
        }

        return true;
    }

    void GUISystem::update_platform_state(const GUIPlatformState& platform_state)
    {
        ImGuiIO& io = ImGui::GetIO();

        // Setup display size (every frame to accommodate for window resizing)
        int32_t width, height;
        if (platform_state.window.minimized)
        {
            width = height = 0;
        }
        else
        {
            width = platform_state.window.size.x;
            height = platform_state.window.size.y;
        }

        io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
        if ((width > 0) && (height > 0))
        {
            io.DisplayFramebufferScale = ImVec2(static_cast<float>(platform_state.window.drawable_size.x) / width, static_cast<float>(platform_state.window.drawable_size.y) / height);
        }

        // Setup time step (we don't use SDL_GetTicks() because it is using millisecond resolution)
        io.DeltaTime = m_platform_data.current_time > 0 ? (float)((double)(platform_state.performance_counter - m_platform_data.current_time) / m_platform_data.performance_frequency) : (float)(1.0f / 60.0f);
        m_platform_data.current_time = platform_state.performance_counter;

        if (m_platform_data.pending_mouse_leave_frame && (m_platform_data.pending_mouse_leave_frame >= ImGui::GetFrameCount()) && (m_platform_data.mouse_buttons_down == 0))
        {
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
            m_platform_data.pending_mouse_leave_frame = 0;
        }

        update_mouse_data(platform_state);
        update_mouse_cursor(platform_state);

        // Update game controllers (if enabled and available)
        update_gamepads(platform_state);
    }

    void GUISystem::process_platform_events(const GUIPlatformState& platform_state)
    {
        auto platform_event_visitor = Vadon::Utilities::VisitorOverloadList{
            [this](const VadonApp::Platform::WindowEvent& window_event)
            {
                if (window_event.type == VadonApp::Platform::WindowEventType::ENTER)
                {
                    m_platform_data.pending_mouse_leave_frame = 0;
                }
                else if (window_event.type == VadonApp::Platform::WindowEventType::LEAVE)
                {
                    m_platform_data.pending_mouse_leave_frame = ImGui::GetFrameCount() + 1;
                }

                ImGuiIO& io = ImGui::GetIO();
                if (window_event.type == VadonApp::Platform::WindowEventType::FOCUS_GAINED)
                {
                    io.AddFocusEvent(true);
                }
                else if (window_event.type == VadonApp::Platform::WindowEventType::FOCUS_LOST)
                {
                    io.AddFocusEvent(false);
                }
            },
            [](const VadonApp::Platform::MouseMotionEvent& mouse_motion)
            {
                ImGuiIO& io = ImGui::GetIO();
                io.AddMousePosEvent(static_cast<float>(mouse_motion.position.x), static_cast<float>(mouse_motion.position.y));
            },
            [this](const VadonApp::Platform::MouseButtonEvent& mouse_button)
            {
                ImGuiIO& io = ImGui::GetIO();
                const ImGuiMouseButton_ imgui_mouse_button = get_imgui_mouse_button(mouse_button.button);

                io.AddMouseButtonEvent(imgui_mouse_button, mouse_button.down); // TODO: map application button code to ImGui button code!
                m_platform_data.mouse_buttons_down = mouse_button.down ? (m_platform_data.mouse_buttons_down | (1 << imgui_mouse_button)) : (m_platform_data.mouse_buttons_down & ~(1 << imgui_mouse_button));
            },
            [](const VadonApp::Platform::MouseWheelEvent& mouse_wheel)
            {
                const float wheel_x = -mouse_wheel.precise_x;
                const float wheel_y = mouse_wheel.precise_y;

                ImGuiIO& io = ImGui::GetIO();
                io.AddMouseWheelEvent(wheel_x, wheel_y);
            },
            [](const VadonApp::Platform::KeyboardEvent& keyboard_event)
            {
                ImGuiIO& io = ImGui::GetIO();
                io.AddKeyEvent(ImGuiMod_Ctrl, Vadon::Utilities::to_bool(keyboard_event.modifiers & VadonApp::Platform::KeyModifiers::CTRL));
                io.AddKeyEvent(ImGuiMod_Shift, Vadon::Utilities::to_bool(keyboard_event.modifiers & VadonApp::Platform::KeyModifiers::SHIFT));
                io.AddKeyEvent(ImGuiMod_Alt, Vadon::Utilities::to_bool(keyboard_event.modifiers & VadonApp::Platform::KeyModifiers::ALT));
                io.AddKeyEvent(ImGuiMod_Super, Vadon::Utilities::to_bool(keyboard_event.modifiers & VadonApp::Platform::KeyModifiers::GUI));

                ImGuiKey key = get_imgui_key(keyboard_event.key);
                io.AddKeyEvent(key, keyboard_event.down);

                io.SetKeyEventNativeData(key, keyboard_event.native_code, keyboard_event.native_scancode, keyboard_event.native_scancode); // To support legacy indexing (<1.87 user code).
            },
            [](const VadonApp::Platform::TextInputEvent& text_event)
            {
                imgui_process_text_input_event(text_event);
            },
            [](auto) { /* Default, do nothing */}
        };

        for (const VadonApp::Platform::PlatformEvent& current_event : platform_state.events)
        {
            std::visit(platform_event_visitor, current_event);
        }
    }

    void GUISystem::update_mouse_data(const GUIPlatformState& platform_state)
    {
        // We forward mouse input when focused
        if (platform_state.window.focused)
        {
            ImGuiIO& io = ImGui::GetIO();
            // (Optional) Set OS mouse position from Dear ImGui if requested (rarely used, only when ImGuiConfigFlags_NavEnableSetMousePos is enabled by user)
            if (io.WantSetMousePos)
            {
                m_platform_feedback.warp_mouse = true;
                m_platform_feedback.mouse_warp_pos = Vadon::Math::Vector2i(static_cast<int>(io.MousePos.x), static_cast<int>(io.MousePos.y));
            }
            else
            {
                m_platform_feedback.warp_mouse = false;
            }

            // (Optional) Fallback to provide mouse position when focused
            if (m_platform_data.mouse_global_state && (m_platform_data.mouse_buttons_down == 0))
            {
                const Vadon::Math::Vector2i mouse_window_position = platform_state.mouse.position - platform_state.window.position;
                io.AddMousePosEvent(static_cast<float>(mouse_window_position.x), static_cast<float>(mouse_window_position.y));
            }
        }
    }

    void GUISystem::update_mouse_cursor(const GUIPlatformState& /*platform_state*/)
    {
        ImGuiIO& io = ImGui::GetIO();
        if (io.ConfigFlags & ImGuiConfigFlags_NoMouseCursorChange)
        {
            return;
        }

        ImGuiMouseCursor imgui_cursor = ImGui::GetMouseCursor();
        if (io.MouseDrawCursor || imgui_cursor == ImGuiMouseCursor_None)
        {
            // Hide OS mouse cursor if imgui is drawing it or if it wants no cursor
            m_platform_feedback.show_cursor = false;
        }
        else
        {
            // Show OS mouse cursor
            m_platform_feedback.requested_cursor = get_platform_cursor(Vadon::Utilities::to_enum<ImGuiMouseCursor_>(imgui_cursor));
            m_platform_feedback.show_cursor = true;
        }
    }

    void GUISystem::update_gamepads(const GUIPlatformState& /*platform_state*/)
    {
        // TODO!!!
#if 0
        ImGuiIO& io = ImGui::GetIO();
        if ((io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad) == 0) // FIXME: Technically feeding gamepad shouldn't depend on this now that they are regular inputs.
            return;

        // Get gamepad
        io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
        SDL_GameController* game_controller = SDL_GameControllerOpen(0);
        if (!game_controller)
            return;
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad;

        // Update gamepad inputs
#define IM_SATURATE(V)                      (V < 0.0f ? 0.0f : V > 1.0f ? 1.0f : V)
#define MAP_BUTTON(KEY_NO, BUTTON_NO)       { io.AddKeyEvent(KEY_NO, SDL_GameControllerGetButton(game_controller, BUTTON_NO) != 0); }
#define MAP_ANALOG(KEY_NO, AXIS_NO, V0, V1) { float vn = (float)(SDL_GameControllerGetAxis(game_controller, AXIS_NO) - V0) / (float)(V1 - V0); vn = IM_SATURATE(vn); io.AddKeyAnalogEvent(KEY_NO, vn > 0.1f, vn); }
        const int thumb_dead_zone = 8000;           // SDL_gamecontroller.h suggests using this value.
        MAP_BUTTON(ImGuiKey_GamepadStart, SDL_CONTROLLER_BUTTON_START);
        MAP_BUTTON(ImGuiKey_GamepadBack, SDL_CONTROLLER_BUTTON_BACK);
        MAP_BUTTON(ImGuiKey_GamepadFaceLeft, SDL_CONTROLLER_BUTTON_X);              // Xbox X, PS Square
        MAP_BUTTON(ImGuiKey_GamepadFaceRight, SDL_CONTROLLER_BUTTON_B);              // Xbox B, PS Circle
        MAP_BUTTON(ImGuiKey_GamepadFaceUp, SDL_CONTROLLER_BUTTON_Y);              // Xbox Y, PS Triangle
        MAP_BUTTON(ImGuiKey_GamepadFaceDown, SDL_CONTROLLER_BUTTON_A);              // Xbox A, PS Cross
        MAP_BUTTON(ImGuiKey_GamepadDpadLeft, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        MAP_BUTTON(ImGuiKey_GamepadDpadRight, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        MAP_BUTTON(ImGuiKey_GamepadDpadUp, SDL_CONTROLLER_BUTTON_DPAD_UP);
        MAP_BUTTON(ImGuiKey_GamepadDpadDown, SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        MAP_BUTTON(ImGuiKey_GamepadL1, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        MAP_BUTTON(ImGuiKey_GamepadR1, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        MAP_ANALOG(ImGuiKey_GamepadL2, SDL_CONTROLLER_AXIS_TRIGGERLEFT, 0.0f, 32767);
        MAP_ANALOG(ImGuiKey_GamepadR2, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 0.0f, 32767);
        MAP_BUTTON(ImGuiKey_GamepadL3, SDL_CONTROLLER_BUTTON_LEFTSTICK);
        MAP_BUTTON(ImGuiKey_GamepadR3, SDL_CONTROLLER_BUTTON_RIGHTSTICK);
        MAP_ANALOG(ImGuiKey_GamepadLStickLeft, SDL_CONTROLLER_AXIS_LEFTX, -thumb_dead_zone, -32768);
        MAP_ANALOG(ImGuiKey_GamepadLStickRight, SDL_CONTROLLER_AXIS_LEFTX, +thumb_dead_zone, +32767);
        MAP_ANALOG(ImGuiKey_GamepadLStickUp, SDL_CONTROLLER_AXIS_LEFTY, -thumb_dead_zone, -32768);
        MAP_ANALOG(ImGuiKey_GamepadLStickDown, SDL_CONTROLLER_AXIS_LEFTY, +thumb_dead_zone, +32767);
        MAP_ANALOG(ImGuiKey_GamepadRStickLeft, SDL_CONTROLLER_AXIS_RIGHTX, -thumb_dead_zone, -32768);
        MAP_ANALOG(ImGuiKey_GamepadRStickRight, SDL_CONTROLLER_AXIS_RIGHTX, +thumb_dead_zone, +32767);
        MAP_ANALOG(ImGuiKey_GamepadRStickUp, SDL_CONTROLLER_AXIS_RIGHTY, -thumb_dead_zone, -32768);
        MAP_ANALOG(ImGuiKey_GamepadRStickDown, SDL_CONTROLLER_AXIS_RIGHTY, +thumb_dead_zone, +32767);
#undef MAP_BUTTON
#undef MAP_ANALOG
#endif
    }

    const char* GUISystem::get_clipboard_text(void* user_data)
    {
        GUISystem* this_gui = static_cast<GUISystem*>(user_data);
        return this_gui->m_platform_data.clipboard_text.c_str();
    }

    void GUISystem::set_clipboard_text(void* user_data, const char* text)
    {
        // FIXME: also find some way (e.g event system?) to propagate to client code
        GUISystem* this_gui = static_cast<GUISystem*>(user_data);
        this_gui->m_platform_data.clipboard_text = text;
    }
}
#endif