#ifndef VADONEDITOR_UI_RENDER_RENDERWINDOW_HPP
#define VADONEDITOR_UI_RENDER_RENDERWINDOW_HPP
#include <QWindow>
namespace VadonEditor::Core
{
	class Application;
}
namespace VadonEditor::UI
{
	struct RenderClientInfo
	{
		Core::Application* application = nullptr;
		int client_id = -1;

		bool is_valid() const { return application != nullptr; }
	};

	// NOTE: QWidget can also provide a winId, but that comes with a lot of caveats
	// Instead, we create a QWindow, which behaves better with focus, cursors, etc.
	// and can even be hinted that it will be used for rendering
	class RenderWindow : public QWindow
	{
		Q_OBJECT
	public:
		RenderWindow(QWindow* parent = nullptr);
		~RenderWindow();

		bool is_valid() const { return (m_client_info.is_valid() == true) && (m_shutdown == false); }
		void shutdown_requested() { m_shutdown = true; }

		void register_client(const RenderClientInfo& client_info) { m_client_info = client_info; }
	protected:
		void showEvent(QShowEvent* showEvent) override;

		void resizeEvent(QResizeEvent* resizeEvent) override;

		void keyPressEvent(QKeyEvent* event) override;
		void keyReleaseEvent(QKeyEvent* event) override;

		void mousePressEvent(QMouseEvent* event) override;
		void mouseReleaseEvent(QMouseEvent* event) override;
		void mouseDoubleClickEvent(QMouseEvent* event) override;
		void mouseMoveEvent(QMouseEvent* event) override;

		void wheelEvent(QWheelEvent* event) override;

		void focusInEvent(QFocusEvent* event) override;
		void focusOutEvent(QFocusEvent* event) override;

		RenderClientInfo m_client_info;
		QPoint m_last_mouse_pos;
		bool m_mouse_focus_regained = false;
		bool m_shutdown;
	};
}
#endif