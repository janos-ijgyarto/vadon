#include <Vadon/Private/Render/Frame/CommandBuffer.hpp>

#include <Vadon/Core/CoreInterface.hpp>

#include <Vadon/Render/Frame/Compute.hpp>
#include <Vadon/Render/Frame/Draw.hpp>

#include <Vadon/Render/RHI/RHISystem.hpp>
#include <Vadon/Render/RHI/Device/Device.hpp>
#include <Vadon/Render/RHI/Resource/CommandList.hpp>

#include <Vadon/Utilities/Debugging/Assert.hpp>

namespace
{
	struct RenderPassBeginData
	{
		Vadon::Render::CommandDataHandle input_buffers;
		Vadon::Render::CommandDataHandle input_textures;
		Vadon::Render::CommandDataHandle targets;
	};

	struct CopyPassBeginData
	{
		Vadon::Render::CommandDataHandle source_buffers;
		Vadon::Render::CommandDataHandle source_textures;

		Vadon::Render::CommandDataHandle destination_buffers;
		Vadon::Render::CommandDataHandle destination_textures;
	};

	struct StreamerCopyCommandData
	{
		Vadon::Render::RHI::StreamerHandle streamer;
		Vadon::Render::RHI::StreamerCopyBatch copy_batch;
	};

	struct ClearTargetsData
	{
		Vadon::Render::CommandDataHandle targets;
		Vadon::Render::CommandDataHandle rectangles;
	};
}

namespace Vadon::Private::Render
{
	CommandBuffer::CommandBuffer(Vadon::Core::EngineCoreInterface& engine_core)
		: m_engine_core(engine_core)
		, m_state(CommandBufferState::IDLE)
	{
	}

	CommandDataHandle CommandBuffer::allocate_data(const void* data, size_t size)
	{
		if (size == 0)
		{
			return CommandDataHandle();
		}

		CommandDataHandle data_handle;
		data_handle.offset = static_cast<uint32_t>(m_data.size());
		data_handle.size = static_cast<uint32_t>(size);

		m_data.resize(m_data.size() + size);
		memcpy(m_data.data() + data_handle.offset, data, size);

		return data_handle;
	}

	void CommandBuffer::begin_render_pass(const RenderPassCommand& pass)
	{
		VADON_ASSERT(m_state == CommandBufferState::IDLE, "Invalid state!");
		m_state = CommandBufferState::RENDER_PASS;

		RenderPassBeginData pass_data;
		if (pass.input_buffers.empty() == false)
		{
			pass_data.input_buffers = allocate_data(pass.input_buffers.data(), pass.input_buffers.size_bytes());
		}
		if (pass.input_textures.empty() == false)
		{
			pass_data.input_textures = allocate_data(pass.input_textures.data(), pass.input_textures.size_bytes());
		}
		if (pass.targets.empty() == false)
		{
			pass_data.targets = allocate_data(pass.targets.data(), pass.targets.size_bytes());
		}

		allocate_command(pass_data, CommandType::RENDER_PASS_BEGIN);
	}

	void CommandBuffer::begin_copy_pass(const CopyPassCommand& pass)
	{
		VADON_ASSERT(m_state == CommandBufferState::IDLE, "Invalid state!");
		m_state = CommandBufferState::COPY_PASS;

		CopyPassBeginData pass_data;
		if (pass.source_buffers.empty() == false)
		{
			pass_data.source_buffers = allocate_data(pass.source_buffers.data(), pass.source_buffers.size_bytes());
		}
		if (pass.source_textures.empty() == false)
		{
			pass_data.source_textures = allocate_data(pass.source_textures.data(), pass.source_textures.size_bytes());
		}
		if (pass.destination_buffers.empty() == false)
		{
			pass_data.destination_buffers = allocate_data(pass.destination_buffers.data(), pass.destination_buffers.size_bytes());
		}
		if (pass.destination_textures.empty() == false)
		{
			pass_data.destination_textures = allocate_data(pass.destination_textures.data(), pass.destination_textures.size_bytes());
		}

		allocate_command(pass_data, CommandType::COPY_PASS_BEGIN);
	}

	void CommandBuffer::copy_streamed_data(Vadon::Render::RHI::StreamerHandle streamer_handle, Vadon::Render::RHI::StreamerCopyBatch copy_batch)
	{
		VADON_ASSERT(m_state == CommandBufferState::COPY_PASS, "Invalid state!");

		StreamerCopyCommandData command_data = {};
		command_data.streamer = streamer_handle;
		command_data.copy_batch = copy_batch;

		internal_allocate_command(&command_data, sizeof(StreamerCopyCommandData), CommandType::STREAMER_COPY_DATA);
	}

	void CommandBuffer::clear_targets(std::span<const Vadon::Render::RHI::ClearTargetDescription> descriptions, std::span<const Vadon::Math::RectangleInt> rectangles)
	{
		ClearTargetsData clear_targets_data = {};
		if (descriptions.empty() == false)
		{
			clear_targets_data.targets = allocate_data(descriptions.data(), descriptions.size_bytes());
		}
		if (rectangles.empty() == false)
		{
			clear_targets_data.rectangles = allocate_data(rectangles.data(), rectangles.size_bytes());
		}

		allocate_command(clear_targets_data, CommandType::CLEAR_TARGETS);
	}

	void CommandBuffer::dispatch(Vadon::Render::RHI::CommandList& rhi_command_list)
	{
		if (m_commands.empty() == true)
		{
			return;
		}

		Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

		constexpr auto advance_command_ptr = +[](const char*& command_ptr, size_t payload_size, uint32_t entry_count)
			{
				if (entry_count > 0)
				{
					command_ptr += sizeof(CommandType) + sizeof(uint32_t) + (entry_count * payload_size);
				}
				else
				{
					command_ptr += sizeof(CommandType) + payload_size;
				}
			};

		const char* current_command_ptr = m_commands.data();
		while (current_command_ptr < (m_commands.data() + m_commands.size()))
		{
			const CommandType current_command_type = *reinterpret_cast<const CommandType*>(current_command_ptr);
			const char* current_payload_ptr = current_command_ptr + sizeof(CommandType);
			switch (current_command_type)
			{
			case CommandType::DRAW:
			{
				const DrawCommand* draw_command = reinterpret_cast<const DrawCommand*>(current_payload_ptr);

				if (m_last_graphics_state.shader != draw_command->shader)
				{
					rhi_command_list.set_graphics_shader(draw_command->shader);

					m_last_graphics_state.shader = draw_command->shader;
				}

				// TODO: set vertex buffers

				if (m_last_graphics_state.index_buffer != draw_command->index_buffer)
				{
					if (draw_command->index_buffer.buffer.is_valid() == true)
					{
						rhi_command_list.set_index_buffer(draw_command->index_buffer.buffer, draw_command->index_buffer.offset, draw_command->index_buffer.type);
					}
					m_last_graphics_state.index_buffer = draw_command->index_buffer;
				}

				if (m_last_graphics_state.root_constants != draw_command->root_constants)
				{
					if (draw_command->root_constants.is_valid() == true)
					{
						Vadon::Render::RHI::SetRootConstantsDescription root_constants_desc = {};

						root_constants_desc.root_constant_index = 0;
						root_constants_desc.data = m_data.data() + draw_command->root_constants.offset;
						root_constants_desc.size = draw_command->root_constants.size;
						root_constants_desc.offset = 0;

						rhi_command_list.set_root_constants(root_constants_desc);
					}

					m_last_graphics_state.root_constants = draw_command->root_constants;
				}

				if (draw_command->index_count > 0)
				{
					Vadon::Render::RHI::DrawIndexedDescription rhi_draw_indexed = {};
					rhi_draw_indexed.index_count = draw_command->index_count;
					rhi_draw_indexed.instance_count = draw_command->instance_count;
					rhi_draw_indexed.base_index = draw_command->base_index;
					rhi_draw_indexed.base_vertex = draw_command->base_vertex;
					rhi_draw_indexed.base_instance = draw_command->base_instance;

					rhi_command_list.draw_indexed(rhi_draw_indexed);
				}
				else
				{
					Vadon::Render::RHI::DrawDescription rhi_draw = {};
					rhi_draw.vertex_count = draw_command->vertex_count;
					rhi_draw.instance_count = draw_command->instance_count;
					rhi_draw.base_vertex = draw_command->base_vertex;
					rhi_draw.base_instance = draw_command->base_instance;

					rhi_command_list.draw(rhi_draw);
				}
				advance_command_ptr(current_command_ptr, sizeof(DrawCommand), 0);
			}
			break;
			case CommandType::COMPUTE:
			{
				// TODO: dispatch compute!
				advance_command_ptr(current_command_ptr, sizeof(ComputeCommand), 0);
			}
			break;
			case CommandType::RENDER_PASS_BEGIN:
			{
				const RenderPassBeginData* pass_begin_data = reinterpret_cast<const RenderPassBeginData*>(current_payload_ptr);

				std::vector<Vadon::Render::RHI::BufferBarrier> buffer_barriers;
				update_buffer_states(pass_begin_data->input_buffers, ResourceState::READ_ONLY, buffer_barriers);

				std::vector<Vadon::Render::RHI::TextureBarrier> texture_barriers;
				update_texture_states(pass_begin_data->input_textures, ResourceState::READ_ONLY, texture_barriers);
				update_texture_states(pass_begin_data->targets, ResourceState::TARGET, texture_barriers);

				std::vector<Vadon::Render::RHI::RenderPassTarget> pass_targets;
				if (pass_begin_data->targets.is_valid() == true)
				{
					std::span<Vadon::Render::RHI::TextureHandle> target_textures(reinterpret_cast<Vadon::Render::RHI::TextureHandle*>(m_data.data() + pass_begin_data->targets.offset), pass_begin_data->targets.size / sizeof(Vadon::Render::RHI::TextureHandle));

					for (Vadon::Render::RHI::TextureHandle current_texture : target_textures)
					{
						Vadon::Render::RHI::RenderPassTarget pass_target = {};
						pass_target.texture = current_texture;
						// TODO: set clear, etc.?

						pass_targets.push_back(pass_target);
					}
				}

				Vadon::Render::RHI::BarrierDescription rhi_barrier_desc = {};
				rhi_barrier_desc.buffers = buffer_barriers;
				rhi_barrier_desc.textures = texture_barriers;

				rhi_command_list.barrier(rhi_barrier_desc);

				Vadon::Render::RHI::RenderPassDescription pass_description = {};
				pass_description.targets = pass_targets;
				// TODO: depth & stencil?

				rhi_command_list.begin_rendering(pass_description);

				advance_command_ptr(current_command_ptr, sizeof(RenderPassBeginData), 0);
			}
			break;
			case CommandType::RENDER_PASS_END:
			{
				rhi_command_list.end_rendering();
				advance_command_ptr(current_command_ptr, 0, 0);
			}
			break;
			case CommandType::SET_ROOT_BUFFER:
			{
				const Vadon::Render::RHI::SetRootBufferDescription* set_root_buffer = reinterpret_cast<const Vadon::Render::RHI::SetRootBufferDescription*>(current_payload_ptr);
				rhi_command_list.set_root_buffer(*set_root_buffer);
				advance_command_ptr(current_command_ptr, sizeof(Vadon::Render::RHI::SetRootBufferDescription), 0);
			}
			break;
			case CommandType::COPY_PASS_BEGIN:
			{
				const CopyPassBeginData* pass_begin_data = reinterpret_cast<const CopyPassBeginData*>(current_payload_ptr);

				std::vector<Vadon::Render::RHI::BufferBarrier> buffer_barriers;
				update_buffer_states(pass_begin_data->source_buffers, ResourceState::COPY_SOURCE, buffer_barriers);
				update_buffer_states(pass_begin_data->destination_buffers, ResourceState::COPY_DESTINATION, buffer_barriers);

				std::vector<Vadon::Render::RHI::TextureBarrier> texture_barriers;
				update_texture_states(pass_begin_data->source_textures, ResourceState::COPY_SOURCE, texture_barriers);
				update_texture_states(pass_begin_data->destination_textures, ResourceState::COPY_DESTINATION, texture_barriers);

				Vadon::Render::RHI::BarrierDescription rhi_barrier_desc = {};
				rhi_barrier_desc.buffers = buffer_barriers;
				rhi_barrier_desc.textures = texture_barriers;

				rhi_command_list.barrier(rhi_barrier_desc);

				advance_command_ptr(current_command_ptr, sizeof(CopyPassBeginData), 0);
			}
			break;
			case CommandType::COPY_PASS_END:
			{
				advance_command_ptr(current_command_ptr, 0, 0);
			}
			break;
			case CommandType::STREAMER_COPY_DATA:
			{
				const StreamerCopyCommandData* streamer_copy_data = reinterpret_cast<const StreamerCopyCommandData*>(current_payload_ptr);

				rhi_command_list.copy_streamed_data(streamer_copy_data->streamer, streamer_copy_data->copy_batch);

				advance_command_ptr(current_command_ptr, sizeof(StreamerCopyCommandData), 0);
			}
			break;
			case CommandType::STREAMER_END_FRAME:
			{
				const Vadon::Render::RHI::StreamerHandle* streamer_handle = reinterpret_cast<const Vadon::Render::RHI::StreamerHandle*>(current_payload_ptr);

				rhi_device.end_streamer_frame(*streamer_handle);

				advance_command_ptr(current_command_ptr, sizeof(Vadon::Render::RHI::StreamerHandle), 0);
			}
			break;
			case CommandType::CLEAR_TARGETS:
			{
				const ClearTargetsData* clear_targets_data = reinterpret_cast<const ClearTargetsData*>(current_payload_ptr);

				if (clear_targets_data->targets.is_valid() == true)
				{
					std::span<Vadon::Render::RHI::ClearTargetDescription> clear_descriptions(reinterpret_cast<Vadon::Render::RHI::ClearTargetDescription*>(m_data.data() + clear_targets_data->targets.offset), clear_targets_data->targets.size / sizeof(Vadon::Render::RHI::ClearTargetDescription));
					std::span<Vadon::Math::RectangleInt> rectangles;
					if (clear_targets_data->rectangles.is_valid() == true)
					{
						rectangles = std::span<Vadon::Math::RectangleInt>(reinterpret_cast<Vadon::Math::RectangleInt*>(m_data.data() + clear_targets_data->rectangles.offset), clear_targets_data->rectangles.size / sizeof(Vadon::Math::RectangleInt));
					}

					rhi_command_list.clear_targets(clear_descriptions, rectangles);
				}

				advance_command_ptr(current_command_ptr, sizeof(ClearTargetsData), 0);
			}
			break;
			case CommandType::SCISSOR:
			{
				const uint32_t scissor_count = *reinterpret_cast<const uint32_t*>(current_payload_ptr);

				std::span<const Vadon::Render::ScissorRectangle> scissor_rects(reinterpret_cast<const Vadon::Render::ScissorRectangle*>(current_payload_ptr + sizeof(uint32_t)), scissor_count);
				rhi_command_list.set_scissors(scissor_rects);

				advance_command_ptr(current_command_ptr, sizeof(Vadon::Render::ScissorRectangle), scissor_count);
			}
			break;
			case CommandType::VIEWPORT:
			{
				const uint32_t viewport_count = *reinterpret_cast<const uint32_t*>(current_payload_ptr);

				std::span<const Vadon::Render::Viewport> viewports(reinterpret_cast<const Vadon::Render::Viewport*>(current_payload_ptr + sizeof(uint32_t)), viewport_count);
				rhi_command_list.set_viewports(viewports);

				advance_command_ptr(current_command_ptr, sizeof(Vadon::Render::Viewport), viewport_count);
			}
			break;
			}
		}

		// At the end, update the access states for all resources
		// NOTE: this assumes command buffers are processed sequentially, in the expected
		// order of execution, so the next buffer can pick up the state written by the last one
		for (const auto& buffer_pair : m_buffer_states)
		{
			Vadon::Render::RHI::BufferHandle buffer_handle;
			buffer_handle.handle.from_uint(buffer_pair.first);
			rhi_device.set_buffer_access_state(buffer_handle, buffer_pair.second);
		}

		// FIXME: for now, we don't do layer/mip granularity, just set state for all layers/mips
		for (const auto& texture_pair : m_texture_states)
		{
			Vadon::Render::RHI::TextureHandle texture_handle;
			texture_handle.handle.from_uint(texture_pair.first);
			
			Vadon::Render::RHI::TextureSubresourceStateUpdate state_update = {};
			state_update.state = texture_pair.second;

			rhi_device.set_texture_subresource_states(texture_handle, state_update);
		}
	}

	void CommandBuffer::clear()
	{
		m_commands.clear();
		m_data.clear();
		m_buffer_states.clear();
		m_texture_states.clear();
		m_last_graphics_state = GraphicsState{};
	}

	void CommandBuffer::internal_allocate_command(const void* data, size_t size, CommandType type)
	{
		const size_t prev_size = m_commands.size();

		uint32_t entry_count = 0;

		switch (type)
		{
		case CommandType::SCISSOR:
		{
			entry_count = static_cast<uint32_t>(size / sizeof(Vadon::Render::ScissorRectangle));
		}
		break;
		case CommandType::VIEWPORT:
		{
			entry_count = static_cast<uint32_t>(size / sizeof(Vadon::Render::Viewport));
		}
		break;
		}

		if ((entry_count > 0) && (size == 0))
		{
			VADON_ERROR("Invalid command data");
			return;
		}

		size_t combined_size = sizeof(CommandType) + size + (entry_count > 0 ? sizeof(uint32_t) : 0);
		m_commands.resize(m_commands.size() + combined_size);

		char* dest_ptr = m_commands.data() + prev_size;
		
		memcpy(dest_ptr, &type, sizeof(CommandType));
		dest_ptr += sizeof(CommandType);
		
		if (entry_count > 0)
		{
			memcpy(dest_ptr, &entry_count, sizeof(uint32_t));
			dest_ptr += sizeof(uint32_t);
		}

		if (size > 0)
		{
			memcpy(dest_ptr, data, size);
		}
	}

	void CommandBuffer::update_buffer_states(const Vadon::Render::CommandDataHandle& buffers, ResourceState state, std::vector<Vadon::Render::RHI::BufferBarrier>& barriers)
	{
		if (buffers.is_valid() == false)
		{
			return;
		}

		std::span<Vadon::Render::RHI::BufferHandle> buffer_handles(reinterpret_cast<Vadon::Render::RHI::BufferHandle*>(m_data.data() + buffers.offset), buffers.size / sizeof(Vadon::Render::RHI::BufferHandle));

		for (Vadon::Render::RHI::BufferHandle current_buffer : buffer_handles)
		{
			Vadon::Render::RHI::BufferBarrier buffer_barrier = update_buffer_state(current_buffer, state);
			if (buffer_barrier.buffer.is_valid() == true)
			{
				barriers.push_back(buffer_barrier);
			}
		}
	}

	void CommandBuffer::update_texture_states(const Vadon::Render::CommandDataHandle& textures, ResourceState state, std::vector<Vadon::Render::RHI::TextureBarrier>& barriers)
	{
		if (textures.is_valid() == false)
		{
			return;
		}

		std::span<Vadon::Render::RHI::TextureHandle> texture_handles(reinterpret_cast<Vadon::Render::RHI::TextureHandle*>(m_data.data() + textures.offset), textures.size / sizeof(Vadon::Render::RHI::TextureHandle));

		for (Vadon::Render::RHI::TextureHandle current_texture : texture_handles)
		{
			Vadon::Render::RHI::TextureBarrier texture_barrier = update_texture_state(current_texture, state);
			if (texture_barrier.texture.is_valid() == true)
			{
				barriers.push_back(texture_barrier);
			}
		}
	}

	Vadon::Render::RHI::BufferBarrier CommandBuffer::update_buffer_state(Vadon::Render::RHI::BufferHandle buffer_handle, ResourceState state)
	{
		Vadon::Render::RHI::BufferBarrier barrier;

		auto buffer_state_it = m_buffer_states.find(buffer_handle.handle.to_uint());
		Vadon::Render::RHI::AccessStage prev_access_state;
		if (buffer_state_it == m_buffer_states.end())
		{
			Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();
			prev_access_state = rhi_device.get_buffer_access_state(buffer_handle);
		}
		else
		{
			prev_access_state = buffer_state_it->second;
		}

		barrier.before = prev_access_state;
		Vadon::Render::RHI::AccessFlags access_flags_after = Vadon::Render::RHI::AccessFlags::NONE;
		switch (state)
		{
		case ResourceState::READ_ONLY:
		{
			access_flags_after = Vadon::Render::RHI::AccessFlags::SHADER_RESOURCE;
		}
		break;
		case ResourceState::READ_WRITE:
		{
			access_flags_after = Vadon::Render::RHI::AccessFlags::READ_WRITE_RESOURCE;
		}
		break;
		case ResourceState::COPY_SOURCE:
		{
			access_flags_after = Vadon::Render::RHI::AccessFlags::COPY_SOURCE;
		}
		break;
		case ResourceState::COPY_DESTINATION:
		{
			access_flags_after = Vadon::Render::RHI::AccessFlags::COPY_DESTINATION;
		}
		break;
		default:
			VADON_ERROR("Invalid transition!");
		}

		if (prev_access_state.access == access_flags_after)
		{
			// Nothing to do
			return barrier;
		}

		barrier.after.access = access_flags_after;
		barrier.buffer = buffer_handle;

		m_buffer_states[buffer_handle.handle.to_uint()] = barrier.after;
		
		return barrier;
	}

	Vadon::Render::RHI::TextureBarrier CommandBuffer::update_texture_state(Vadon::Render::RHI::TextureHandle texture_handle, ResourceState state)
	{
		Vadon::Render::RHI::TextureBarrier barrier;

		auto texture_state_it = m_texture_states.find(texture_handle.handle.to_uint());
		Vadon::Render::RHI::AccessLayoutStage prev_access_state;
		if (texture_state_it == m_texture_states.end())
		{
			// FIXME: for now, we don't do layer/mip granularity, just assume first subresource has the state for all subresources
			Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();
			prev_access_state = rhi_device.get_texture_subresource_states(texture_handle).front();
		}
		else
		{
			prev_access_state = texture_state_it->second;
		}

		barrier.before = prev_access_state;
		Vadon::Render::RHI::AccessLayoutStage state_after;
		switch (state)
		{
		case ResourceState::READ_ONLY:
		{
			state_after.access = Vadon::Render::RHI::AccessFlags::SHADER_RESOURCE;
			state_after.layout = Vadon::Render::RHI::ResourceLayout::SHADER_RESOURCE;
		}
		break;
		case ResourceState::READ_WRITE:
		{
			state_after.access = Vadon::Render::RHI::AccessFlags::READ_WRITE_RESOURCE;
			state_after.layout = Vadon::Render::RHI::ResourceLayout::READ_WRITE_RESOURCE;
		}
		break;
		case ResourceState::TARGET:
		{
			state_after.access = Vadon::Render::RHI::AccessFlags::RENDER_TARGET;
			state_after.layout = Vadon::Render::RHI::ResourceLayout::RENDER_TARGET;
		}
		break;
		case ResourceState::COPY_SOURCE:
		{
			state_after.access = Vadon::Render::RHI::AccessFlags::COPY_SOURCE;
			state_after.layout = Vadon::Render::RHI::ResourceLayout::COPY_SOURCE;
		}
		break;
		case ResourceState::COPY_DESTINATION:
		{
			state_after.access = Vadon::Render::RHI::AccessFlags::COPY_DESTINATION;
			state_after.layout = Vadon::Render::RHI::ResourceLayout::COPY_DESTINATION;
		}
		break;
		default:
			VADON_ERROR("Invalid transition!");
		}

		if ((prev_access_state.access == state_after.access)
			&& (prev_access_state.layout == state_after.layout))
		{
			// Nothing to do
			return barrier;
		}

		barrier.after = state_after;
		barrier.texture = texture_handle;

		m_texture_states[texture_handle.handle.to_uint()] = barrier.after;

		return barrier;
	}
}