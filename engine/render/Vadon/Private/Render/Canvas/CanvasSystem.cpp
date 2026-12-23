#include <Vadon/Private/Render/Canvas/CanvasSystem.hpp>

#include <Vadon/Math/Vector/Rotate.hpp>

#include <Vadon/Render/Canvas/Context.hpp>

#include <Vadon/Render/Frame/Draw.hpp>

#include <Vadon/Render/RHI/RHISystem.hpp>
#include <Vadon/Render/RHI/Device/Device.hpp>

#include <Vadon/Render/Utilities/EmbeddedShader.hpp>
#include <Vadon/Render/Utilities/Projection.hpp>

#include <Vadon/Private/Render/Utilities/Matrix.hpp>
#include <Vadon/Private/Render/Utilities/Rectangle.hpp>
#include <Vadon/Private/Render/Utilities/Vector.hpp>

#include <Vadon/Private/Render/Canvas/Shader_VS.hpp>
#include <Vadon/Private/Render/Canvas/Shader_PS.hpp>

#include <Vadon/Utilities/Data/Alignment.hpp>

#include <algorithm>
#include <array>

namespace Vadon::Private::Render::Canvas
{
	namespace
	{
		struct alignas(16) CanvasRootConstants
		{
			uint32_t layer_buffer;
			uint32_t material_buffer;
			uint32_t default_sampler;
			uint32_t primitive_buffer;
			uint32_t primitive_base_offset;
			uint32_t _padding[3];
		};

		struct alignas(16) ShaderCanvasCamera
		{
			Matrix4 view_projection = Matrix4(1.0f);
			Matrix4 projection = Matrix4(1.0f); // Passing in projection without view for view-agnostic layers
		};

		struct alignas(16) ShaderCanvasLayer
		{
			Vector2 offset = Vadon::Render::Vector2_Zero;
			float scale = 1.0f;
			uint32_t flags = 0;
			// TODO: any other info?

			void initialize(const LayerData& data)
			{
				offset = data.info.transform.position;
				scale = data.info.transform.scale;
				flags = Vadon::Utilities::to_integral(data.info.flags);
				// TODO: other data?
			}
		};

		// Cap the layer count at the number we can store in a constant buffer
		constexpr size_t c_max_layer_data_count = 4096;

		// FIXME: make this dynamic? Or just cap the material count?
		constexpr size_t c_max_material_count = 8192;

		struct alignas(16) ShaderCanvasMaterial
		{
			// TODO: any other material data?
			struct alignas(16) SDF
			{
				uint32_t flags = 0;
				float edge_distance = 0.1f;
				float edge_width_factor = 0.7f;
				uint32_t _padding = 0;
			};

			SDF sdf;

			void initialize(const MaterialData& material)
			{
				sdf.edge_distance = material.sdf.edge_distance;
				sdf.edge_width_factor = material.sdf.edge_width_factor;
				sdf.flags = Vadon::Utilities::to_integral(material.sdf.flags);

				// TODO: other data?
			}
		};

		constexpr size_t c_primitive_offset_width = 24;

		constexpr int32_t get_primitive_index_count(PrimitiveType type)
		{
			switch (type)
			{
			case PrimitiveType::TRIANGLE:
				return 3;
			case PrimitiveType::RECTANGLE_FILL:
			case PrimitiveType::CIRCLE:
			case PrimitiveType::SPRITE:
				return 6;
			case PrimitiveType::RECTANGLE_OUTLINE:
				return 24;
			default:
				VADON_ERROR("Unrecognized primitive type!");
				break;
			}

			return 0;
		}

		constexpr uint32_t get_primitive_vertex_index(PrimitiveType type, int32_t index)
		{
			switch (type)
			{
			case PrimitiveType::TRIANGLE:
			{
				constexpr std::array<uint32_t, get_primitive_index_count(PrimitiveType::TRIANGLE)> c_triangle_indices{ 0, 1, 2 };
				return c_triangle_indices[index];
			}
			case PrimitiveType::RECTANGLE_FILL:
			case PrimitiveType::CIRCLE:
			case PrimitiveType::SPRITE:
			{
				constexpr std::array<uint32_t, get_primitive_index_count(PrimitiveType::RECTANGLE_FILL)> c_rect_indices{ 0, 1, 2, 1, 3, 2 };
				return c_rect_indices[index];
			}
			case PrimitiveType::RECTANGLE_OUTLINE:
			{
				constexpr std::array<uint32_t, get_primitive_index_count(PrimitiveType::RECTANGLE_OUTLINE)> c_rect_indices
				{
					0, 1, 4, 4, 1, 5, // Top
					0, 4, 2, 2, 4, 6, // Left
					1, 3, 7, 5, 1, 7, // Right
					6, 7, 2, 2, 7, 3 // Bottom
				};
				return c_rect_indices[index];
			}
			default:
				VADON_ERROR("Unrecognized primitive type!");
				break;
			}

			return 0;
		}

		PrimitiveHeader get_primitive_header(const ItemData& item, PrimitiveType type, MaterialHandle material, uint32_t (&textures)[3])
		{
			return PrimitiveInfo{ .type = type,
				.layer = item.info.layer.handle.index,
				.material = material.handle.index,
				.textures = { textures[0], textures[1], textures[2] }
			}.to_header();
		}
	}

	void CanvasSystem::FrameData::add_command(PrimitiveType primitive_type, const RenderState& render_state)
	{
		const int32_t index_count = get_primitive_index_count(primitive_type);

		if (primitive_batches.empty() == false)
		{
			FrameData::PrimitiveBatch& prev_batch = primitive_batches.back();
			if (prev_batch.render_state == render_state)
			{
				// Can just append to previous batch
				prev_batch.index_count += index_count;
				add_primitive_indices(primitive_type);
				return;
			}
		}

		// Add new batch
		FrameData::PrimitiveBatch& new_batch = primitive_batches.emplace_back();
		new_batch.index_count = index_count;
		new_batch.render_state = render_state;

		add_primitive_indices(primitive_type);
	}

	void CanvasSystem::FrameData::add_primitive_indices(PrimitiveType primitive_type)
	{
		const int32_t index_count = get_primitive_index_count(primitive_type);
		const uint32_t data_offset = static_cast<uint32_t>(primitive_data.size());

		// Add indices
		// Lower 24 bits used for byte offset, highest 8 bits used for vertex index
		// All indices will reference the same data offset
		for (int32_t current_index = 0; current_index < index_count; ++current_index)
		{
			// Add the vertex index for the primitive
			indices.push_back(data_offset | (get_primitive_vertex_index(primitive_type, current_index) << 24));
		}
	}

	LayerHandle CanvasSystem::create_layer(LayerInfo info)
	{
		LayerHandle new_layer_handle = m_layer_pool.add();

		LayerData& new_layer = m_layer_pool.get(new_layer_handle);
		new_layer.info = info;

		m_shared_data.add_dirty_layer(new_layer_handle);

		return new_layer_handle;
	}

	LayerInfo CanvasSystem::get_layer_info(LayerHandle layer_handle) const
	{
		const LayerData& layer = m_layer_pool.get(layer_handle);
		return layer.info;
	}

	void CanvasSystem::remove_layer(LayerHandle layer_handle)
	{
		VADON_ASSERT(layer_handle != m_default_layer, "Cannot remove default layer!");
		m_layer_pool.remove(layer_handle);
	}

	void CanvasSystem::set_layer_transform(LayerHandle layer_handle, const Transform& transform)
	{
		LayerData& layer = m_layer_pool.get(layer_handle);
		layer.info.transform = transform;

		m_shared_data.add_dirty_layer(layer_handle);
	}

	void CanvasSystem::set_layer_flags(LayerHandle layer_handle, LayerFlags flags)
	{
		LayerData& layer = m_layer_pool.get(layer_handle);
		layer.info.flags = flags;

		m_shared_data.add_dirty_layer(layer_handle);
	}

	ItemHandle CanvasSystem::create_item(ItemInfo info)
	{
		ItemHandle new_item_handle = m_item_pool.add();

		LayerHandle layer_handle = get_layer_or_default(info.layer);

		LayerData& layer = m_layer_pool.get(layer_handle);
		layer.add_item(new_item_handle);

		ItemData& new_item = m_item_pool.get(new_item_handle);
		new_item.info = info;

		return new_item_handle;
	}

	ItemInfo CanvasSystem::get_item_info(ItemHandle item_handle) const
	{
		const ItemData& item = m_item_pool.get(item_handle);
		return item.info;
	}

	void CanvasSystem::remove_item(ItemHandle item_handle)
	{
		const ItemData& item = m_item_pool.get(item_handle);

		LayerHandle layer_handle = get_layer_or_default(item.info.layer);

		// Remove from Layer
		LayerData& layer = m_layer_pool.get(layer_handle);
		layer.remove_item(item_handle);

		// TODO: any other cleanup?
		m_item_pool.remove(item_handle);
	}

	void CanvasSystem::set_item_layer(ItemHandle item_handle, LayerHandle layer_handle)
	{
		ItemData& item = m_item_pool.get(item_handle);

		LayerHandle prev_layer_handle = get_layer_or_default(item.info.layer);
		LayerHandle new_layer_handle = get_layer_or_default(layer_handle);

		if (prev_layer_handle == new_layer_handle)
		{
			// Nothing to do
			return;
		}

		// Remove from previous layer
		{
			LayerData& prev_layer = m_layer_pool.get(prev_layer_handle);
			prev_layer.remove_item(item_handle);
		}

		// Add to new layer
		{
			LayerData& new_layer = m_layer_pool.get(new_layer_handle);
			new_layer.add_item(item_handle);
		}
	}

	void CanvasSystem::set_item_visible(ItemHandle item_handle, bool visible)
	{
		ItemData& item = m_item_pool.get(item_handle);
		item.visible = visible;

		set_item_layer_dirty(item);
	}

	void CanvasSystem::set_item_transform(ItemHandle item_handle, const Transform& transform)
	{
		ItemData& item = m_item_pool.get(item_handle);
		item.info.transform = transform;
	}

	void CanvasSystem::set_item_z_order(ItemHandle item_handle, float z_order)
	{
		ItemData& item = m_item_pool.get(item_handle);
		item.info.z_order = z_order;

		set_item_layer_dirty(item);
	}

	CommandBuffer& CanvasSystem::get_item_command_buffer(ItemHandle item_handle)
	{
		ItemData& item = m_item_pool.get(item_handle);
		return item.command_buffer;
	}

	MaterialOverride& CanvasSystem::get_item_material_override(ItemHandle item_handle)
	{
		ItemData& item = m_item_pool.get(item_handle);
		return item.material_override;
	}

	MaterialHandle CanvasSystem::create_material(MaterialInfo info)
	{
		MaterialHandle new_material_handle = m_material_pool.add();

		MaterialData& new_material = m_material_pool.get(new_material_handle);
		new_material.info = info;

		m_shared_data.add_dirty_material(new_material_handle);

		return new_material_handle;
	}

	MaterialInfo CanvasSystem::get_material_info(MaterialHandle material_handle) const
	{
		return m_material_pool.get(material_handle).info;
	}

	void CanvasSystem::remove_material(MaterialHandle material_handle)
	{
		// TODO: any cleanup?
		m_material_pool.remove(material_handle);
	}

	void CanvasSystem::set_material_sdf(MaterialHandle material_handle, SDFParameters parameters)
	{
		MaterialData& material = m_material_pool.get(material_handle);
		material.sdf = parameters;

		m_shared_data.add_dirty_material(material_handle);
	}

	BatchHandle CanvasSystem::create_batch()
	{
		// TODO: anything else?
		return m_batch_pool.add();
	}

	void CanvasSystem::remove_batch(BatchHandle batch_handle)
	{
		// TODO: any cleanup?
		m_batch_pool.remove(batch_handle);
	}

	CommandBuffer& CanvasSystem::get_batch_command_buffer(BatchHandle batch_handle)
	{
		BatchData& batch_data = m_batch_pool.get(batch_handle);
		return batch_data.command_buffer;
	}

	void CanvasSystem::render(const RenderContext& context, Vadon::Render::CommandBuffer& command_buffer)
	{
		update_shared_data(command_buffer);
		update_frame_data(context);

		if (m_frame_data.primitive_batches.empty() == true)
		{
			// Nothing to do
			return;
		}

		// Gather parameters and begin render pass
		{
			std::array<Vadon::Render::RHI::TextureHandle, 8> canvas_targets = {};
			std::array<Vadon::Render::RHI::Viewport, 8> canvas_viewports = {};
			std::array<Vadon::Render::RHI::ScissorRectangle, 8> canvas_scissors = {};

			// FIXME: add this as constant to RHI API!
			const Vadon::Render::RHI::ScissorRectangle max_scissor = { .position = {0, 0}, .size{ 32767, 32767 } };
			for (size_t viewport_index = 0; viewport_index < context.viewports.size(); ++viewport_index)
			{
				canvas_targets[viewport_index] = context.viewports[viewport_index].target;
				canvas_viewports[viewport_index] = context.viewports[viewport_index].viewport_params;
				canvas_scissors[viewport_index] = max_scissor; // FIXME: for now we just set a scissor which doesn't clip anything
			}

			Vadon::Render::RHI::BufferHandle input_buffers[] = {
				m_shared_data.layers_cbuffer,
				m_shared_data.materials_buffer
			};

			Vadon::Render::RenderPassCommand render_pass_command = {};
			render_pass_command.input_buffers = input_buffers;
			render_pass_command.targets = std::span<Vadon::Render::RHI::TextureHandle>(canvas_targets.data(), context.viewports.size());

			command_buffer.begin_render_pass(render_pass_command);

			command_buffer.set_viewports(std::span<Vadon::Render::RHI::Viewport>(canvas_viewports.data(), context.viewports.size()));
			command_buffer.set_scissors(std::span<Vadon::Render::RHI::ScissorRectangle>(canvas_scissors.data(), context.viewports.size()));
		}

		Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

		// Prepare root constants
		Vadon::Render::CommandDataHandle root_constants_handle;
		{
			CanvasRootConstants root_constants = {};

			// FIXME: we are requesting the indices directly from the device
			// Instead, we should use a system which maps this when the command buffer is being dispatched
			// so we can keep using handles until the last possible moment
			root_constants.layer_buffer = rhi_device.get_buffer_heap_index(m_shared_data.layers_cbuffer, Vadon::Render::RHI::BufferUsage::CONSTANT);
			root_constants.material_buffer = rhi_device.get_buffer_heap_index(m_shared_data.materials_buffer, Vadon::Render::RHI::BufferUsage::SHADER_RESOURCE);
			root_constants.default_sampler = rhi_device.get_sampler_heap_index(m_default_sampler);
			root_constants.primitive_buffer = rhi_device.get_buffer_heap_index(m_frame_data.streamed_primitives.buffer, Vadon::Render::RHI::BufferUsage::SHADER_RESOURCE);
			root_constants.primitive_base_offset = static_cast<uint32_t>(m_frame_data.streamed_primitives.offset);

			root_constants_handle = command_buffer.allocate_data(&root_constants, sizeof(CanvasRootConstants));
		}

		// Set the view-projection cbuffer
		{
			Vadon::Render::RHI::SetRootBufferDescription view_buffer_desc = {};
			view_buffer_desc.buffer = rhi_device.get_streamer_constant_buffer(m_streamer);
			view_buffer_desc.root_index = 0;
			view_buffer_desc.usage = Vadon::Render::RHI::BufferUsage::CONSTANT;
			view_buffer_desc.offset = m_frame_data.streamed_camera_offset;

			command_buffer.set_root_buffer(view_buffer_desc);
		}

		Vadon::Render::RHI::GraphicsShaderHandle shader_handle = m_default_shader;
		RenderState last_render_state{
			.alpha_blend = false
		};

		Vadon::Render::DrawIndexBuffer index_buffer;
		index_buffer.buffer = m_frame_data.streamed_primitives.buffer;
		index_buffer.offset = m_frame_data.streamed_primitives.offset + m_frame_data.primitive_data.size();
		index_buffer.type = Vadon::Render::RHI::IndexType::UINT32;

		uint32_t index_offset = 0;
		for (const FrameData::PrimitiveBatch& current_batch : m_frame_data.primitive_batches)
		{
			if (current_batch.render_state != last_render_state)
			{
				// Apply the render state
				// TODO: have a more flexible way to select shader
				shader_handle = current_batch.render_state.alpha_blend ? m_default_with_transparency_shader : m_default_shader;
				last_render_state = current_batch.render_state;
			}

			// Draw the batch
			const Vadon::Render::DrawCommand current_draw_command{
				.vertex_count = 0,
				.index_count = current_batch.index_count,
				.instance_count = 1,
				.base_index = index_offset,
				.base_vertex = 0,
				.base_instance = 0,
				.shader = shader_handle,
				.vertex_buffer = Vadon::Render::RHI::BufferHandle{},
				.index_buffer = index_buffer,
				.root_constants = root_constants_handle
			};

			command_buffer.draw_command(current_draw_command);

			// Update index offset
			index_offset += current_batch.index_count;
		}

		command_buffer.end_render_pass();

		command_buffer.end_streamer_frame(m_streamer);
	}

	bool CanvasSystem::initialize()
	{
		Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();
		const Vadon::Render::RHI::DeviceDescription device_desc = rhi_device.get_description();

		// Create shaders
		{
			Vadon::Render::RHI::ShaderStageDescription shader_stages[2] = {};

			// FIXME: this is a bit hacky, ideally we shouldn't need to check!
			// Instead, have a "null entry"?
			if(device_desc.graphics_api != Vadon::Render::RHI::GraphicsAPI::NULL_API)
			{
				{
					const Vadon::Render::EmbeddedShaderData vs_data = VADON_GET_EMBEDDED_SHADER_DATA(ShaderVS);
					const size_t vs_index = vs_data.get_shader_index(Vadon::Render::RHI::DeviceDescription::get_graphics_api_name(device_desc.graphics_api));
					VADON_ASSERT(vs_index != size_t(-1), "Shader not compiled!");

					shader_stages[0].stage = Vadon::Render::RHI::PipelineStageFlags::VERTEX_SHADER;
					shader_stages[0].bytecode = std::span<const char>(vs_data.shader_data + vs_data.get_shader_data_offset(vs_index), vs_data.shader_data_sizes[vs_index]);
				}

				{
					const Vadon::Render::EmbeddedShaderData ps_data = VADON_GET_EMBEDDED_SHADER_DATA(ShaderPS);
					const size_t ps_index = ps_data.get_shader_index(Vadon::Render::RHI::DeviceDescription::get_graphics_api_name(device_desc.graphics_api));
					VADON_ASSERT(ps_index != size_t(-1), "Shader not compiled!");

					shader_stages[1].stage = Vadon::Render::RHI::PipelineStageFlags::PIXEL_SHADER;
					shader_stages[1].bytecode = std::span<const char>(ps_data.shader_data + ps_data.get_shader_data_offset(ps_index), ps_data.shader_data_sizes[ps_index]);
				}
			}

			// FIXME: get RT info from config?
			Vadon::Render::RHI::ShaderRenderTargetInfo shader_rts[] = {
				{
					.format = Vadon::Render::RHI::Format::RGBA8_UNORM,
					.write_mask = Vadon::Render::RHI::BlendColorWriteMask::COLOR_RGBA
				}
			};

			// First create default shader
			Vadon::Render::RHI::GraphicsShaderDescription shader_desc = {};
			shader_desc.stages = shader_stages;
			shader_desc.input_assembly.topology = Vadon::Render::RHI::Topology::TRIANGLE_LIST;
			shader_desc.output_merger.render_targets = shader_rts;
			shader_desc.rasterizer.fill_mode = Vadon::Render::RHI::RasterizerFillMode::SOLID;

			m_default_shader = rhi_device.create_graphics_shader(shader_desc);
			if (m_default_shader.is_valid() == false)
			{
				log_error("Canvas system: failed to create default shader!\n");
				return false;
			}

			Vadon::Render::RHI::ShaderRenderTargetInfo& rt_info = shader_rts[0];
			rt_info.color_blend = { Vadon::Render::RHI::BlendFactor::SRC_ALPHA, Vadon::Render::RHI::BlendFactor::ONE_MINUS_SRC_ALPHA, Vadon::Render::RHI::BlendOperation::ADD };
			rt_info.blend_enabled = true;

			m_default_with_transparency_shader = rhi_device.create_graphics_shader(shader_desc);
			if (m_default_with_transparency_shader.is_valid() == false)
			{
				log_error("Canvas system: failed to create default shader!\n");
				return false;
			}
		}

		{
			Vadon::Render::RHI::StreamerDescription streamer_desc = {};
			streamer_desc.constant_buffer_size = static_cast<uint32_t>(Vadon::Utilities::align_up(sizeof(ShaderCanvasCamera), 256) * 4); // FIXME: get alignment requirement from device!
			streamer_desc.dynamic_buffer_description.usage = Vadon::Render::RHI::BufferUsage::INDEX | Vadon::Render::RHI::BufferUsage::SHADER_RESOURCE | Vadon::Render::RHI::BufferUsage::BYTE_ADDRESS;
			streamer_desc.queued_frames = 3;

			m_streamer = rhi_device.create_streamer(streamer_desc);
		}

		{
			constexpr size_t c_layers_cbuffer_size = Vadon::Utilities::align_up(c_max_layer_data_count * sizeof(ShaderCanvasLayer), 256); // FIXME: get alignment requirement from device!

			Vadon::Render::RHI::BufferDescription layer_buffer_desc = {};			
			layer_buffer_desc.usage = Vadon::Render::RHI::BufferUsage::CONSTANT;
			layer_buffer_desc.size = c_layers_cbuffer_size;

			m_shared_data.layers_cbuffer = rhi_device.create_buffer(layer_buffer_desc);
		}

		{
			Vadon::Render::RHI::BufferDescription material_buffer_desc = {};
			material_buffer_desc.usage = Vadon::Render::RHI::BufferUsage::SHADER_RESOURCE | Vadon::Render::RHI::BufferUsage::STRUCTURED;
			material_buffer_desc.size = 1024 * sizeof(ShaderCanvasMaterial);
			material_buffer_desc.structure_byte_stride = sizeof(ShaderCanvasMaterial);

			m_shared_data.materials_buffer = rhi_device.create_buffer(material_buffer_desc);
		}

		// Create default texture
		{
			Vadon::Render::RHI::TextureDescription default_texture_desc;
			default_texture_desc.type = Vadon::Render::RHI::TextureType::TEXTURE_2D;
			default_texture_desc.format = Vadon::Render::RHI::Format::RGBA32_SFLOAT;
			default_texture_desc.usage = Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE;
			default_texture_desc.width = 1;
			default_texture_desc.height = 1;
			default_texture_desc.depth = 1;
			default_texture_desc.mip_count = 1;
			default_texture_desc.layer_count = 1;
			default_texture_desc.sample_count = 1;

			m_fallback_texture = rhi_device.create_texture(default_texture_desc);
			if (m_fallback_texture.is_valid() == false)
			{
				log_error("Canvas system: failed to create default texture!\n");
				return false;
			}
		}

		{
			constexpr Render::Vector4 c_placeholder_data{ 1.0f, 1.0f, 1.0f, 1.0f };

			Vadon::Render::RHI::TextureSubresourceUploadDescription fallback_texture_subresource = {};
			fallback_texture_subresource.data = &c_placeholder_data;
			fallback_texture_subresource.row_pitch = sizeof(Render::Vector4);
			fallback_texture_subresource.slice_pitch = fallback_texture_subresource.row_pitch;
			fallback_texture_subresource.slice_count = 1;

			Vadon::Render::RHI::TextureUploadDescription fallback_texture_upload = {};
			fallback_texture_upload.subresources = { &fallback_texture_subresource, 1 };
			fallback_texture_upload.texture = m_fallback_texture;
			fallback_texture_upload.after = { Vadon::Render::RHI::AccessFlags::SHADER_RESOURCE, Vadon::Render::RHI::ResourceLayout::SHADER_RESOURCE };

			rhi_device.upload_resource_data(rhi_device.get_queue(Vadon::Render::RHI::QueueType::GRAPHICS, 0), {}, {&fallback_texture_upload, 1});
		}

		// Prepare sampler
		{
			Vadon::Render::RHI::SamplerDescription sampler_description = {};
			sampler_description.filters.min = Vadon::Render::RHI::SamplerFilter::LINEAR;
			sampler_description.filters.mag = Vadon::Render::RHI::SamplerFilter::LINEAR;
			sampler_description.filters.mip = Vadon::Render::RHI::SamplerFilter::LINEAR;

			m_default_sampler = rhi_device.create_sampler(sampler_description);
		}

		// Add default material
		{
			MaterialInfo default_material_info
			{
				.name = "_DefaultMaterial"
			};

			m_default_material = create_material(default_material_info);
			// TODO: set SDF?
			// TODO2: default text material?
		}

		// Create default layer
		m_default_layer = create_layer(LayerInfo{});

		return true;
	}

	void CanvasSystem::shutdown()
	{
		// TODO!
	}

	void CanvasSystem::update_shared_data(Vadon::Render::CommandBuffer& command_buffer)
	{
		// FIXME: use an event queue system instead?
		if (m_shared_data.needs_update() == false)
		{
			return;
		}

		std::vector<Vadon::Render::RHI::BufferHandle> dest_buffers;

		if (m_shared_data.dirty_materials.empty() == false)
		{
			dest_buffers.push_back(m_shared_data.materials_buffer);
		}

		if (m_shared_data.dirty_layers.empty() == false)
		{
			dest_buffers.push_back(m_shared_data.layers_cbuffer);
		}

		Vadon::Render::CopyPassCommand pass_command = {};
		pass_command.destination_buffers = dest_buffers;

		command_buffer.begin_copy_pass(pass_command);

		Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();
		const Vadon::Render::RHI::StreamerCopyBatch copy_batch = rhi_device.begin_streamer_copy_batch(m_streamer);

		update_layers(copy_batch);
		update_materials(copy_batch);

		command_buffer.copy_streamed_data(m_streamer, copy_batch);

		command_buffer.end_copy_pass();
	}

	void CanvasSystem::update_frame_data(const RenderContext& context)
	{
		// Reset frame buffers
		m_frame_data.clear();

		constexpr static auto parse_batch_command = +[](CanvasSystem& canvas_system, Vadon::Render::RHI::Device& rhi_device, const ItemData& item_data, const Transform& transform, CommandBuffer::CommandType command_type, CommandBuffer::DataVector::const_iterator& data_it) {
			// NOTE: this switch excludes batch draws, i.e we don't allow nested batch draws (prevents recursion)
			
			// FIXME: transforms are currently computed on CPU
			// Could shift all of this work to GPU?
			// Either we generate primitives at final position, or we can make it so we only upload the variable data (either transform or primitives)

			uint32_t texture_indices[3] = {}; // FIXME: allow for additional textures?
			switch (command_type)
			{
			case CommandBuffer::CommandType::TRIANGLE:
			{
				const Vadon::Render::Canvas::Triangle& src_triangle = *reinterpret_cast<const Vadon::Render::Canvas::Triangle*>(std::to_address(data_it));

				// Add command
				canvas_system.m_frame_data.add_command(PrimitiveType::TRIANGLE, src_triangle.render_state);

				const Vadon::Render::RHI::TextureHandle texture_handle = src_triangle.texture.is_valid() ? src_triangle.texture : canvas_system.get_fallback_texture();
				texture_indices[0] = rhi_device.get_texture_heap_index(texture_handle, Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE);

				const PrimitiveHeader header = get_primitive_header(item_data, PrimitiveType::TRIANGLE, src_triangle.material, texture_indices);

				TrianglePrimitiveData* dst_triangle = canvas_system.m_frame_data.allocate_primitive<TrianglePrimitiveData>(header);

				// Fixup info, apply transform
				for (size_t vertex = 0; vertex < 3; ++vertex)
				{
					const Vadon::Render::Canvas::TriangleVertex& src_vertex = src_triangle.points[vertex];
					PrimitiveVertex& dst_vertex = dst_triangle->points[vertex];

					dst_vertex.position = (Vadon::Math::Vector::rotate(src_vertex.position, transform.rotation) * transform.scale) + transform.position;
					dst_vertex.uv = src_vertex.uv;
				}

				dst_triangle->color = Vadon::Math::Vector3u{
					src_triangle.points[0].color.value,
					src_triangle.points[1].color.value,
					src_triangle.points[2].color.value,
				};

				data_it += sizeof(Vadon::Render::Canvas::Triangle);
			}
			break;
			case CommandBuffer::CommandType::RECTANGLE:
			{
				const Vadon::Render::Canvas::Rectangle& src_rectangle = *reinterpret_cast<const Vadon::Render::Canvas::Rectangle*>(std::to_address(data_it));

				const PrimitiveType rectangle_type = src_rectangle.filled ? PrimitiveType::RECTANGLE_FILL : PrimitiveType::RECTANGLE_OUTLINE;

				texture_indices[0] = rhi_device.get_texture_heap_index(canvas_system.get_fallback_texture(), Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE);

				// Add command
				canvas_system.m_frame_data.add_command(rectangle_type, src_rectangle.render_state);

				const PrimitiveHeader header = get_primitive_header(item_data, rectangle_type, src_rectangle.material, texture_indices);

				RectanglePrimitiveData* dst_rectangle = canvas_system.m_frame_data.allocate_primitive<RectanglePrimitiveData>(header);
				dst_rectangle->dimensions.position = (Vadon::Math::Vector::rotate(src_rectangle.dimensions.position, transform.rotation) * transform.scale) + transform.position;
				dst_rectangle->rotation = src_rectangle.rotation + transform.rotation;
				dst_rectangle->dimensions.size = src_rectangle.dimensions.size * transform.scale;
				dst_rectangle->thickness = src_rectangle.thickness;
				dst_rectangle->color = src_rectangle.color.value;

				data_it += sizeof(Vadon::Render::Canvas::Rectangle);
			}
			break;
			case CommandBuffer::CommandType::CIRCLE:
			{
				const Vadon::Render::Canvas::Circle& src_circle = *reinterpret_cast<const Vadon::Render::Canvas::Circle*>(std::to_address(data_it));

				// Add command
				canvas_system.m_frame_data.add_command(PrimitiveType::CIRCLE, src_circle.render_state);

				texture_indices[0] = rhi_device.get_texture_heap_index(canvas_system.get_fallback_texture(), Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE);

				const PrimitiveHeader header = get_primitive_header(item_data, PrimitiveType::CIRCLE, src_circle.material, texture_indices);

				CirclePrimitiveData* dst_circle = canvas_system.m_frame_data.allocate_primitive<CirclePrimitiveData>(header);

				dst_circle->position = (src_circle.position * transform.scale) + transform.position;
				dst_circle->radius = src_circle.radius * transform.scale;
				dst_circle->uv_dimensions.position = src_circle.uv_dimensions.position;
				dst_circle->uv_dimensions.size = src_circle.uv_dimensions.size;
				dst_circle->color = src_circle.color.value;

				data_it += sizeof(Vadon::Render::Canvas::Circle);
			}
			break;
			case CommandBuffer::CommandType::SPRITE:
			{
				const Vadon::Render::Canvas::Sprite& src_sprite = *reinterpret_cast<const Vadon::Render::Canvas::Sprite*>(std::to_address(data_it));

				// Add command
				canvas_system.m_frame_data.add_command(PrimitiveType::SPRITE, src_sprite.render_state);

				const Vadon::Render::RHI::TextureHandle texture_handle = src_sprite.texture.is_valid() ? src_sprite.texture : canvas_system.get_fallback_texture();
				texture_indices[0] = rhi_device.get_texture_heap_index(texture_handle, Vadon::Render::RHI::TextureUsage::SHADER_RESOURCE);

				const PrimitiveHeader header = get_primitive_header(item_data, PrimitiveType::SPRITE, src_sprite.material, texture_indices);

				SpritePrimitiveData* dst_sprite = canvas_system.m_frame_data.allocate_primitive<SpritePrimitiveData>(header);

				dst_sprite->dimensions.position = (Vadon::Math::Vector::rotate(src_sprite.dimensions.position, transform.rotation) * transform.scale) + transform.position;
				dst_sprite->rotation = src_sprite.rotation + transform.rotation;
				dst_sprite->dimensions.size = src_sprite.dimensions.size * transform.scale;
				dst_sprite->uv_dimensions.position = src_sprite.uv_dimensions.position;
				dst_sprite->uv_dimensions.size = src_sprite.uv_dimensions.size;
				dst_sprite->color = src_sprite.color.value;

				data_it += sizeof(Vadon::Render::Canvas::Sprite);
			}
			break;
			}
		};

		constexpr static auto draw_batch = +[](CanvasSystem& canvas_system, Vadon::Render::RHI::Device& rhi_device, const ItemData& item_data, const BatchDrawCommand& batch_draw, const BatchData& batch_data)
			{
				const Transform batch_transform = Transform::combine(item_data.info.transform, batch_draw.transform);
				auto command_it = batch_data.command_buffer.get_data().begin();
				const auto end_it = batch_data.command_buffer.get_data().end();
				command_it += batch_draw.range.offset;

				int32_t command_count = 0;
				while ((command_it != end_it) && (command_count < batch_draw.range.count))
				{
					const char* data_ptr = std::to_address(command_it);
					const CommandBuffer::CommandType current_command_type = Vadon::Utilities::to_enum<CommandBuffer::CommandType>(*data_ptr);

					command_it += sizeof(CommandBuffer::CommandType);
					parse_batch_command(canvas_system, rhi_device, item_data, batch_transform, current_command_type, command_it);
					++command_count;
				}
			};

		Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

		// Gather frame data
		PrimitiveInfo primitive_info;
		// FIXME: some kind of ordering for layers? Or assume provided order is intended?
		for (LayerHandle layer_handle : context.layers)
		{
			LayerData& current_layer_data = m_layer_pool.get(layer_handle);
			update_layer_items(current_layer_data);

			// FIXME: should sort primitives based on layer and Z order, for now just do them in whatever order they are in
			for (size_t current_item_index = 0; current_item_index < current_layer_data.visible_count; ++current_item_index)
			{
				const ItemData& current_item_data = m_item_pool.get(current_layer_data.items[current_item_index]);
				const CommandBuffer::DataVector& command_buffer_data = current_item_data.command_buffer.get_data();
				if (command_buffer_data.empty() == true)
				{
					continue;
				}
				
				for(auto command_buffer_it = command_buffer_data.begin(); command_buffer_it != command_buffer_data.end();)
				{
					const char* data_ptr = std::to_address(command_buffer_it);
					const CommandBuffer::CommandType current_command_type = Vadon::Utilities::to_enum<CommandBuffer::CommandType>(*data_ptr);
					command_buffer_it += sizeof(CommandBuffer::CommandType); // Advance iterator to the command data
					switch (current_command_type)
					{
					case CommandBuffer::CommandType::BATCH:
					{
						const BatchDrawCommand* batch_draw = reinterpret_cast<const BatchDrawCommand*>(std::to_address(command_buffer_it));
						const BatchData& batch_data = m_batch_pool.get(batch_draw->batch);
						draw_batch(*this, rhi_device, current_item_data, *batch_draw, batch_data);

						command_buffer_it += sizeof(BatchDrawCommand);
					}
					break;
					default:
					{
						parse_batch_command(*this, rhi_device, current_item_data, current_item_data.info.transform, current_command_type, command_buffer_it);
					}
					break;
					}
				}
			}
		}

		// All frame data gathered, update buffers
		buffer_frame_data(context);
	}

	void CanvasSystem::update_layers(Vadon::Render::RHI::StreamerCopyBatch copy_batch)
	{
		if (m_shared_data.dirty_layers.empty() == true)
		{
			// Nothing to do
			return;
		}

		Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

		ShaderCanvasLayer canvas_layer_data;
		for (LayerHandle layer_handle : m_shared_data.dirty_layers)
		{
			const LayerData& dirty_layer = m_layer_pool.get(layer_handle);
			canvas_layer_data.initialize(dirty_layer);

			Vadon::Render::RHI::DataBatch layer_data_batch = { &canvas_layer_data, sizeof(ShaderCanvasLayer) };

			Vadon::Render::RHI::StreamBufferDataDescription stream_buffer_desc = {};
			stream_buffer_desc.batches = std::span<Vadon::Render::RHI::DataBatch>(&layer_data_batch, 1);
			stream_buffer_desc.copy_batch = copy_batch;
			stream_buffer_desc.alignment = 256; // FIXME: get alignment requirement from device!
			stream_buffer_desc.destination_buffer = m_shared_data.layers_cbuffer;
			stream_buffer_desc.destination_offset = layer_handle.handle.index * sizeof(ShaderCanvasLayer);

			rhi_device.stream_buffer_data(m_streamer, stream_buffer_desc);
		}

		m_shared_data.dirty_layers.clear();
	}

	void CanvasSystem::update_materials(Vadon::Render::RHI::StreamerCopyBatch copy_batch)
	{
		if (m_shared_data.dirty_materials.empty() == true)
		{
			// Nothing to do
			return;
		}

		Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();

		ShaderCanvasMaterial canvas_material;
		for (MaterialHandle material_handle : m_shared_data.dirty_materials)
		{
			const MaterialData& dirty_material = m_material_pool.get(material_handle);
			canvas_material.initialize(dirty_material);

			Vadon::Render::RHI::DataBatch material_data_batch = { &canvas_material, sizeof(ShaderCanvasMaterial) };

			Vadon::Render::RHI::StreamBufferDataDescription stream_buffer_desc = {};
			stream_buffer_desc.batches = std::span<Vadon::Render::RHI::DataBatch>(&material_data_batch, 1);
			stream_buffer_desc.copy_batch = copy_batch;
			stream_buffer_desc.alignment = 16; // TODO: compute alignment from data type?
			stream_buffer_desc.destination_buffer = m_shared_data.materials_buffer;
			stream_buffer_desc.destination_offset = material_handle.handle.index * sizeof(ShaderCanvasMaterial);

			rhi_device.stream_buffer_data(m_streamer, stream_buffer_desc);
		}

		m_shared_data.dirty_materials.clear();
	}

	void CanvasSystem::buffer_frame_data(const RenderContext& context)
	{
		// FIXME: we are accessing the streamer directly here!
		// Need to find a way to delegate streaming to the command buffer, then
		// resolve the buffer references when the draw command is dispatched (e.g create an "alias" buffer object)
		Vadon::Render::RHI::Device& rhi_device = m_engine_core.get_system<Vadon::Render::RHI::RHISystem>().get_device();
		{
			ShaderCanvasCamera camera = {};
			constexpr Vector2 c_projection_near_far = { -100.0f, 100.0f };

			const Vector2 bottom_left = -(context.camera.view_rectangle.size * 0.5f);
			const Vector2 top_right = context.camera.view_rectangle.size * 0.5f;

			camera.projection = Vadon::Render::create_directx_orthographic_projection_matrix(bottom_left.x, top_right.x, bottom_left.y, top_right.y, c_projection_near_far.x, c_projection_near_far.y, Vadon::Render::CoordinateSystem::RIGHT_HAND);
			{
				const Matrix4 view = {
					context.camera.zoom, 0, 0, -context.camera.view_rectangle.position.x * context.camera.zoom,
					0, context.camera.zoom, 0, -context.camera.view_rectangle.position.y * context.camera.zoom,
					0, 0, 1, 0,
					0, 0, 0, 1
				};

				camera.view_projection = view * camera.projection;
			}

			m_frame_data.streamed_camera_offset = rhi_device.stream_constant_data(m_streamer, &camera, static_cast<uint32_t>(sizeof(ShaderCanvasCamera)));
		}

		Vadon::Render::RHI::DataBatch primitive_data_batches[2] = {};
		primitive_data_batches[0] = Vadon::Render::RHI::DataBatch{ m_frame_data.primitive_data.data(), m_frame_data.primitive_data.size() };
		primitive_data_batches[1] = Vadon::Render::RHI::DataBatch{ m_frame_data.indices.data(), m_frame_data.indices.size() * sizeof(uint32_t) };

		Vadon::Render::RHI::StreamBufferDataDescription stream_buffer_command = {};
		stream_buffer_command.batches = primitive_data_batches;
		stream_buffer_command.alignment = 4;

		m_frame_data.streamed_primitives = rhi_device.stream_buffer_data(m_streamer, stream_buffer_command);
	}

	void CanvasSystem::set_item_layer_dirty(const ItemData& item)
	{
		if (item.info.layer.is_valid() == true)
		{
			LayerData& layer = m_layer_pool.get(item.info.layer);
			layer.set_items_dirty();
		}
	}

	void CanvasSystem::update_layer_items(LayerData& layer)
	{
		if (layer.items_dirty == false)
		{
			return;
		}

		layer.items_dirty = false;

		std::sort(layer.items.begin(), layer.items.end(),
			[this](ItemHandle lhs, ItemHandle rhs)
			{
				const ItemData& left_item = m_item_pool.get(lhs);
				const ItemData& right_item = m_item_pool.get(rhs);

				if ((left_item.visible == true) && (right_item.visible == false))
				{
					return true;
				}
				else if ((left_item.visible == false) && (right_item.visible == true))
				{
					return false;
				}

				return left_item.info.z_order < right_item.info.z_order;
			}
		);

		layer.visible_count = 0;
		for (ItemHandle current_item_handle : layer.items)
		{
			const ItemData& current_item = m_item_pool.get(current_item_handle);
			if (current_item.visible == false)
			{
				break;
			}
			++layer.visible_count;
		}
	}

	LayerHandle CanvasSystem::get_layer_or_default(LayerHandle layer_handle) const
	{
		return layer_handle.is_valid() ? layer_handle : get_default_layer();
	}
}