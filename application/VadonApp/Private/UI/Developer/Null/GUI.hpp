#ifndef VADONAPP_PRIVATE_UI_DEVELOPER_NULL_GUI_HPP
#define VADONAPP_PRIVATE_UI_DEVELOPER_NULL_GUI_HPP
#include <VadonApp/Private/UI/Developer/GUI.hpp>
#include <VadonApp/Private/UI/Developer/Null/GUIElements.hpp>
namespace VadonApp::Private::UI::Developer::Null
{
	using GUIStyle = VadonApp::UI::Developer::GUIStyle;

	using GUIStyleVar = VadonApp::UI::Developer::GUIStyleVar;

	class GUISystem final : public VadonApp::Private::UI::Developer::GUISystem
	{
	public:
		GUISystem(VadonApp::Core::Application& application);

		IOFlags get_io_flags() const override { return IOFlags::NONE; }
		GUIStyle get_style() const override { return GUIStyle(); }

		void set_platform_window(VadonApp::Platform::WindowHandle /*window_handle*/) override {}
		void set_platform_parameters(const VadonApp::UI::Developer::GUIPlatformParameters& /*platform_params*/) override {}
		void set_clipboard_text(std::string_view /*text*/) override {}
		VadonApp::UI::Developer::GUIPlatformFeedback get_platform_feedback() const { return VadonApp::UI::Developer::GUIPlatformFeedback{}; }

		VadonApp::UI::Developer::GUIPlatformState gather_platform_interface_state() override { return VadonApp::UI::Developer::GUIPlatformState{}; }
		void apply_platform_interface_feedback(const VadonApp::UI::Developer::GUIPlatformFeedback& /*feedback*/) override {}

		void start_frame(const VadonApp::UI::Developer::GUIPlatformState& platform_state) override;
		void end_frame() override;

		void show_demo_window(bool* open) override;

		void render(Vadon::Render::CommandBuffer& command_buffer, const VadonApp::UI::Developer::GUIRenderContext& context) override;

		bool initialize() override;
		void shutdown() override;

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

		// TODO: implement flags, size, etc.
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
	};
}
#endif