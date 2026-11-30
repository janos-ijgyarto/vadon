#ifndef VADON_PRIVATE_RENDER_FRAME_COMMANDBUFFER_HPP
#define VADON_PRIVATE_RENDER_FRAME_COMMANDBUFFER_HPP
#include <Vadon/Render/Frame/CommandBuffer.hpp>
#include <Vadon/Render/Frame/Compute.hpp>
#include <Vadon/Render/Frame/Draw.hpp>

#include <Vadon/Render/RHI/Device/Barrier.hpp>
#include <Vadon/Render/RHI/Resource/Shader.hpp>
namespace Vadon::Core
{
	class EngineCoreInterface;
}
namespace Vadon::Render::RHI
{
	class CommandList;
}
namespace Vadon::Private::Render
{
	using DrawCommand = Vadon::Render::DrawCommand;
	using ComputeCommand = Vadon::Render::ComputeCommand;

	using RenderPassCommand = Vadon::Render::RenderPassCommand;

	using CommandDataHandle = Vadon::Render::CommandDataHandle;

	class CommandBuffer : public Vadon::Render::CommandBuffer
	{
	public:
		enum class CommandType : uint8_t
		{
			DRAW,
			COMPUTE,
			PASS_BEGIN,
			PASS_END,
			CLEAR_TARGETS,
			SCISSOR,
			VIEWPORT
		};

		enum class ResourceState : uint8_t
		{
			READ_ONLY,
			READ_WRITE,
			TARGET
		};

		CommandBuffer(Vadon::Core::EngineCoreInterface& engine_core, Vadon::Render::RHI::CommandList& command_list);

		CommandDataHandle allocate_data(const void* data, size_t size) override;

		void compute_dispatch(const ComputeCommand& command) override { allocate_command(command, CommandType::COMPUTE); }

		void draw_command(const DrawCommand& command) override { allocate_command(command, CommandType::DRAW); }

		void begin_render_pass(const RenderPassCommand& pass) override;
		void end_render_pass() override { internal_allocate_command(nullptr, 0, CommandType::PASS_END); }

		void clear_targets(std::span<Vadon::Render::RHI::ClearTargetDescription> descriptions, std::span<Vadon::Math::RectangleInt> rectangles) override;

		void set_scissors(std::span<Vadon::Render::ScissorRectangle> scissors) override { internal_allocate_command(scissors.data(), scissors.size_bytes(), CommandType::SCISSOR); }

		void set_viewports(std::span<Vadon::Render::Viewport> viewports) override { internal_allocate_command(viewports.data(), viewports.size_bytes(), CommandType::VIEWPORT); }

		void dispatch() override;
		void clear() override;
	private:
		template<typename T>
		void allocate_command(const T& object, CommandType type)
		{
			internal_allocate_command(&object, sizeof(T), type);
		}

		void internal_allocate_command(const void* data, size_t size, CommandType type);

		Vadon::Render::RHI::BufferBarrier update_buffer_state(Vadon::Render::RHI::BufferHandle buffer_handle, ResourceState state);
		Vadon::Render::RHI::TextureBarrier update_texture_state(Vadon::Render::RHI::TextureHandle texture_handle, ResourceState state);

		Vadon::Core::EngineCoreInterface& m_engine_core;

		Vadon::Render::RHI::CommandList& m_command_list;

		std::vector<char> m_commands;
		std::vector<char> m_data;

		struct GraphicsState
		{
			CommandDataHandle root_constants;
			Vadon::Render::RHI::GraphicsShaderHandle shader;
			Vadon::Render::RHI::BufferHandle index_buffer;
		};

		GraphicsState m_last_graphics_state;

		std::unordered_map<uint64_t, Vadon::Render::RHI::BufferAccessState> m_buffer_states;
		std::unordered_map<uint64_t, Vadon::Render::RHI::TextureAccessState> m_texture_states;
	};
}
#endif