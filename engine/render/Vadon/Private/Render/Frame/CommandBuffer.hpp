#ifndef VADON_PRIVATE_RENDER_FRAME_COMMANDBUFFER_HPP
#define VADON_PRIVATE_RENDER_FRAME_COMMANDBUFFER_HPP
#include <Vadon/Render/Frame/CommandBuffer.hpp>
#include <Vadon/Render/Frame/Compute.hpp>
#include <Vadon/Render/Frame/Draw.hpp>

#include <Vadon/Render/RHI/Device/Barrier.hpp>
#include <Vadon/Render/RHI/Resource/Shader.hpp>

#include <Vadon/Utilities/Debugging/Assert.hpp>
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
	using CopyPassCommand = Vadon::Render::CopyPassCommand;

	using CommandDataHandle = Vadon::Render::CommandDataHandle;

	class CommandBuffer : public Vadon::Render::CommandBuffer
	{
	public:
		enum class CommandBufferState
		{
			IDLE,
			RENDER_PASS,
			COPY_PASS
		};

		enum class CommandType : uint8_t
		{
			DRAW,
			COMPUTE,
			RENDER_PASS_BEGIN,
			RENDER_PASS_END,
			SET_ROOT_BUFFER,
			COPY_PASS_BEGIN,
			COPY_PASS_END,
			STREAMER_COPY_DATA,
			STREAMER_END_FRAME,
			CLEAR_TARGETS,
			SCISSOR,
			VIEWPORT
		};

		enum class ResourceState : uint8_t
		{
			READ_ONLY,
			READ_WRITE,
			TARGET,
			COPY_SOURCE,
			COPY_DESTINATION
		};

		CommandBuffer(Vadon::Core::EngineCoreInterface& engine_core);

		CommandDataHandle allocate_data(const void* data, size_t size) override;

		void compute_dispatch(const ComputeCommand& command) override 
		{ 
			VADON_ASSERT(m_state == CommandBufferState::RENDER_PASS, "Invalid state!");
			allocate_command(command, CommandType::COMPUTE); 
		}

		void draw_command(const DrawCommand& command) override 
		{
			VADON_ASSERT(m_state == CommandBufferState::RENDER_PASS, "Invalid state!");
			allocate_command(command, CommandType::DRAW); 
		}

		void begin_render_pass(const RenderPassCommand& pass) override;
		void end_render_pass() override
		{ 
			VADON_ASSERT(m_state == CommandBufferState::RENDER_PASS, "Invalid state!");
			internal_allocate_command(nullptr, 0, CommandType::RENDER_PASS_END);
			m_state = CommandBufferState::IDLE;
		}

		void set_root_buffer(const Vadon::Render::RHI::SetRootBufferDescription& description) override
		{
			VADON_ASSERT(m_state == CommandBufferState::RENDER_PASS, "Invalid state!");
			allocate_command(description, CommandType::SET_ROOT_BUFFER);
		}

		void begin_copy_pass(const CopyPassCommand& pass) override;
		void end_copy_pass()
		{
			VADON_ASSERT(m_state == CommandBufferState::COPY_PASS, "Invalid state!");
			internal_allocate_command(nullptr, 0, CommandType::COPY_PASS_END);
			m_state = CommandBufferState::IDLE;
		}

		void copy_streamed_data(Vadon::Render::RHI::StreamerHandle streamer_handle, Vadon::Render::RHI::StreamerCopyBatch copy_batch) override;
		void end_streamer_frame(Vadon::Render::RHI::StreamerHandle streamer_handle) override { internal_allocate_command(&streamer_handle, sizeof(Vadon::Render::RHI::StreamerHandle), CommandType::STREAMER_END_FRAME); }

		void clear_targets(std::span<const Vadon::Render::RHI::ClearTargetDescription> descriptions, std::span<const Vadon::Math::RectangleInt> rectangles) override;

		void set_scissors(std::span<const Vadon::Render::ScissorRectangle> scissors) override { internal_allocate_command(scissors.data(), scissors.size_bytes(), CommandType::SCISSOR); }

		void set_viewports(std::span<const Vadon::Render::Viewport> viewports) override { internal_allocate_command(viewports.data(), viewports.size_bytes(), CommandType::VIEWPORT); }

		void dispatch(Vadon::Render::RHI::CommandList& rhi_command_list) override;
		void clear() override;
	private:
		template<typename T>
		void allocate_command(const T& object, CommandType type)
		{
			internal_allocate_command(&object, sizeof(T), type);
		}

		void internal_allocate_command(const void* data, size_t size, CommandType type);

		void update_buffer_states(const Vadon::Render::CommandDataHandle& buffers, ResourceState state, std::vector<Vadon::Render::RHI::BufferBarrier>& barriers);
		void update_texture_states(const Vadon::Render::CommandDataHandle& textures, ResourceState state, std::vector<Vadon::Render::RHI::TextureBarrier>& barriers);

		Vadon::Render::RHI::BufferBarrier update_buffer_state(Vadon::Render::RHI::BufferHandle buffer_handle, ResourceState state);
		Vadon::Render::RHI::TextureBarrier update_texture_state(Vadon::Render::RHI::TextureHandle texture_handle, ResourceState state);

		Vadon::Core::EngineCoreInterface& m_engine_core;

		CommandBufferState m_state;

		std::vector<char> m_commands;
		std::vector<char> m_data;

		struct GraphicsState
		{
			CommandDataHandle root_constants;
			Vadon::Render::RHI::GraphicsShaderHandle shader;
			Vadon::Render::DrawIndexBuffer index_buffer;
		};

		GraphicsState m_last_graphics_state;

		std::unordered_map<uint64_t, Vadon::Render::RHI::AccessStage> m_buffer_states;
		std::unordered_map<uint64_t, Vadon::Render::RHI::AccessLayoutStage> m_texture_states;
	};
}
#endif