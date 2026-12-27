// NOTE: implementation based on https://simoncoenen.com/blog/programming/graphics/DxcCompiling
#include <iostream>
#include <format>
#include <fstream>
#include <filesystem>
#include <vector>
#include <unordered_set>

#ifdef VADON_D3D_COMPILER
#include <windows.h>
#include <dxcapi.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
#endif

namespace
{
	std::wstring to_wstring(const char* str)
	{
		std::unique_ptr<wchar_t[]> tmp = nullptr;
		size_t required_size = 0;
		errno_t err = mbstowcs_s(&required_size, nullptr, 0, str, 0);
		if (err != 0)
		{
			std::cerr << "Failed to convert string!" << std::endl;
			return std::wstring();
		}

		tmp.reset(new wchar_t[required_size]);

		size_t converted_count = 0;
		err = mbstowcs_s(&converted_count, tmp.get(), required_size, str, required_size - 1);
		if (err != 0)
		{
			std::cerr << "Failed to convert string!" << std::endl;
			return std::wstring();
		}

		return std::wstring(tmp.get());
	}

	enum class ExportType
	{
		SHADER_FILE,
		CPP_CODE,
		DEFAULT = SHADER_FILE
	};

	enum class ShaderTarget
	{
		VERTEX,
		PIXEL,
		INVALID
	};

	ShaderTarget parse_shader_target(const char* target_str)
	{
		std::string_view target_str_view(target_str);
		if (target_str_view == "VERTEX")
		{
			return ShaderTarget::VERTEX;
		}
		else if (target_str_view == "PIXEL")
		{
			return ShaderTarget::PIXEL;
		}

		return ShaderTarget::INVALID;
	}

	enum class ErrorCode : int
	{
		SUCCESS,
		INVALID_ARGS,
		INVALID_PATH,
		FILE_ERROR,
		FAILED_COMPILATION,
		FAILED_OUTPUT
	};

	struct Configuration
	{
		std::filesystem::path root_path;
		std::filesystem::path input_path;
		std::filesystem::path output_path;
		
		ShaderTarget target = ShaderTarget::INVALID;
		std::wstring entrypoint;
		std::vector<std::wstring> defines;
		bool is_debug = false;

		ExportType export_type = ExportType::DEFAULT;
		std::string namespace_title;
		// TODO: anything else?

		ErrorCode parse_arguments(int argc, char* argv[])
		{
			std::string current_key;
			// NOTE: skip the first arg, which is the exe path
			for (int current_arg_index = 1; current_arg_index < argc; ++current_arg_index)
			{
				if (current_key.empty())
				{
					current_key = argv[current_arg_index];
					if (current_key.starts_with("--") == false)
					{
						std::cerr << "Invalid argument \"" << current_key << "\"" << std::endl;
						return ErrorCode::INVALID_ARGS;
					}

					if (current_key == "--debug")
					{
						is_debug = true;
						current_key.clear();
					}
				}
				else
				{
					const char* current_arg = argv[current_arg_index];
					if (current_key == "--root-path")
					{
						root_path = current_arg;
					}
					else if(current_key == "--input-path")
					{
						input_path = current_arg;
					}
					else if (current_key == "--output-path")
					{
						output_path = current_arg;
					}
					else if (current_key == "--target")
					{
						target = parse_shader_target(current_arg);
					}
					else if (current_key == "--entrypoint")
					{
						entrypoint = to_wstring(current_arg);
					}
					else if (current_key == "--export-type")
					{
						std::string_view output_setting_str = current_arg;
						if (output_setting_str == "shader")
						{
							export_type = ExportType::SHADER_FILE;
						}
						else if (output_setting_str == "cpp")
						{
							export_type = ExportType::CPP_CODE;
						}
					}
					else if (current_key == "--namespace")
					{
						namespace_title = current_arg;
					}

					// TODO: defines

					current_key.clear();
				}
			}

			if (validate_paths() == false)
			{
				return ErrorCode::INVALID_PATH;
			}

			if (target == ShaderTarget::INVALID)
			{
				std::cerr << "Invalid argument \"" << current_key << "\"" << std::endl;
				return ErrorCode::INVALID_ARGS;
			}

			if (entrypoint.empty() == true)
			{
				return ErrorCode::INVALID_ARGS;
			}

			if (namespace_title.empty() == true)
			{
				// TODO: default namespace?
				return ErrorCode::INVALID_ARGS;
			}

			return ErrorCode::SUCCESS;
		}

		bool validate_paths() const
		{
			if ((root_path.is_absolute() == false)
				|| (input_path.is_absolute() == false)
				|| (output_path.is_absolute() == false))
			{
				std::cerr << "Paths must be absolute!" << std::endl;
				return false;
			}

			// TODO: also check that root and input are set correctly w.r.t each other, they don't try to overwrite each other, etc.

			if (std::filesystem::is_directory(root_path) == false)
			{
				std::cerr << "Invalid root path!" << std::endl;
				return false;
			}

			if (std::filesystem::is_regular_file(input_path) == false)
			{
				std::cerr << "Invalid input file!" << std::endl;
				return false;
			}

			// TODO: more extensive validation of output path?
			if (output_path.empty() == true)
			{
				std::cerr << "Invalid output path!" << std::endl;
				return false;
			}

			return true;
		}
	};

	struct CompiledShader
	{
		std::string api;
		std::string extension;
		std::vector<char> data;
		std::vector<char> pdb;
	};

	struct ShaderBundle
	{
		std::vector<CompiledShader> shaders;
		std::unordered_set<std::filesystem::path> dependencies;
	};

	struct ShaderDefine
	{
		std::string name;
		std::string value;
	};

	ErrorCode read_file_to_buffer(const std::filesystem::path& path, size_t file_size, char* buffer)
	{
		std::ifstream input_file(path, std::ios::binary);
		if (input_file.is_open() == false)
		{
			return ErrorCode::FILE_ERROR;
		}

		input_file.read(buffer, file_size);
		input_file.close();

		return ErrorCode::SUCCESS;
	}

#ifdef VADON_D3D_COMPILER
	class DXCIncludeImpl : public IDxcIncludeHandler
	{
	public:
		DXCIncludeImpl(const Configuration& config, const ComPtr<IDxcUtils>& utils)
			: m_config(config)
			, m_dxc_utils(utils)
		{

		}

		HRESULT STDMETHODCALLTYPE LoadSource(_In_ LPCWSTR pFilename, _COM_Outptr_result_maybenull_ IDxcBlob** ppIncludeSource) override
		{
			ComPtr<IDxcBlobEncoding> encoding_blob;

			std::filesystem::path file_path = std::filesystem::weakly_canonical(m_config.root_path / pFilename);

			if (m_included_files.find(file_path) != m_included_files.end())
			{
				// Return empty string blob if this file has been included before
				static const char nullStr[] = " ";
				m_dxc_utils->CreateBlobFromPinned(nullStr, ARRAYSIZE(nullStr), DXC_CP_ACP, encoding_blob.GetAddressOf());
				*ppIncludeSource = encoding_blob.Detach();
				return S_OK;
			}

			HRESULT hr = m_dxc_utils->LoadFile(file_path.wstring().c_str(), nullptr, encoding_blob.GetAddressOf());
			if (SUCCEEDED(hr))
			{
				m_included_files.insert(file_path);
				*ppIncludeSource = encoding_blob.Detach();
			}
			return hr;
		}

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID /*riid*/, _COM_Outptr_ void __RPC_FAR* __RPC_FAR* /*ppvObject*/) override { return E_NOINTERFACE; }
		ULONG STDMETHODCALLTYPE AddRef(void) override { return 0; }
		ULONG STDMETHODCALLTYPE Release(void) override { return 0; }

		const std::unordered_set<std::filesystem::path>& get_includes() const { return m_included_files; }
	private:
		const Configuration& m_config;
		ComPtr<IDxcUtils> m_dxc_utils;
		std::unordered_set<std::filesystem::path> m_included_files;
	};

	constexpr const wchar_t* get_d3d_shader_target_string(ShaderTarget target)
	{
		switch (target)
		{
		case ShaderTarget::VERTEX:
			return L"vs_6_6";
		case ShaderTarget::PIXEL:
			return L"ps_6_6";
		default:
			return L"INVALID";
		}
	}
#endif

	bool compile_shader_dxc(const Configuration& config, const std::vector<char>& input_data, ShaderBundle& shader_bundle)
	{
#ifdef VADON_D3D_COMPILER
		Microsoft::WRL::ComPtr<IDxcUtils> dxc_utils;
		DxcCreateInstance(CLSID_DxcUtils, IID_PPV_ARGS(&dxc_utils));

		Microsoft::WRL::ComPtr<IDxcCompiler3> dxc_compiler;
		DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&dxc_compiler));

		std::vector<const WCHAR*> arguments;
		// -E for the entry point (eg. 'main')
		arguments.push_back(L"-E");
		arguments.push_back(config.entrypoint.c_str());

		// -T for the target profile (eg. 'ps_6_6')
		arguments.push_back(L"-T");
		arguments.push_back(get_d3d_shader_target_string(config.target));

		if (config.is_debug == false)
		{
			// Strip reflection data and pdbs (see later)
			arguments.push_back(L"-Qstrip_debug");
			arguments.push_back(L"-Qstrip_reflect");
		}
		else
		{
			arguments.push_back(DXC_ARG_DEBUG); //-Zi
			// FIXME: only embed for shaders embedded in CPP sources!
			arguments.push_back(L"-Qembed_debug");
			arguments.push_back(L"-Od"); // -Od
		}

		arguments.push_back(DXC_ARG_WARNINGS_ARE_ERRORS); //-WX

		for (const std::wstring& define : config.defines)
		{
			arguments.push_back(L"-D");
			arguments.push_back(define.c_str());
		}

		DxcBuffer source_buffer;
		source_buffer.Ptr = input_data.data();
		source_buffer.Size = input_data.size();
		source_buffer.Encoding = 0;

		DXCIncludeImpl include_handler(config, dxc_utils);

		ComPtr<IDxcResult> compile_result;
		HRESULT hr = dxc_compiler->Compile(&source_buffer, arguments.data(), (uint32_t)arguments.size(), &include_handler, IID_PPV_ARGS(compile_result.GetAddressOf()));		

		// Error Handling. Note that this will also include warnings unless disabled.
		ComPtr<IDxcBlobUtf8> errors;
		HRESULT errors_hr = compile_result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(errors.GetAddressOf()), nullptr);

		if (FAILED(hr))
		{
			std::cerr << "Failure while running DXC!" << std::endl;
			if (SUCCEEDED(errors_hr) && errors && errors->GetStringLength() > 0)
			{
				std::cerr << (char*)errors->GetBufferPointer() << std::endl;
			}
			return false;
		}
		else
		{
			if (SUCCEEDED(errors_hr) && errors && errors->GetStringLength() > 0)
			{
				std::cout << "Warnings while running DXC!" << std::endl;
				std::cout << (char*)errors->GetBufferPointer() << std::endl;
			}
		}

		CompiledShader compiled_shader;
		compiled_shader.api = "D3D12";
		compiled_shader.extension = ".cso";
		
		{
			ComPtr<IDxcBlob> shader_blob = nullptr;
			ComPtr<IDxcBlobUtf16> shader_name = nullptr;

			compile_result->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&shader_blob), &shader_name);
			if (shader_blob != nullptr)
			{
				compiled_shader.data.resize(shader_blob->GetBufferSize());
				memcpy(compiled_shader.data.data(), shader_blob->GetBufferPointer(), shader_blob->GetBufferSize());

				shader_bundle.shaders.push_back(compiled_shader);
			}
			else
			{
				std::cerr << "Failed to get shader binary data!";
				return false;
			}
		}

		// Add dependencies
		// TODO: use this in build system to catch when dependencies change and recompile shaders!
		shader_bundle.dependencies = include_handler.get_includes();

		if (config.is_debug == true)
		{
			// TODO: PDBs! (when not embedded in CPP source)
		}
#endif
		return true;
	}

	bool compile_all(const Configuration& config, const std::vector<char>& input_data, ShaderBundle& shader_bundle)
	{
#ifdef VADON_D3D_COMPILER
		if (compile_shader_dxc(config, input_data, shader_bundle) == false)
		{
			return false;
		}
#endif
		return true;
	}

	ErrorCode export_shader_files(const Configuration& /*config*/, const ShaderBundle& /*shader_bundle*/)
	{
		// FIXME: revise implementation
		// Args decide whether this is "bundled" (i.e all in one file with a "header" for offsets)
		// or put into separate files using suffixes
#if 0
		const std::filesystem::path shader_name = config.input_path.stem();
		for (const CompiledShader& current_shader : shader_bundle.shaders)
		{
			std::filesystem::path current_output_path = std::filesystem::path(config.output_path).concat(current_shader.api);
			current_output_path.replace_extension(current_shader.extension);

			std::ofstream output_file(current_output_path);
			if (output_file.is_open() == false)
			{
				return ErrorCode::FILE_ERROR;
			}

			output_file.write(current_shader.data.data(), current_shader.data.size());
			output_file.close();
		}
#endif
		return ErrorCode::FAILED_OUTPUT;
	}

	ErrorCode export_cpp_code(const Configuration& config, const ShaderBundle& shader_bundle)
	{
		constexpr const char* file_template_string = 
R"(namespace {} {{
	static constexpr size_t c_shader_count = {}; 
	static constexpr const char* c_shader_apis[] = {};
	static constexpr size_t c_shader_data_sizes[] = {};
	static constexpr char c_shader_data[] = {};
}})";

		std::string shader_apis;
		std::string shader_data_sizes;
		std::string shader_data;

		constexpr auto array_entry_prefix = +[](std::string& string)
			{
				if (string.empty() == true)
				{
					string += "{ ";
				}
				else
				{
					string += ", ";
				}
			};

		constexpr size_t c_temp_buffer_size = 1024;
		char temp_buffer[c_temp_buffer_size]{};

		for (const CompiledShader& current_shader : shader_bundle.shaders)
		{
			array_entry_prefix(shader_apis);
			shader_apis += std::format("\"{}\"", current_shader.api);

			array_entry_prefix(shader_data_sizes);
			{
				std::to_chars_result result = std::to_chars(temp_buffer, temp_buffer + c_temp_buffer_size, current_shader.data.size());

				if (result.ec != std::errc())
				{
					std::cerr << std::make_error_code(result.ec).message() << '\n';
					return ErrorCode::FAILED_OUTPUT;
				}
				else
				{
					shader_data_sizes += std::string_view(temp_buffer, result.ptr - temp_buffer);
				}
			}

			constexpr size_t column_wrap_limit = 15;
			size_t column_counter = 0;
			for (char current_byte : current_shader.data)
			{
				if (column_counter >= column_wrap_limit)
				{
					shader_data += ",\n\t";
					column_counter = 0;
				}
				else
				{
					array_entry_prefix(shader_data);
				}

				std::to_chars_result result = std::to_chars(temp_buffer, temp_buffer + c_temp_buffer_size, current_byte);

				if (result.ec != std::errc())
				{
					std::cerr << std::make_error_code(result.ec).message() << '\n';
					return ErrorCode::FAILED_OUTPUT;
				}
				else
				{
					shader_data += std::string_view(temp_buffer, result.ptr - temp_buffer);
				}

				++column_counter;
			}
		}

		shader_apis += " }";
		shader_data_sizes += " }";
		shader_data += " }";

		std::filesystem::path output_path = (config.output_path).generic_string();
		output_path.replace_extension("hpp");

		const std::string namespace_title = config.namespace_title.empty() == false ? config.namespace_title : output_path.stem().generic_string();

		std::string output_string = std::format(file_template_string, namespace_title, shader_bundle.shaders.size(), shader_apis, shader_data_sizes, shader_data);
		std::error_code filesystem_error_code;
		std::filesystem::create_directories(output_path.parent_path(), filesystem_error_code);
		if (filesystem_error_code)
		{
			return ErrorCode::FILE_ERROR;
		}

		std::ofstream output_file(output_path);
		if (output_file.is_open() == false)
		{
			return ErrorCode::FILE_ERROR;
		}

		output_file.write(output_string.c_str(), output_string.length());
		output_file.close();

		return ErrorCode::SUCCESS;
	}

	ErrorCode main_internal(int argc, char* argv[])
	{
		Configuration config;
		const ErrorCode parse_result = config.parse_arguments(argc, argv);
		if (parse_result != ErrorCode::SUCCESS)
		{
			return parse_result;
		}

		std::vector<char> input_data;
		{
			const size_t input_size = std::filesystem::file_size(config.input_path);
			input_data.resize(input_size);

			ErrorCode err = read_file_to_buffer(config.input_path, input_size, input_data.data());
			if (err != ErrorCode::SUCCESS)
			{
				return err;
			}
		}

		ShaderBundle shader_bundle;
		if (compile_all(config, input_data, shader_bundle) == false)
		{
			// TODO: error log!
			return ErrorCode::FAILED_COMPILATION;
		}

		ErrorCode result = ErrorCode::SUCCESS;
		switch (config.export_type)
		{
		case ExportType::SHADER_FILE:
			result = export_shader_files(config, shader_bundle);
			break;
		case ExportType::CPP_CODE:
			result = export_cpp_code(config, shader_bundle);
			break;
		}

		// TODO: log success!
		return result;
	}
}

int main(int argc, char* argv[])
{
	return static_cast<int>(main_internal(argc, argv));
}