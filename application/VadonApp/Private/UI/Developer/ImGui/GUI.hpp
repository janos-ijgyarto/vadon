#ifndef VADONAPP_PRIVATE_UI_DEVELOPER_IMGUI_GUI_HPP
#define VADONAPP_PRIVATE_UI_DEVELOPER_IMGUI_GUI_HPP
#if defined(VADON_DEVELOPER_GUI_IMGUI)
#include <VadonApp/Private/UI/Developer/GUI.hpp>
#include <VadonApp/Private/UI/Developer/ImGui/GUIElements.hpp>

namespace VadonApp::Private::UI::Developer::ImGUI
{
	using GUIStyle = VadonApp::UI::Developer::GUIStyle;

	using GUIStyleVar = VadonApp::UI::Developer::GUIStyleVar;

	using GUIPlatformParameters = VadonApp::UI::Developer::GUIPlatformParameters;
	using GUIPlatformState = VadonApp::UI::Developer::GUIPlatformState;
	using GUIPlatformFeedback = VadonApp::UI::Developer::GUIPlatformFeedback;

	using GUIRenderContext = VadonApp::UI::Developer::GUIRenderContext;

	class GUISystem final : public VadonApp::Private::UI::Developer::GUISystem
	{
	public:
		GUISystem(VadonApp::Core::Application& application);
		~GUISystem();

		bool initialize() override;
		void shutdown() override;

		IOFlags get_io_flags() const override;
		GUIStyle get_style() const override;

		void set_platform_window(VadonApp::Platform::WindowHandle window_handle) override;
		void set_platform_parameters(const GUIPlatformParameters& platform_params) override;
		void set_clipboard_text(std::string_view text) override;
		GUIPlatformFeedback get_platform_feedback() const override { return m_platform_feedback; }

		GUIPlatformState gather_platform_interface_state() override;
		void apply_platform_interface_feedback(const GUIPlatformFeedback& feedback) override;

		void start_frame(const GUIPlatformState& platform_state) override;
		void end_frame() override;

		void render(Vadon::Render::CommandBuffer& command_buffer, const GUIRenderContext& context) override;

		void show_demo_window(bool* open) override;

		void push_id(std::string_view string_id) override;
		void push_id(const void* pointer_id) override;
		void push_id(int32_t int_id) override;
		void pop_id() override;

		ID get_id(std::string_view string_id) override;
		ID get_id(const void* pointer_id) override;

		void begin_disabled(bool disabled) override;
		void end_disabled() override;

		Vadon::Math::Vector2 get_available_content_region() const override;
		Vadon::Math::Vector2 calculate_text_size(std::string_view text, std::string_view text_end = "", bool hide_after_double_hash = false, float wrap_width = -1.0f) const override;

		void push_item_width(float item_width) override;
		void pop_item_width() override;
		void set_next_item_width(float item_width) override;

		void push_style_var(GUIStyleVar index, float value) override;
		void push_style_var(GUIStyleVar index, const Vadon::Math::Vector2& value) override;
		void pop_style_var(int count = 1) override;

		bool begin_window(Window& window) override;
		void end_window() override;

		bool is_window_focused() const override;
		bool is_window_hovered() const override;

		bool begin_child_window(const ChildWindow& window) override;
		void end_child_window() override;

		bool begin_popup(Window& popup) override;
		bool begin_popup_modal(Window& popup) override;
		void end_popup() override;

		void open_popup(std::string_view id) override;
		void close_current_popup() override;

		bool begin_popup_context_item(std::string_view id) override;

		bool begin_main_menu_bar() override;
		void end_main_menu_bar() override;

		bool begin_menu_bar() override;
		void end_menu_bar() override;

		bool begin_menu(std::string_view label, bool enabled) override;
		void end_menu() override;

		bool add_menu_item(const MenuItem& menu_item) override;

		bool push_tree_node(std::string_view label, TreeNodeFlags flags = TreeNodeFlags::NONE) override;
		bool push_tree_node(std::string_view id, std::string_view label, TreeNodeFlags flags = TreeNodeFlags::NONE) override;
		bool push_tree_node(const void* id, std::string_view label, TreeNodeFlags flags = TreeNodeFlags::NONE) override;
		void pop_tree_node() override;
				
		bool draw_input_int(InputInt& input_int) override;
		bool draw_input_int2(InputInt2& input_int) override;
		bool draw_input_float(InputFloat& input_float) override;
		bool draw_input_float2(InputFloat2& input_float) override;
		bool draw_input_float3(InputFloat3& input_float) override;

		bool draw_input_text(InputText& input_text) override;

		bool draw_slider_int(SliderInt& slider) override;
		bool draw_slider_int2(SliderInt2& slider) override;
		bool draw_slider_float(SliderFloat& slider) override;
		bool draw_slider_float2(SliderFloat2& slider) override;

		bool draw_color_edit(ColorEdit& color, bool read_only) override;

		bool draw_selectable(std::string_view label, bool is_selected) override;

		bool draw_button(const Button& button) override;

		bool draw_checkbox(Checkbox& checkbox) override;

		bool draw_list_box(ListBox& list_box, bool* double_clicked = nullptr) override;
		bool draw_combo_box(ComboBox& combo_box) override;

		bool begin_list_box(std::string_view label, const Vadon::Math::Vector2& size) override;
		void end_list_box() override;

		bool begin_table(const Table& table) override;
		void next_table_column() override;
		void end_table() override;

		void add_separator() override;
		void add_text(std::string_view text) override;
		void add_text_unformatted(std::string_view text) override;
		void add_text_wrapped(std::string_view text) override;
		void add_separator_text(std::string_view text) override;

		void draw_clipped_text_list(const TextBuffer& text_buffer) override;

		void set_item_tooltip(std::string_view tooltip_text) override;
		
		void same_line() override;
		void set_scroll_x(float ratio = 0.5f) override;
		void set_scroll_y(float ratio = 0.5f) override;

		bool is_item_hovered() const override;
		bool is_item_active() const override;
		bool is_item_focused() const override;
		bool is_item_clicked(VadonApp::Platform::MouseButton mouse_button = VadonApp::Platform::MouseButton::LEFT) const override;
		bool is_item_toggled_open() const override;
		bool is_item_edited() const override;

		bool is_key_down(VadonApp::Platform::KeyCode key) const override;
		bool is_key_pressed(VadonApp::Platform::KeyCode key, bool repeat = true) const override;
		bool is_key_released(VadonApp::Platform::KeyCode key) const override;

		bool is_mouse_down(VadonApp::Platform::MouseButton button) const override;
		bool is_mouse_clicked(VadonApp::Platform::MouseButton button, bool repeat = false) const override;
		bool is_mouse_released(VadonApp::Platform::MouseButton button) const override;
		bool is_mouse_double_clicked(VadonApp::Platform::MouseButton button) const override;
	private:
		struct PlatformUserData
		{
			VadonApp::Platform::WindowHandle window_handle;

			uint64_t performance_frequency = 0;
			uint64_t current_time = 0;
			int mouse_buttons_down = 0;
			int pending_mouse_leave_frame = 0;
			bool mouse_global_state = false;

			std::string clipboard_text;
		};

		bool init_platform();
		bool init_renderer();

		void update_platform_state(const GUIPlatformState& platform_state);

		void process_platform_events(const GUIPlatformState& platform_state);

		void update_mouse_data(const GUIPlatformState& platform_state);
		void update_mouse_cursor(const GUIPlatformState& platform_state);
		void update_gamepads(const GUIPlatformState& platform_state);

		static const char* get_clipboard_text(void* user_data);
		static void set_clipboard_text(void* user_data, const char* text);

		PlatformUserData m_platform_data;
		GUIPlatformFeedback m_platform_feedback;

		struct Internal;
		std::unique_ptr<Internal> m_internal;
	};
}
#endif
#endif