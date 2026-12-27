#ifndef VADON_UTILITIES_SERIALIZATION_SERIALIZER_HPP
#define VADON_UTILITIES_SERIALIZATION_SERIALIZER_HPP
#include <Vadon/Common.hpp>
#include <Vadon/Math/Color.hpp>
#include <Vadon/Math/Vector.hpp>
#include <vector>
#include <memory>
#include <string>
#include <span>
namespace Vadon::Foundation
{
	struct UUID;
}
namespace Vadon::Utilities
{
	class Serializer
	{
	public:
		enum class Type : uint8_t
		{
			BINARY,
			JSON
		};

		enum class Mode : uint8_t
		{
			READ,
			WRITE
		};

		enum class Result : uint8_t
		{
			NOT_IMPLEMENTED,
			INVALID_KEY,
			INVALID_CONTAINER,
			INVALID_DATA,
			SUCCESSFUL
		};

		using Instance = std::unique_ptr<Serializer>;
		using KeyVector = std::vector<std::string>;

		// FIXME: this only works if the data already comes in this format,
		// which forces readers to do extra copies. Revise API so input implies
		// a reader, null implies a writer, and serializer contains its own buffer for writing
		VADONCOMMON_API static Instance create_serializer(std::vector<std::byte>& buffer, Type type, Mode mode);

		virtual ~Serializer();

		virtual Type get_type() const = 0;
		bool is_reading() const { return m_mode == Mode::READ; }

		virtual bool initialize() = 0;
		virtual bool finalize() = 0;

		// TODO: have some way to get the type of the data stored in the serializer?
		// Or do we expect client code to know what to deserialize?

		// Object members
		template<typename T>
		Result serialize(std::string_view key, T& value)
		{
			const Result key_result = set_value_reference(key);
			if(key_result == Result::SUCCESSFUL)
			{
				return internal_serialize_value<T>(value);
			}

			return key_result;
		}

		// Object members (using UUID)
		template<typename T>
		Result serialize(const ::Vadon::Foundation::UUID& key, T& value)
		{
			const Result key_result = set_value_reference(key);
			if (key_result == Result::SUCCESSFUL)
			{
				return internal_serialize_value<T>(value);
			}

			return key_result;
		}

		// Array elements
		template<typename T>
		Result serialize(size_t index, T& value)
		{
			const Result index_result = set_value_reference(index);
			if (index_result == Result::SUCCESSFUL)
			{
				return internal_serialize_value<T>(value);
			}

			return index_result;
		}

		VADONCOMMON_API Result open_array(std::string_view key);
		VADONCOMMON_API Result open_array(const ::Vadon::Foundation::UUID& key);
		VADONCOMMON_API Result open_array(size_t index);

		virtual bool is_array() const = 0;

		virtual size_t get_array_size() const = 0;
		virtual Result close_array() = 0;

		virtual bool has_key(std::string_view key) const = 0;
		virtual bool has_key(const ::Vadon::Foundation::UUID& key) const = 0;

		// FIXME: provide iterator instead of having to copy the keys!
		virtual KeyVector get_keys() const = 0;

		// TODO: implement an iterator for object elements
		VADONCOMMON_API Result open_object(std::string_view key);
		VADONCOMMON_API Result open_object(const ::Vadon::Foundation::UUID& key);
		VADONCOMMON_API Result open_object(size_t index);

		virtual bool is_object() const = 0;

		virtual Result close_object() = 0;
	protected:
		Serializer(std::vector<std::byte>& buffer, Mode mode);

		virtual Result set_value_reference(std::string_view key) = 0;
		virtual Result set_value_reference(const ::Vadon::Foundation::UUID& uuid_key) = 0;
		virtual Result set_value_reference(size_t index) = 0;

		virtual Result internal_open_object() = 0;
		virtual Result internal_open_array() = 0;

		template<typename T>
		Result internal_serialize_value(T& value)
		{
			static_assert(false, "Serialization not implemented for type!");
			return Result::NOT_IMPLEMENTED;
		}

		template<typename T>
		Result serialize_array_values(std::span<T, std::dynamic_extent> values)
		{
			internal_open_array();
			for (size_t value_index = 0; value_index < values.size(); ++value_index)
			{
				// Boilerplate to deal with T being pointers or contiguous memory
				T* value_ptr = nullptr;
				if constexpr (std::is_pointer_v<T>)
				{
					value_ptr = values[value_index];
				}
				else
				{
					value_ptr = &values[value_index];
				}
				const Result current_result = serialize<T>(value_index, *value_ptr);
				if (current_result != Result::SUCCESSFUL)
				{
					return current_result;
				}
			}
			close_array();

			return Result::SUCCESSFUL;
		}

		template<> Result internal_serialize_value(int& value) { return serialize_int(value); }
		template<> Result internal_serialize_value(uint32_t& value) { return serialize_uint(value); }
		template<> Result internal_serialize_value(float& value) { return serialize_float(value); }
		template<> Result internal_serialize_value(bool& value) { return serialize_bool(value); }
		template<> Result internal_serialize_value(std::string& value) { return serialize_string(value); }
		template<> Result internal_serialize_value(::Vadon::Foundation::UUID& value) { return serialize_uuid(value); }

		// TODO: can make a template wrapper for all vectors with size param (just point to first value)
		template<> Result internal_serialize_value(Vadon::Math::Vector2& value) { return serialize_array_values(std::span(&value.x, 2)); }
		template<> Result internal_serialize_value(Vadon::Math::Vector2i& value) { return serialize_array_values(std::span(&value.x, 2)); }

		template<> Result internal_serialize_value(Vadon::Math::Vector3& value) { return serialize_array_values(std::span(&value.x, 3)); }
		template<> Result internal_serialize_value(Vadon::Math::Vector3i& value) { return serialize_array_values(std::span(&value.x, 3)); }

		template<> Result internal_serialize_value(Vadon::Math::Vector4& value) { return serialize_array_values(std::span(&value.x, 4)); }

		template<> Result internal_serialize_value(Vadon::Math::ColorRGBA& value) { return serialize_color(value); }

		virtual Result serialize_int(int& value) = 0;
		virtual Result serialize_uint(uint32_t& value) = 0;
		virtual Result serialize_float(float& value) = 0;
		virtual Result serialize_bool(bool& value) = 0;
		virtual Result serialize_string(std::string& value) = 0;
		virtual Result serialize_color(Vadon::Math::ColorRGBA& color) = 0;
		virtual Result serialize_uuid(::Vadon::Foundation::UUID& value) = 0;

		std::vector<std::byte>& m_buffer;
		Mode m_mode;
		bool m_finalized = false;
	};
}
#endif