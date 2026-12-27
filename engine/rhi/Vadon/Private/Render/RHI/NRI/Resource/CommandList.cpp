#include <Vadon/Private/Render/RHI/NRI/Resource/CommandList.hpp>

#include <Vadon/Private/Render/RHI/NRI/Common.hpp>

#include <Vadon/Utilities/Container/Map/ConstexprMap.hpp>
#include <Vadon/Utilities/Enum/EnumBitFlagMapping.hpp>

#include <nri/NRI.h>
#include <nri/Extensions/NRIDescriptorHeap.h>
#include <nri/Extensions/NRIStreamer.h>

#include <array>

namespace
{
	constexpr auto c_nri_load_op_mapping = Vadon::Utilities::create_constexpr_map<Vadon::Render::RHI::RenderPassLoadOperation, nri::LoadOp>({
		{ Vadon::Render::RHI::RenderPassLoadOperation::LOAD, nri::LoadOp::LOAD },
		{ Vadon::Render::RHI::RenderPassLoadOperation::CLEAR, nri::LoadOp::CLEAR }
	});

	constexpr auto c_nri_store_op_mapping = Vadon::Utilities::create_constexpr_map<Vadon::Render::RHI::RenderPassStoreOperation, nri::StoreOp>({
		{ Vadon::Render::RHI::RenderPassStoreOperation::STORE, nri::StoreOp::STORE },
		{ Vadon::Render::RHI::RenderPassStoreOperation::DISCARD, nri::StoreOp::DISCARD },
		{ Vadon::Render::RHI::RenderPassStoreOperation::NONE, nri::StoreOp::NONE }
	});

	nri::ClearValue to_nri_clear_value(const Vadon::Render::RHI::RenderTargetClearValue& clear_value, Vadon::Render::RHI::PlaneFlags planes)
	{
		nri::ClearValue nri_value = {};

		if (Vadon::Utilities::enum_has_any_flag(planes, Vadon::Render::RHI::PlaneFlags::COLOR) == true)
		{
			const Vadon::Math::ColorVector color_vector = Vadon::Math::ColorRGBA::to_rgba_vector(clear_value.color);
			nri_value.color.f.x = color_vector.x;
			nri_value.color.f.y = color_vector.y;
			nri_value.color.f.z = color_vector.z;
			nri_value.color.f.w = color_vector.w;
		}
		else
		{
			nri_value.depthStencil.depth = clear_value.depth;
			nri_value.depthStencil.stencil = clear_value.stencil;
		}

		return nri_value;
	}

	nri::AttachmentDesc to_nri_attachment_desc(Vadon::Private::Render::RHI::NRI::Device& device, const Vadon::Render::RHI::RenderPassTarget& pass_target, Vadon::Render::RHI::PlaneFlags planes)
	{
		nri::AttachmentDesc nri_desc = {};
		nri_desc.descriptor = pass_target.texture.is_valid() ? device.get_nri_texture_rtv(pass_target.texture) : nullptr;

		if (nri_desc.descriptor != nullptr)
		{
			nri_desc.clearValue = to_nri_clear_value(pass_target.clear_value, planes);

			nri_desc.loadOp = c_nri_load_op_mapping.at(pass_target.load_op);
			nri_desc.storeOp = c_nri_store_op_mapping.at(pass_target.store_op);
		}

		return nri_desc;
	}
}

namespace Vadon::Private::Render::RHI::NRI
{
	void CommandList::begin()
	{
		NRI_ABORT_ON_FAILURE(m_device.get_nri_core_interface().BeginCommandBuffer(*m_nri_command_buffer, nullptr));
	}

	void CommandList::end()
	{
		NRI_ABORT_ON_FAILURE(m_device.get_nri_core_interface().EndCommandBuffer(*m_nri_command_buffer));
	}

	void CommandList::begin_rendering(const RenderPassDescription& pass_description)
	{
		nri::RenderingDesc nri_desc = {};

		std::array<nri::AttachmentDesc, 8> nri_attachments;

		for(size_t target_index = 0; target_index < pass_description.targets.size(); ++target_index)
		{
			const Vadon::Render::RHI::RenderPassTarget& current_target = pass_description.targets[target_index];			
			nri_attachments[target_index] = to_nri_attachment_desc(m_device, current_target, Vadon::Render::RHI::PlaneFlags::COLOR);
		}

		nri_desc.colors = nri_attachments.data();
		nri_desc.colorNum = static_cast<uint32_t>(pass_description.targets.size());
		nri_desc.depth = to_nri_attachment_desc(m_device, pass_description.depth, Vadon::Render::RHI::PlaneFlags::DEPTH);
		nri_desc.stencil = to_nri_attachment_desc(m_device, pass_description.stencil, Vadon::Render::RHI::PlaneFlags::STENCIL);

		m_device.get_nri_core_interface().CmdBeginRendering(*m_nri_command_buffer, nri_desc);

		// Set descriptor heaps
		// TODO: more flexibility?
		m_device.get_nri_heap_interface().CmdSetDescriptorHeap(*m_nri_command_buffer, *m_device.get_descriptor_heap());

		// Set the shared pipeline
		// TODO: more flexibility?
		m_device.get_nri_core_interface().CmdSetPipelineLayout(*m_nri_command_buffer, nri::BindPoint::GRAPHICS, *m_device.get_shared_layout());
	}

	void CommandList::end_rendering()
	{
		m_device.get_nri_core_interface().CmdEndRendering(*m_nri_command_buffer);
	}

	void CommandList::clear_targets(std::span<ClearTargetDescription> descriptions, std::span<Vadon::Math::RectangleInt> rectangles)
	{
		std::array<nri::ClearAttachmentDesc, 8> nri_descs = {};
		VADON_ASSERT(descriptions.size() <= nri_descs.size(), "Too many entries!");
		for (size_t target_index = 0; target_index < descriptions.size(); ++target_index)
		{
			const ClearTargetDescription& current_description = descriptions[target_index];

			nri::ClearAttachmentDesc& current_nri_desc = nri_descs[target_index];
			current_nri_desc = {};

			current_nri_desc.value = to_nri_clear_value(current_description.value, current_description.planes);
			current_nri_desc.planes = Device::get_nri_plane_bits(current_description.planes);
			current_nri_desc.colorAttachmentIndex = current_description.target_index;
		}

		std::array<nri::Rect, 8> nri_rects = {};
		VADON_ASSERT(rectangles.size() <= nri_rects.size(), "Too many entries!");
		for (size_t rect_index = 0; rect_index < rectangles.size(); ++rect_index)
		{
			const Vadon::Math::RectangleInt current_rect = rectangles[rect_index];

			nri::Rect& current_nri_rect = nri_rects[rect_index];
			current_nri_rect = {};

			current_nri_rect.x = static_cast<int16_t>(current_rect.position.x);
			current_nri_rect.x = static_cast<int16_t>(current_rect.position.y);
			current_nri_rect.width = static_cast<nri::Dim_t>(current_rect.size.x);
			current_nri_rect.height = static_cast<nri::Dim_t>(current_rect.size.y);
		}

		m_device.get_nri_core_interface().CmdClearAttachments(*m_nri_command_buffer, nri_descs.data(), static_cast<uint32_t>(descriptions.size()), nri_rects.data(), static_cast<uint32_t>(rectangles.size()));
	}

	void CommandList::set_graphics_shader(GraphicsShaderHandle shader_handle)
	{
		m_device.get_nri_core_interface().CmdSetPipeline(*m_nri_command_buffer, *m_device.get_nri_graphics_pipeline(shader_handle));
	}

	void CommandList::set_root_constants(const SetRootConstantsDescription& description)
	{
		nri::SetRootConstantsDesc nri_desc = {};
		nri_desc.rootConstantIndex = description.root_constant_index;
		nri_desc.data = description.data;
		nri_desc.size = description.size;
		nri_desc.offset = description.offset;

		m_device.get_nri_core_interface().CmdSetRootConstants(*m_nri_command_buffer, nri_desc);
	}

	void CommandList::set_root_buffer(const SetRootBufferDescription& description)
	{
		nri::SetRootDescriptorDesc nri_desc = {};
		nri_desc.rootDescriptorIndex = description.root_index;
		nri_desc.descriptor = m_device.get_nri_buffer_descriptor(description.buffer, description.usage);
		nri_desc.offset = description.offset;

		m_device.get_nri_core_interface().CmdSetRootDescriptor(*m_nri_command_buffer, nri_desc);
	}

	void CommandList::set_index_buffer(BufferHandle buffer_handle, uint64_t offset, IndexType index_type)
	{
		const nri::IndexType nri_index_type = index_type == IndexType::UINT16 ? nri::IndexType::UINT16 : nri::IndexType::UINT32;

		m_device.get_nri_core_interface().CmdSetIndexBuffer(*m_nri_command_buffer, *m_device.get_nri_buffer(buffer_handle), offset, nri_index_type);
	}

	void CommandList::set_viewports(std::span<const Viewport> viewports)
	{
		std::array<nri::Viewport, 8> nri_viewports;
		for (size_t viewport_index = 0; viewport_index < viewports.size(); ++viewport_index)
		{
			const Viewport& current_viewport = viewports[viewport_index];

			nri::Viewport& nri_viewport = nri_viewports[viewport_index];
			nri_viewport.x = current_viewport.rectangle.position.x;
			nri_viewport.y = current_viewport.rectangle.position.y;
			nri_viewport.width = current_viewport.rectangle.size.x;
			nri_viewport.height = current_viewport.rectangle.size.y;
			nri_viewport.depthMin = current_viewport.depth_min_max.x;
			nri_viewport.depthMax = current_viewport.depth_min_max.y;
			nri_viewport.originBottomLeft = false;
		}

		m_device.get_nri_core_interface().CmdSetViewports(*m_nri_command_buffer, nri_viewports.data(), static_cast<uint32_t>(viewports.size()));
	}

	void CommandList::set_scissors(std::span<const Vadon::Render::ScissorRectangle> scissor_rectangles)
	{
		std::array<nri::Rect, 8> nri_scissors;
		for (size_t rect_index = 0; rect_index < scissor_rectangles.size(); ++rect_index)
		{
			const Vadon::Render::ScissorRectangle& current_scissor = scissor_rectangles[rect_index];

			nri::Rect& nri_rect = nri_scissors[rect_index];
			nri_rect.x = static_cast<int16_t>(current_scissor.position.x);
			nri_rect.y = static_cast<int16_t>(current_scissor.position.y);
			nri_rect.width = static_cast<uint16_t>(current_scissor.size.x);
			nri_rect.height = static_cast<uint16_t>(current_scissor.size.y);
		}

		m_device.get_nri_core_interface().CmdSetScissors(*m_nri_command_buffer, nri_scissors.data(), static_cast<uint32_t>(scissor_rectangles.size()));
	}

	void CommandList::barrier(const BarrierDescription& description)
	{
		std::array<nri::BufferBarrierDesc, 16> nri_buffer_barriers;
		VADON_ASSERT(description.buffers.size() <= nri_buffer_barriers.size(), "Too many buffers!");

		for (size_t buffer_index = 0; buffer_index < description.buffers.size(); ++buffer_index)
		{
			const Vadon::Render::RHI::BufferBarrier& current_barrier = description.buffers[buffer_index];

			nri::BufferBarrierDesc& nri_barrier = nri_buffer_barriers[buffer_index];
			nri_barrier = {};

			nri_barrier.buffer = m_device.get_nri_buffer(current_barrier.buffer);
			nri_barrier.before = Device::to_nri_access_stage(current_barrier.before);
			nri_barrier.after = Device::to_nri_access_stage(current_barrier.after);
		}

		std::array<nri::TextureBarrierDesc, 16> nri_texture_barriers;
		VADON_ASSERT(description.textures.size() <= nri_texture_barriers.size(), "Too many textures!");

		for (size_t texture_index = 0; texture_index < description.textures.size(); ++texture_index)
		{
			const Vadon::Render::RHI::TextureBarrier& current_barrier = description.textures[texture_index];

			nri::TextureBarrierDesc& nri_barrier = nri_texture_barriers[texture_index];
			nri_barrier = {};

			nri_barrier.texture = m_device.get_nri_texture(current_barrier.texture);
			nri_barrier.before = Device::to_nri_access_layout_stage(current_barrier.before);
			nri_barrier.after = Device::to_nri_access_layout_stage(current_barrier.after);
			nri_barrier.mipOffset = current_barrier.mip_offset;
			nri_barrier.mipNum = current_barrier.mip_count;
			nri_barrier.layerOffset = current_barrier.layer_offset;
			nri_barrier.layerNum = current_barrier.layer_count;
			nri_barrier.planes = Device::get_nri_plane_bits(current_barrier.planes);
		}

		nri::BarrierDesc nri_desc = {};
		nri_desc.buffers = nri_buffer_barriers.data();
		nri_desc.bufferNum = static_cast<uint32_t>(description.buffers.size());
		nri_desc.textures = nri_texture_barriers.data();
		nri_desc.textureNum = static_cast<uint32_t>(description.textures.size());

		m_device.get_nri_core_interface().CmdBarrier(*m_nri_command_buffer, nri_desc);
	}

	void CommandList::draw(const DrawDescription& description)
	{
		nri::DrawDesc nri_desc = {};
		nri_desc.vertexNum = description.vertex_count;
		nri_desc.instanceNum = description.instance_count;
		nri_desc.baseVertex = description.base_vertex;
		nri_desc.baseInstance = description.base_instance;

		m_device.get_nri_core_interface().CmdDraw(*m_nri_command_buffer, nri_desc);
	}

	void CommandList::draw_indexed(const DrawIndexedDescription& description)
	{
		nri::DrawIndexedDesc nri_desc = {};
		nri_desc.indexNum = description.index_count;
		nri_desc.instanceNum = description.instance_count;
		nri_desc.baseIndex = description.base_index;
		nri_desc.baseVertex = description.base_vertex;
		nri_desc.baseInstance = description.base_instance;

		m_device.get_nri_core_interface().CmdDrawIndexed(*m_nri_command_buffer, nri_desc);
	}

	void CommandList::copy_streamed_data(StreamerHandle streamer, StreamerCopyBatch copy_batch)
	{
		m_device.get_nri_streamer_interface().CmdCopyStreamedData(*m_nri_command_buffer, m_device.get_nri_streamer(streamer), copy_batch);
	}
}