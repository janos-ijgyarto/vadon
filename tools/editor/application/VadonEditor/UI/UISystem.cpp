#include <VadonEditor/UI/UISystem.hpp>

#include <VadonEditor/Core/Application.hpp>
#include <VadonEditor/Core/Configuration.hpp>

#include <VadonEditor/Core/Project/ProjectManager.hpp>

#include <VadonEditor/Model/ModelSystem.hpp>
#include <VadonEditor/Model/Resource/ResourceSystem.hpp>
#include <VadonEditor/Model/Scene/SceneSystem.hpp>

#include <VadonEditor/Network/NetworkSystem.hpp>
#include <VadonEditor/Network/Message/MessageSerializer.hpp>

#include <VadonEditor/Simulator/Simulator.hpp>

#include <VadonEditor/UI/MainWindow.hpp>
#include <VadonEditor/UI/Project/LauncherDialog.hpp>
#include <VadonEditor/UI/Render/RenderWindow.hpp>

#include <Vadon/Foundation/Editor/Network/Message/Platform.hpp>

#include <QMessageBox>
#include <QStyleFactory>

namespace VadonEditor::UI
{
	void UISystem::received_message(const QByteArray& data)
	{
		::Vadon::Foundation::EditorMessageReader message_reader(data.constData(), data.size());

		switch (message_reader.get_current_category())
		{
		case ::Vadon::Foundation::EditorMessageCategory::PLATFORM:
		{
			const ::Vadon::Foundation::EditorPlatformMessageHeader* platform_message_header = reinterpret_cast<const ::Vadon::Foundation::EditorPlatformMessageHeader*>(message_reader.get_current_message_data());
			switch (platform_message_header->message_type)
			{
			case ::Vadon::Foundation::EditorPlatformMessageType::MANAGER_WINDOW_REQUEST:
			{
				// Send the main viewport as our response
				// TODO: allow clients to create and register other widgets!
				const ::Vadon::Foundation::EditorPlatformManagerWindowRequest* window_request = reinterpret_cast<const ::Vadon::Foundation::EditorPlatformManagerWindowRequest*>(message_reader.get_current_message_data());

				RenderClientInfo client_info;
				client_info.application = &m_application;
				client_info.client_id = window_request->id;

				// FIXME: this is a very hacky solution
				// Long-term we should have a proper system where plugins can manage
				// the windows they requested, and we can clean them up in case of shutdown/crash/etc.
				QVBoxLayout* viewport_layout = m_main_window->get_viewport_layout();

				if (m_viewport_widget != nullptr)
				{
					// Remove previous widget
					viewport_layout->removeWidget(m_viewport_widget);
					m_viewport_widget->deleteLater();
					m_viewport_widget = nullptr;
					m_viewport_window = nullptr;
				}

				RenderWindow* render_window = new RenderWindow();
				render_window->register_client(client_info);

				m_viewport_window = render_window;

				m_viewport_widget = QWidget::createWindowContainer(render_window);
				m_viewport_widget->setFocusPolicy(Qt::FocusPolicy::ClickFocus);

				viewport_layout->addWidget(m_viewport_widget, 1);
				viewport_layout->setStretch(0, 0);

				// Adjust splitter so the viewport is more clearly visible
				{
					QList<int> splitter_sizes = m_main_window->m_ui.viewportSplitter->sizes();
					int total_size = 0;
					for (int current_size : splitter_sizes)
					{
						total_size += current_size;
					}

					QList<int> new_sizes;
					const int new_size = total_size / splitter_sizes.count();
					for (qsizetype index = 0; index < splitter_sizes.count(); ++index)
					{
						new_sizes.push_back(new_size);
					}

					m_main_window->m_ui.viewportSplitter->setSizes(new_sizes);
				}

				::Vadon::Foundation::EditorPlatformManagerWindowRequest window_request_response;
				window_request_response.message_type = ::Vadon::Foundation::EditorPlatformMessageType::MANAGER_WINDOW_REQUEST;
				window_request_response.id = window_request->id;
				window_request_response.handle = m_viewport_window->winId();

				VadonEditor::Network::MessageSerializer message_serializer;
				message_serializer.write_message(::Vadon::Foundation::EditorMessageCategory::PLATFORM, window_request_response);

				m_application.get_network_system().send_message(message_serializer);
			}
			break;
			}
		}
		break;
		}
	}

	UISystem::UISystem(Core::Application& application)
		: m_application(application)
		, m_animation_manager(application)
		, m_resource_manager(application)
		, m_scene_manager(application)
		, m_launcher_dialog(nullptr)
		, m_main_window(nullptr)
		, m_viewport_widget(nullptr)
		, m_viewport_window(nullptr)
		, m_shutting_down(false)
	{

	}

	bool UISystem::initialize()
	{
		const Core::Configuration& configuration = m_application.get_configuration();
		if (configuration.mode != Core::ApplicationMode::EDITOR)
		{
			// Running as simulator, no GUI
			return true;
		}

		QApplication* qt_widgets_app = qobject_cast<QApplication*>(m_application.get_qt_application());

		// Use fusion style (allows us to add dark mode)
		qt_widgets_app->setStyle(QStyleFactory::create("Fusion"));

		QObject::connect(&m_application.get_network_system(), &Network::NetworkSystem::received_message,
			[&](const QByteArray& data)
			{
				received_message(data);
			}
		);

		m_main_window = new MainWindow(m_application);

		QObject::connect(m_main_window, &MainWindow::run_simulator_requested, [this]() { run_simulator(); });
		QObject::connect(m_main_window, &MainWindow::stop_simulator_requested, [this]() { stop_simulator(); });
		QObject::connect(m_main_window, &MainWindow::close_requested, [this]() { close_requested(); });

		if (configuration.startup_project_path.isEmpty() == true)
		{
			// Open launcher dialog first
			m_launcher_dialog = new LauncherDialog(m_application);
			QObject::connect(m_launcher_dialog, &LauncherDialog::accepted,
				[this]()
				{
					launcher_accepted();
				}
			);
			m_launcher_dialog->show();
		}
		else
		{
			// Startup project, go straight to main window
			show_main_window();
		}

		if (m_resource_manager.initialize() == false)
		{
			return false;
		}

		if (m_scene_manager.initialize() == false)
		{
			return false;
		}

		if (m_animation_manager.initialize() == false)
		{
			return false;
		}

		return true;
	}

	void UISystem::shutdown()
	{
		m_resource_manager.shutdown();
		m_scene_manager.shutdown();
		m_animation_manager.shutdown();

		if (m_launcher_dialog != nullptr)
		{
			m_launcher_dialog->deleteLater();
			m_launcher_dialog = nullptr;
		}

		if (m_main_window != nullptr)
		{
			m_main_window->deleteLater();
			m_main_window = nullptr;
		}
	}

	void UISystem::launcher_accepted()
	{
		// TODO: anything else?

		m_launcher_dialog->deleteLater();
		m_launcher_dialog = nullptr;
	}

	void UISystem::show_main_window()
	{
		m_main_window->show();

		if (m_application.get_project_manager().get_project_data_schema().is_valid() == false)
		{
			QMessageBox::warning(m_main_window, "Project Manager", QObject::tr("Project does not have valid data schema!"));
		}

		m_main_window->m_ui.assetBrowser->initialize(m_application);

		// Resize splitter to use equal portions of the window
		// FIXME: nicer way to do this?
		{
			const QList<int> original_sizes = m_main_window->m_ui.assetSplitter->sizes();
			int total_size = 0;
			for (int current_size : original_sizes)
			{
				total_size += current_size;
			}

			QList<int> new_sizes;
			for (qsizetype index = 0; index < original_sizes.count(); ++index)
			{
				new_sizes.push_back(total_size / original_sizes.count());
			}

			m_main_window->m_ui.assetSplitter->setSizes(new_sizes);
		}
	}

	void UISystem::run_simulator()
	{
		Simulator::Simulator& simulator = m_application.get_simulator();
		if (simulator.is_running() == false)
		{
			Model::ModelSystem& model_system = m_application.get_model_system();
			model_system.get_scene_system().generate_temp_scenes();
			model_system.get_resource_system().generate_temp_resources();
		}

		// TODO: gather settings!
		Simulator::SimulatorStartupOptions startup_options;
		startup_options.debug_break_on_init = true;

		startup_options.configuration_name = m_application.get_project_manager().get_editor_project().plugin_settings.selected_configuration;
		if (simulator.run_simulator(startup_options) == false)
		{
			// TODO: error popup?
		}
	}

	void UISystem::stop_simulator()
	{
		m_application.get_simulator().stop_simulator();
	}

	void UISystem::close_requested()
	{
		// Check scenes and animations first
		if (m_scene_manager.request_close() == false)
		{
			return;
		}

		if (m_animation_manager.request_close() == false)
		{
			return;
		}

		if (m_resource_manager.request_close() == false)
		{
			return;
		}

		// Set flag so all UI subsystems know that we are ready to shut down
		m_shutting_down = true;

		// User did not interrupt close, clean up all widgets
		m_resource_manager.force_close();
		m_scene_manager.force_close();

		if (m_viewport_window != nullptr)
		{
			m_viewport_window->shutdown_requested();
		}

		m_main_window->close();
	}

	void UISystem::simulator_initialized()
	{
		m_resource_manager.simulator_initialized();
		m_scene_manager.simulator_initialized();
		m_animation_manager.simulator_initialized();
	}
}