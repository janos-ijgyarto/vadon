#ifndef VADON_RENDER_CANVAS_COMMANDBUFFER_HPP
#define VADON_RENDER_CANVAS_COMMANDBUFFER_HPP
#include <Vadon/Render.hpp>
#include <Vadon/Render/Canvas/Batch.hpp>
#include <Vadon/Render/Canvas/Primitive.hpp>
namespace Vadon::Render::Canvas
{
	class CommandBuffer
	{
	public:
		enum class CommandType : uint8_t
		{
			TRIANGLE,
			RECTANGLE,
			CIRCLE,
			SPRITE,
			BATCH
		};

		using DataVector = std::vector<char>;

		// FIXME: allow list versions to make this more efficient?
		VADONRENDER_API void draw_triangle(const Triangle& triangle) { allocate_command(CommandType::TRIANGLE, triangle); }
		VADONRENDER_API void draw_rectangle(const Rectangle& rectangle) { allocate_command(CommandType::RECTANGLE, rectangle); }
		VADONRENDER_API void draw_circle(const Circle& circle) { allocate_command(CommandType::CIRCLE, circle); }
		VADONRENDER_API void draw_sprite(const Sprite& sprite) { allocate_command(CommandType::SPRITE, sprite); }

		VADONRENDER_API void add_batch_draw(const BatchDrawCommand& batch_command) { allocate_command(CommandType::BATCH, batch_command); }

		DataVector& get_data() { return m_data; }
		const DataVector& get_data() const { return m_data; }

		size_t get_size() const { return m_data.size(); }
		void clear() { m_data.clear(); }
	protected:
		template<typename T>
		T* allocate_command(CommandType type, const T& data)
		{
			size_t prev_size = m_data.size();

			m_data.push_back(static_cast<char>(type));

			const char* data_ptr = reinterpret_cast<const char*>(&data);
			m_data.insert(m_data.end(), data_ptr, data_ptr + sizeof(T));

			return reinterpret_cast<T*>(m_data.data() + prev_size + sizeof(CommandType));
		}

		DataVector m_data;
	};
}
#endif