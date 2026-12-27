#include <VadonApp/Core/Application.hpp>

#include <VadonApp/Private/Core/Application.hpp>

#include <Vadon/Core/Core.hpp>
#include <Vadon/Core/Environment.hpp>

namespace
{
    std::string_view get_command_line_arg_key(std::string_view arg_with_prefix)
    {
        std::string_view key_string = arg_with_prefix.substr(2);
        if (key_string.empty() == false)
        {
            return key_string;
        }

        return std::string_view();
    }
}

namespace VadonApp::Core
{
    void Application::init_application_environment(Vadon::Core::EngineEnvironment& environment)
    {
        // Initialize from both here and for the engine
        Vadon::Core::init_engine_environment(environment);
        Vadon::Core::EngineEnvironment::initialize(environment);
    }

    Application::Instance Application::create_instance(Vadon::Core::EngineCoreInterface& engine_core)
    {
        return std::make_unique<VadonApp::Private::Core::Application>(engine_core);
    }

    bool Application::has_command_line_arg(std::string_view name) const
    {
        auto arg_it = m_command_line_args.find(name.data());
        if (arg_it == m_command_line_args.end())
        {
            return false;
        }

        return true;
    }

    std::string Application::get_command_line_arg(std::string_view name) const
    {
        auto arg_it = m_command_line_args.find(name.data());
        if (arg_it == m_command_line_args.end())
        {
            return std::string();
        }

        return arg_it->second;
    }

    void Application::parse_command_line(int argc, char* argv[])
    {
        m_program_name = argv[0];

		std::string current_key;
		// NOTE: skip the first arg, which is the exe path
		for (int current_arg_index = 1; current_arg_index < argc; ++current_arg_index)
		{
			if (current_key.empty() == true)
			{
				std::string_view next_key = argv[current_arg_index];
				if (next_key.starts_with("--") == false)
				{
                    // TODO: log error?
					continue;
				}

                current_key = get_command_line_arg_key(next_key);
			}
			else
			{
				std::string_view current_value = argv[current_arg_index];
                if (current_value.starts_with("--") == true)
                {
                    // Assume we reached another key
                    // Insert previous key and process next key in next iteration
                    m_command_line_args[current_key] = std::string();

                    current_key = get_command_line_arg_key(current_value);
                }
                else
                {
                    m_command_line_args[current_key] = std::string(current_value);

                    current_key.clear();
                }
			}
		}
    }
}