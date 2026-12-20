#include <Vadon/Private/Render/RHI/Null/Device/Device.hpp>

#include <Vadon/Private/Render/RHI/Common.hpp>

#include <Vadon/Private/Render/RHI/Null/Resource/CommandList.hpp>

#include <Vadon/Utilities/Container/ObjectPool/Pool.hpp>

namespace
{
	struct NullDescriptor
	{
		int32_t heap_index = -1;

		bool is_valid() const { return (heap_index >= 0); }

		void destroy(Vadon::Private::Render::RHI::ObjectPoolFreeList& descriptor_pool)
		{
			if (is_valid() == true)
			{
				descriptor_pool.return_slot(heap_index);
				heap_index = -1;
			}
		}
	};

	struct NullBufferDescriptor
	{
		NullDescriptor srv;
		NullDescriptor cbv;
		NullDescriptor uav;

		void destroy(Vadon::Private::Render::RHI::ObjectPoolFreeList& descriptor_pool)
		{
			srv.destroy(descriptor_pool);
			uav.destroy(descriptor_pool);
		}
	};

	struct NullBuffer
	{
		Vadon::Render::RHI::BufferDescription description;
		NullBufferDescriptor buffer_descriptor;

		Vadon::Render::RHI::AccessStage access_state;

		// NOTE: if valid, this buffer belongs to a streamer
		Vadon::Render::RHI::StreamerHandle streamer;
	};

	struct NullCommandAllocator
	{
		Vadon::Render::RHI::QueueHandle queue;
	};

	struct NullCommandList
	{
		Vadon::Render::RHI::CommandAllocatorHandle allocator;
		Vadon::Private::Render::RHI::Null::CommandList* null_command_list = nullptr;
	};

	struct NullFence
	{
		Vadon::Render::RHI::FenceDescription description;
		uint64_t value = 0;
		Vadon::Render::RHI::WindowHandle window; // NOTE: in case this is a semaphore for a swap chain
	};

	struct NullGraphicsShader
	{
		Vadon::Render::RHI::GraphicsShaderDescription description;
	};

	struct NullQueue
	{
		Vadon::Render::RHI::QueueType type;
		uint32_t index;
	};

	struct NullSampler
	{
		Vadon::Render::RHI::SamplerDescription sampler_description;
		NullDescriptor descriptor;
	};

	struct NullStreamer
	{
		Vadon::Render::RHI::StreamerDescription description = {};
		Vadon::Render::RHI::BufferHandle buffer;
		Vadon::Render::RHI::BufferHandle constant_buffer;
	};

	struct NullTexture
	{
		Vadon::Render::RHI::TextureDescription description;
		NullDescriptor srv;
		NullDescriptor uav;
		NullDescriptor rtv;
		NullDescriptor dsv;

		// NOTE: if valid, this texture actually belongs to a swap chain
		Vadon::Render::RHI::WindowHandle window;

		std::vector<Vadon::Render::RHI::AccessLayoutStage> subresource_states;

		void set_subresource_states(const Vadon::Render::RHI::TextureSubresourceStateUpdate& state_update)
		{
			const uint16_t mip_count = state_update.mip_count == Vadon::Render::RHI::Constants::c_remaining ? description.mip_count - state_update.mip_offset : state_update.mip_count;
			const uint16_t layer_count = state_update.layer_count == Vadon::Render::RHI::Constants::c_remaining ? description.layer_count - state_update.layer_offset : state_update.layer_count;

			for (uint16_t layer_index = 0; layer_index < layer_count; ++layer_index)
			{
				for (uint16_t mip_index = 0; mip_index < mip_count; ++mip_index)
				{
					subresource_states[(state_update.layer_offset + layer_index) * description.mip_count + (state_update.mip_offset + mip_index)] = state_update.state;
				}
			}
		}
	};

	struct NullWindowTexture
	{
		Vadon::Render::RHI::FenceHandle acquire_semaphore;
		Vadon::Render::RHI::FenceHandle release_semaphore;

		Vadon::Render::RHI::TextureHandle texture;
	};

	struct NullWindow
	{
		Vadon::Render::RHI::WindowDescription description = {};

		std::vector<NullWindowTexture> textures;
	};

	struct NullDescriptorHeap
	{
		Vadon::Private::Render::RHI::ObjectPoolFreeList resource_pool;
		Vadon::Private::Render::RHI::ObjectPoolFreeList sampler_pool;
	};
}

namespace Vadon::Private::Render::RHI::Null
{
	struct Device::Internal
	{
		NullDescriptorHeap m_descriptor_heap;

		Vadon::Utilities::ObjectPool<Vadon::Render::RHI::Buffer, NullBuffer> m_buffers;
		Vadon::Utilities::ObjectPool<Vadon::Render::RHI::CommandAllocator, NullCommandAllocator> m_command_allocators;
		Vadon::Utilities::ObjectPool<Vadon::Render::RHI::CommandList, NullCommandList> m_command_lists;
		Vadon::Utilities::ObjectPool<Vadon::Render::RHI::Fence, NullFence> m_fences;
		Vadon::Utilities::ObjectPool<Vadon::Render::RHI::GraphicsShader, NullGraphicsShader> m_graphics_shaders;
		Vadon::Utilities::ObjectPool<Vadon::Render::RHI::Queue, NullQueue> m_queues;
		Vadon::Utilities::ObjectPool<Vadon::Render::RHI::Sampler, NullSampler> m_samplers;
		Vadon::Utilities::ObjectPool<Vadon::Render::RHI::Streamer, NullStreamer> m_streamers;
		Vadon::Utilities::ObjectPool<Vadon::Render::RHI::Texture, NullTexture> m_textures;
		Vadon::Utilities::ObjectPool<Vadon::Render::RHI::Window, NullWindow> m_windows;

		NullBufferDescriptor create_buffer_descriptor(const BufferDescription& description)
		{
			NullBufferDescriptor descriptor = {};

			if (Vadon::Utilities::enum_has_any_flag(description.usage, Vadon::Render::RHI::BufferUsage::SHADER_RESOURCE) == true)
			{
				descriptor.srv.heap_index = m_descriptor_heap.resource_pool.get_new_slot();
			}
			
			if (Vadon::Utilities::enum_has_any_flag(description.usage, Vadon::Render::RHI::BufferUsage::CONSTANT) == true)
			{
				descriptor.cbv.heap_index = m_descriptor_heap.resource_pool.get_new_slot();
			}

			if (Vadon::Utilities::enum_has_any_flag(description.usage, Vadon::Render::RHI::BufferUsage::READ_WRITE) == true)
			{
				descriptor.uav.heap_index = m_descriptor_heap.resource_pool.get_new_slot();
			}

			return descriptor;
		}
	};

	Device::Device(const DeviceDescription& description) 
		: Vadon::Render::RHI::Device(description)
		, m_internal(std::make_unique<Internal>())
	{
	}

	Device::~Device() = default;

	BufferHandle Device::create_buffer(const BufferDescription& description)
	{
		BufferHandle new_buffer_handle = m_internal->m_buffers.add();
		NullBuffer& new_buffer = m_internal->m_buffers.get(new_buffer_handle);

		new_buffer.description = description;
		new_buffer.buffer_descriptor = m_internal->create_buffer_descriptor(description);

		return new_buffer_handle;
	}

	uint32_t Device::get_buffer_heap_index(BufferHandle buffer_handle, BufferUsage usage) const
	{
		const NullBuffer& buffer = m_internal->m_buffers.get(buffer_handle);
		if (Vadon::Utilities::enum_has_any_flag(usage, BufferUsage::SHADER_RESOURCE) == true)
		{
			return buffer.buffer_descriptor.srv.heap_index;
		}
		if (Vadon::Utilities::enum_has_any_flag(usage, BufferUsage::CONSTANT) == true)
		{
			return buffer.buffer_descriptor.cbv.heap_index;
		}
		if (Vadon::Utilities::enum_has_any_flag(usage, BufferUsage::READ_WRITE) == true)
		{
			return buffer.buffer_descriptor.uav.heap_index;
		}

		return 0;
	}

	AccessStage Device::get_buffer_access_state(BufferHandle buffer_handle) const
	{
		const NullBuffer& buffer = m_internal->m_buffers.get(buffer_handle);
		return buffer.access_state;
	}

	void Device::set_buffer_access_state(BufferHandle buffer_handle, const AccessStage& access_state)
	{
		NullBuffer& buffer = m_internal->m_buffers.get(buffer_handle);
		buffer.access_state = access_state;
	}

	void Device::remove_buffer(BufferHandle buffer_handle) 
	{
		NullBuffer& buffer = m_internal->m_buffers.get(buffer_handle);
		if (buffer.streamer.is_valid() == true)
		{
			VADON_ERROR("Cannot directly remove a streamer buffer!");
			return;
		}

		buffer.buffer_descriptor.destroy(m_internal->m_descriptor_heap.resource_pool);
		m_internal->m_buffers.remove(buffer_handle);
	}

	CommandAllocatorHandle Device::create_command_allocator(QueueHandle queue_handle) 
	{
		if (m_internal->m_queues.is_handle_valid(queue_handle) == false)
		{
			VADON_ERROR("Invalid queue!");
			return CommandAllocatorHandle();
		}

		CommandAllocatorHandle new_allocator_handle = m_internal->m_command_allocators.add();

		NullCommandAllocator& new_allocator = m_internal->m_command_allocators.get(new_allocator_handle);
		new_allocator.queue = queue_handle;

		return new_allocator_handle;
	}

	void Device::reset_command_allocator(CommandAllocatorHandle /*allocator_handle*/) 
	{
		// TODO: implement tracking for allocator state (e.g debug headless renderer?)
	}

	void Device::remove_command_allocator(CommandAllocatorHandle allocator_handle) 
	{
		// TODO: anything else?
		m_internal->m_command_allocators.remove(allocator_handle);
	}

	CommandListHandle Device::create_command_list(CommandAllocatorHandle allocator_handle)
	{
		CommandListHandle new_command_list_handle = m_internal->m_command_lists.add();
		NullCommandList& new_command_list = m_internal->m_command_lists.get(new_command_list_handle);

		new_command_list.allocator = allocator_handle;

		return new_command_list_handle;
	}

	Vadon::Render::RHI::CommandList* Device::get_command_list(CommandListHandle command_list_handle) 
	{
		NullCommandList& command_list = m_internal->m_command_lists.get(command_list_handle);
		VADON_ASSERT(command_list.null_command_list == nullptr, "Command list already in use!");

		command_list.null_command_list = new CommandList(*this, command_list_handle);

		return command_list.null_command_list;
	}

	void Device::return_command_list(Vadon::Render::RHI::CommandList* command_list) 
	{
		CommandList* null_command_list = static_cast<CommandList*>(command_list);

		NullCommandList& command_list_data = m_internal->m_command_lists.get(null_command_list->get_command_list_handle());
		VADON_ASSERT(command_list_data.null_command_list == null_command_list, "Command list data mismatch!");

		delete null_command_list;
		command_list_data.null_command_list = nullptr;
	}

	void Device::remove_command_list(CommandListHandle command_list_handle) 
	{
		NullCommandList& command_list = m_internal->m_command_lists.get(command_list_handle);
		if (command_list.null_command_list != nullptr)
		{
			VADON_ERROR("Command list still in use!");
			return;
		}

		m_internal->m_command_lists.remove(command_list_handle);
	}

	FenceHandle Device::create_fence(const FenceDescription& description) 
	{
		FenceHandle new_fence_handle = m_internal->m_fences.add();
		NullFence& new_fence = m_internal->m_fences.get(new_fence_handle);

		new_fence.description = description;

		return new_fence_handle;
	}

	void Device::wait_fence(FenceHandle /*fence_handle*/, uint64_t /*value*/) 
	{
		// TODO: find some way to actually track this?
		// e.g track which fence values were set previously and wait based on that?
	}

	uint64_t Device::get_fence_value(FenceHandle fence_handle) 
	{
		// TODO: track actual fence value!
		const NullFence& fence = m_internal->m_fences.get(fence_handle);
		return fence.value;
	}

	void Device::remove_fence(FenceHandle fence_handle) 
	{
		NullFence& fence = m_internal->m_fences.get(fence_handle);
		if (fence.window.is_valid() == true)
		{
			VADON_ERROR("Cannot directly remove a window fence!");
			return;
		}

		m_internal->m_fences.remove(fence_handle);
	}

	SamplerHandle Device::create_sampler(const SamplerDescription& description) 
	{
		SamplerHandle new_sampler_handle = m_internal->m_samplers.add();
		NullSampler& new_sampler = m_internal->m_samplers.get(new_sampler_handle);

		new_sampler.sampler_description = description;
		new_sampler.descriptor.heap_index = m_internal->m_descriptor_heap.sampler_pool.get_new_slot();

		return new_sampler_handle;
	}

	uint32_t Device::get_sampler_heap_index(SamplerHandle sampler_handle)
	{
		NullSampler& sampler = m_internal->m_samplers.get(sampler_handle);
		return sampler.descriptor.heap_index;
	}

	void Device::remove_sampler(SamplerHandle sampler_handle) 
	{
		NullSampler& sampler = m_internal->m_samplers.get(sampler_handle);

		sampler.descriptor.destroy(m_internal->m_descriptor_heap.sampler_pool);

		m_internal->m_samplers.remove(sampler_handle);
	}

	StreamerHandle Device::create_streamer(const StreamerDescription& description) 
	{
		StreamerHandle new_streamer_handle = m_internal->m_streamers.add();
		NullStreamer& new_streamer = m_internal->m_streamers.get(new_streamer_handle);
		new_streamer.description = description;

		// Add placeholder buffers for streamer
		BufferHandle streamer_cbuffer_handle;
		if (description.constant_buffer_size > 0)
		{
			streamer_cbuffer_handle = m_internal->m_buffers.add();

			NullBuffer& streamer_constant_buffer = m_internal->m_buffers.get(streamer_cbuffer_handle);
			streamer_constant_buffer.streamer = new_streamer_handle;

			// Just add a descriptor for the constant buffer
			streamer_constant_buffer.buffer_descriptor.cbv.heap_index = m_internal->m_descriptor_heap.resource_pool.get_new_slot();
		}

		BufferHandle streamer_buffer_handle = m_internal->m_buffers.add();

		NullBuffer& streamer_buffer = m_internal->m_buffers.get(streamer_buffer_handle);
		streamer_buffer.streamer = new_streamer_handle;
		streamer_buffer.buffer_descriptor = m_internal->create_buffer_descriptor(description.dynamic_buffer_description);

		new_streamer.buffer = streamer_buffer_handle;

		return new_streamer_handle;
	}

	BufferHandle Device::get_streamer_constant_buffer(StreamerHandle streamer_handle) const
	{
		NullStreamer& streamer = m_internal->m_streamers.get(streamer_handle);
		return streamer.constant_buffer;
	}

	uint32_t Device::stream_constant_data(StreamerHandle /*streamer_handle*/, const void* /*data*/, uint32_t /*data_size*/) 
	{
		// TODO: track constant allocations
		return 0;
	}

	StreamerCopyBatch Device::begin_streamer_copy_batch(StreamerHandle /*streamer_handle*/) 
	{
		// TODO: track copy batches
		return StreamerCopyBatch{ 0 };
	}

	BufferOffset Device::stream_buffer_data(StreamerHandle streamer_handle, const StreamBufferDataDescription& /*description*/)
	{
		NullStreamer& streamer = m_internal->m_streamers.get(streamer_handle);

		BufferOffset buffer_offset;
		buffer_offset.buffer = streamer.buffer;
		buffer_offset.offset = 0;

		return buffer_offset;
	}

	BufferOffset Device::stream_texture_data(StreamerHandle streamer_handle, const StreamTextureDataDescription& /*description*/)
	{
		NullStreamer& streamer = m_internal->m_streamers.get(streamer_handle);

		BufferOffset buffer_offset;
		buffer_offset.buffer = streamer.buffer;
		buffer_offset.offset = 0;

		return buffer_offset;
	}

	void Device::end_streamer_frame(StreamerHandle /*streamer_handle*/) 
	{
		// TODO: track streamer frames
	}

	void Device::remove_streamer(StreamerHandle streamer_handle) 
	{
		// TODO: track if any resources were in-flight?

		NullStreamer& streamer = m_internal->m_streamers.get(streamer_handle);

		{
			NullBuffer& streamer_buffer = m_internal->m_buffers.get(streamer.buffer);
			streamer_buffer.buffer_descriptor.destroy(m_internal->m_descriptor_heap.resource_pool);
			streamer_buffer.streamer.invalidate();

			m_internal->m_buffers.remove(streamer.buffer);
		}

		if (streamer.constant_buffer.is_valid() == true)
		{
			NullBuffer& streamer_cbuffer = m_internal->m_buffers.get(streamer.constant_buffer);
			streamer_cbuffer.buffer_descriptor.destroy(m_internal->m_descriptor_heap.resource_pool);
			streamer_cbuffer.streamer.invalidate();
		}

		m_internal->m_streamers.remove(streamer_handle);
	}

	GraphicsShaderHandle Device::create_graphics_shader(const GraphicsShaderDescription& description) 
	{
		GraphicsShaderHandle new_shader_handle = m_internal->m_graphics_shaders.add();
		NullGraphicsShader& new_shader = m_internal->m_graphics_shaders.get(new_shader_handle);

		new_shader.description = description;

		return new_shader_handle;
	}

	void Device::remove_graphics_shader(GraphicsShaderHandle shader_handle) 
	{
		m_internal->m_graphics_shaders.remove(shader_handle);
	}

	TextureHandle Device::create_texture(const TextureDescription& description)
	{
		TextureHandle new_texture_handle = m_internal->m_textures.add();
		NullTexture& new_texture = m_internal->m_textures.get(new_texture_handle);
		new_texture.description = description;

		if (Vadon::Utilities::enum_has_any_flag(description.usage, Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE) == true)
		{
			new_texture.srv.heap_index = m_internal->m_descriptor_heap.resource_pool.get_new_slot();
		}

		if (Vadon::Utilities::enum_has_any_flag(description.usage, Vadon::Render::RHI::TextureUsage::READ_WRITE) == true)
		{
			new_texture.uav.heap_index = m_internal->m_descriptor_heap.resource_pool.get_new_slot();
		}

		if (Vadon::Utilities::enum_has_any_flag(description.usage, Vadon::Render::RHI::TextureUsage::RENDER_TARGET) == true)
		{
			new_texture.rtv.heap_index = m_internal->m_descriptor_heap.resource_pool.get_new_slot();
		}

		if (Vadon::Utilities::enum_has_any_flag(description.usage, Vadon::Render::RHI::TextureUsage::DEPTH_STENCIL) == true)
		{
			new_texture.dsv.heap_index = m_internal->m_descriptor_heap.resource_pool.get_new_slot();
		}

		return new_texture_handle;
	}

	TextureDescription Device::get_texture_description(TextureHandle texture_handle) const
	{
		const NullTexture& texture = m_internal->m_textures.get(texture_handle);
		return texture.description;
	}

	uint32_t Device::get_texture_heap_index(TextureHandle texture_handle, TextureUsage usage) const 
	{
		const NullTexture& texture = m_internal->m_textures.get(texture_handle);

		if (Vadon::Utilities::enum_has_any_flag(usage, Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE) == true)
		{
			return static_cast<uint32_t>(texture.srv.heap_index);
		}

		if (Vadon::Utilities::enum_has_any_flag(usage, Vadon::Render::RHI::TextureUsage::READ_WRITE) == true)
		{
			return static_cast<uint32_t>(texture.uav.heap_index);
		}

		if (Vadon::Utilities::enum_has_any_flag(usage, Vadon::Render::RHI::TextureUsage::RENDER_TARGET) == true)
		{
			return static_cast<uint32_t>(texture.rtv.heap_index);
		}

		if (Vadon::Utilities::enum_has_any_flag(usage, Vadon::Render::RHI::TextureUsage::DEPTH_STENCIL) == true)
		{
			return static_cast<uint32_t>(texture.dsv.heap_index);
		}

		return 0;
	}

	std::span<const AccessLayoutStage> Device::get_texture_subresource_states(TextureHandle texture_handle) const
	{
		const NullTexture& texture = m_internal->m_textures.get(texture_handle);
		return texture.subresource_states;
	}

	void Device::set_texture_subresource_states(TextureHandle texture_handle, const TextureSubresourceStateUpdate& state_update)
	{
		NullTexture& texture = m_internal->m_textures.get(texture_handle);
		texture.set_subresource_states(state_update);
	}

	void Device::remove_texture(TextureHandle texture_handle)
	{
		NullTexture& texture = m_internal->m_textures.get(texture_handle);
		if (texture.window.is_valid() == true)
		{
			VADON_ERROR("Cannot directly remove window texture!");
			return;
		}

		texture.dsv.destroy(m_internal->m_descriptor_heap.resource_pool);
		texture.rtv.destroy(m_internal->m_descriptor_heap.resource_pool);
		texture.uav.destroy(m_internal->m_descriptor_heap.resource_pool);
		texture.srv.destroy(m_internal->m_descriptor_heap.resource_pool);

		m_internal->m_textures.remove(texture_handle);
	}

	QueueHandle Device::get_queue(QueueType type, uint32_t index) 
	{
		// TODO: also check whether queue parameters are valid?
		for (const auto queue_pair : m_internal->m_queues)
		{
			const NullQueue* current_queue = queue_pair.second;
			if (current_queue->type == type && current_queue->index == index)
			{
				return queue_pair.first;
			}
		}

		QueueHandle new_queue_handle = m_internal->m_queues.add();
		NullQueue& new_queue = m_internal->m_queues.get(new_queue_handle);

		new_queue.type = type;
		new_queue.index = index;

		return new_queue_handle;
	}

	void Device::queue_submit(QueueHandle /*queue_handle*/, const QueueSubmitDescription& /*queue_submit*/) 
	{
		// TODO: anything?
		// (validate queue state, submit desc, etc)
	}

	void Device::queue_wait_idle(QueueHandle /*queue_handle*/) 
	{
		// TODO: anything?
		// (validate queue state, etc.)
	}

	void Device::upload_resource_data(QueueHandle /*queue_handle*/, std::span<BufferUploadDescription> /*buffers*/, std::span<TextureUploadDescription> /*textures*/) 
	{
		// TODO: anything?
		// (validate queue state, descriptions, etc)
	}

	WindowHandle Device::create_window(const WindowDescription& description) 
	{
		WindowHandle new_window_handle = m_internal->m_windows.add();

		NullWindow& new_window = m_internal->m_windows.get(new_window_handle);
		new_window.description = description;

		constexpr uint32_t window_texture_num = 3;

		for (uint32_t texture_index = 0; texture_index < window_texture_num; ++texture_index)
		{
			NullWindowTexture new_window_texture = {};

			{
				new_window_texture.acquire_semaphore = m_internal->m_fences.add();
				NullFence& acquire_semaphore = m_internal->m_fences.get(new_window_texture.acquire_semaphore);
				acquire_semaphore.window = new_window_handle;
			}

			{
				new_window_texture.release_semaphore = m_internal->m_fences.add();
				NullFence& release_semaphore = m_internal->m_fences.get(new_window_texture.release_semaphore);
				release_semaphore.window = new_window_handle;
			}

			TextureHandle window_texture_handle = m_internal->m_textures.add();
			NullTexture& current_texture = m_internal->m_textures.get(window_texture_handle);

			current_texture.window = new_window_handle;
			current_texture.rtv.heap_index = m_internal->m_descriptor_heap.resource_pool.get_new_slot();

			new_window.textures.push_back(new_window_texture);
		}

		return new_window_handle;
	}

	WindowDescription Device::get_window_description(WindowHandle window_handle) const
	{
		const NullWindow& window = m_internal->m_windows.get(window_handle);
		return window.description;
	}

	WindowTexture Device::get_window_next_texture(WindowHandle window_handle, uint64_t frame_count)
	{
		NullWindow& window = m_internal->m_windows.get(window_handle);

		const uint64_t semaphore_index = frame_count % window.textures.size();

		uint64_t acquired_index = (semaphore_index + 1) % window.textures.size();
		const NullWindowTexture& acquired_window_texture = window.textures[acquired_index];

		WindowTexture window_texture = {};
		window_texture.texture = acquired_window_texture.texture;
		window_texture.acquire_semaphore = acquired_window_texture.acquire_semaphore;
		window_texture.release_semaphore = acquired_window_texture.release_semaphore;

		return window_texture;
	}

	void Device::resize_window(WindowHandle window_handle, uint16_t width, uint16_t height)
	{
		NullWindow& window = m_internal->m_windows.get(window_handle);
		window.description.width = width;
		window.description.height = height;

		// TODO: anything else?
		// Update null textures and semaphores, etc.
	}

	void Device::present_window(WindowHandle window_handle, const WindowTexture& acquired_texture)
	{
		const NullFence& release_semaphore_fence = m_internal->m_fences.get(acquired_texture.release_semaphore);
		VADON_ASSERT(release_semaphore_fence.window == window_handle, "Release semaphore does not belong to window!");

		// TODO: present?
	}

	void Device::remove_window(WindowHandle window_handle) 
	{
		NullWindow& window = m_internal->m_windows.get(window_handle);

		// Remove the texture entries
		for (NullWindowTexture& current_window_texture : window.textures)
		{
			m_internal->m_fences.remove(current_window_texture.acquire_semaphore);
			m_internal->m_fences.remove(current_window_texture.release_semaphore);

			NullTexture& current_texture = m_internal->m_textures.get(current_window_texture.texture);
			current_texture.rtv.destroy(m_internal->m_descriptor_heap.resource_pool);
			current_texture.window.invalidate();

			m_internal->m_textures.remove(current_window_texture.texture);
		}

		window.textures.clear();

		// Remove the swap chain entry
		m_internal->m_windows.remove(window_handle);
	}

	void Device::wait_idle() 
	{
		// TODO: anything?
	}
}