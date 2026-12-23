#ifndef VADON_PRIVATE_RENDER_CANVAS_CANVASSYSTEM_HPP
#define VADON_PRIVATE_RENDER_CANVAS_CANVASSYSTEM_HPP
#include <Vadon/Render/Canvas/CanvasSystem.hpp>

#include <Vadon/Private/Render/Canvas/Batch.hpp>
#include <Vadon/Private/Render/Canvas/Context.hpp>
#include <Vadon/Private/Render/Canvas/Item.hpp>
#include <Vadon/Private/Render/Canvas/Layer.hpp>
#include <Vadon/Private/Render/Canvas/Material.hpp>
#include <Vadon/Private/Render/Canvas/Primitive.hpp>
#include <Vadon/Private/Render/Canvas/Transform.hpp>

#include <Vadon/Render/Frame/CommandBuffer.hpp>

#include <Vadon/Render/RHI/Device/Streamer.hpp>
#include <Vadon/Render/RHI/Resource/Sampler.hpp>
#include <Vadon/Render/RHI/Resource/Shader.hpp>

#include <Vadon/Utilities/Container/ObjectPool/Pool.hpp>

namespace Vadon::Private::Render
{
	class RenderSystem;
}

namespace Vadon::Private::Render::Canvas
{
	class CanvasSystem : public Vadon::Render::Canvas::CanvasSystem
	{
	public:
		LayerHandle create_layer(LayerInfo info) override;
		bool is_layer_valid(LayerHandle layer_handle) const override { return m_layer_pool.is_handle_valid(layer_handle); }
		LayerInfo get_layer_info(LayerHandle layer_handle) const override;
		void remove_layer(LayerHandle layer_handle) override;

		LayerHandle get_default_layer() const override { return m_default_layer; }

		void set_layer_transform(LayerHandle layer_handle, const Transform& transform) override;
		void set_layer_flags(LayerHandle layer_handle, LayerFlags flags) override;

		ItemHandle create_item(ItemInfo info) override;
		bool is_item_valid(ItemHandle item_handle) const override { return m_item_pool.is_handle_valid(item_handle); }
		ItemInfo get_item_info(ItemHandle item_handle) const override;
		void remove_item(ItemHandle item_handle) override;

		void set_item_layer(ItemHandle item_handle, LayerHandle layer_handle) override;
		void set_item_visible(ItemHandle item_handle, bool visible) override;
		void set_item_transform(ItemHandle item_handle, const Transform& transform) override;
		void set_item_z_order(ItemHandle item_handle, float z_order) override;

		CommandBuffer& get_item_command_buffer(ItemHandle item_handle) override;
		MaterialOverride& get_item_material_override(ItemHandle item_handle) override;

		MaterialHandle create_material(MaterialInfo info) override;
		bool is_material_valid(MaterialHandle material_handle) const override { return m_material_pool.is_handle_valid(material_handle); }
		MaterialInfo get_material_info(MaterialHandle material_handle) const override;
		void remove_material(MaterialHandle material_handle) override;

		void set_material_sdf(MaterialHandle material_handle, SDFParameters parameters) override;

		BatchHandle create_batch() override;
		bool is_batch_valid(BatchHandle batch_handle) const override { return m_batch_pool.is_handle_valid(batch_handle); }
		void remove_batch(BatchHandle batch_handle) override;

		CommandBuffer& get_batch_command_buffer(BatchHandle batch_handle);

		void render(const RenderContext& context, Vadon::Render::CommandBuffer& command_buffer) override;

		Vadon::Render::RHI::TextureHandle get_fallback_texture() const { return m_fallback_texture; }
	protected:
		CanvasSystem(Vadon::Core::EngineCoreInterface& core)
			: Vadon::Render::Canvas::CanvasSystem(core)
		{}

		bool initialize();
		void shutdown();

		void update_shared_data(Vadon::Render::CommandBuffer& command_buffer);
		void update_frame_data(const RenderContext& context);

		void update_layers(Vadon::Render::RHI::StreamerCopyBatch copy_batch);
		void update_materials(Vadon::Render::RHI::StreamerCopyBatch copy_batch);
		void buffer_frame_data(const RenderContext& context);

		void set_item_layer_dirty(const ItemData& item);
		void update_layer_items(LayerData& layer);

		LayerHandle get_layer_or_default(LayerHandle layer_handle) const;

		// Data shared across render passes (layers, materials, etc.)
		struct SharedData
		{
			// FIXME: merge updates if they are within a contiguous range?
			std::vector<LayerHandle> dirty_layers;
			std::vector<MaterialHandle> dirty_materials;

			Vadon::Render::RHI::BufferHandle layers_cbuffer;
			Vadon::Render::RHI::BufferHandle materials_buffer;

			void add_dirty_layer(LayerHandle layer) { dirty_layers.push_back(layer); }
			void add_dirty_material(MaterialHandle material) { dirty_materials.push_back(material); }

			bool needs_update() const
			{
				return (dirty_layers.empty() == false) || (dirty_materials.empty() == false);
			}

			void clear()
			{
				dirty_layers.clear();
				dirty_materials.clear();
			}
		};

		// Per-frame data (i.e update for every rendered pass)
		struct FrameData
		{
			struct PrimitiveBatch
			{
				uint32_t index_count = 0;
				RenderState render_state;
			};

			std::vector<char> primitive_data;
			std::vector<uint32_t> indices;

			std::vector<PrimitiveBatch> primitive_batches;

			uint64_t streamed_camera_offset;
			Vadon::Render::RHI::BufferOffset streamed_primitives;

			bool is_valid() const { return primitive_batches.empty() == false; }

			void clear()
			{
				primitive_data.clear();
				indices.clear();

				primitive_batches.clear();

				streamed_camera_offset = 0;
				streamed_primitives = Vadon::Render::RHI::BufferOffset{};
			}

			void add_command(PrimitiveType primitive_type, const RenderState& render_state);
			void add_primitive_indices(PrimitiveType primitive_type);

			template<typename T>
			T* allocate_primitive(const PrimitiveHeader& header)
			{
				const size_t prev_size = primitive_data.size();

				const char* header_ptr = reinterpret_cast<const char*>(&header);
				primitive_data.insert(primitive_data.end(), header_ptr, header_ptr + sizeof(PrimitiveHeader));
				primitive_data.insert(primitive_data.end(), sizeof(T), 0);
				
				return reinterpret_cast<T*>(primitive_data.data() + prev_size + sizeof(PrimitiveHeader));
			}
		};

		Vadon::Utilities::ObjectPool<Vadon::Render::Canvas::Batch, BatchData> m_batch_pool;
		Vadon::Utilities::ObjectPool<Vadon::Render::Canvas::Item, ItemData> m_item_pool;
		Vadon::Utilities::ObjectPool<Vadon::Render::Canvas::Layer, LayerData> m_layer_pool;
		Vadon::Utilities::ObjectPool<Vadon::Render::Canvas::Material, MaterialData> m_material_pool;

		// FIXME: create array of these so we can process in parallel?
		SharedData m_shared_data;
		FrameData m_frame_data;

		LayerHandle m_default_layer;
		MaterialHandle m_default_material;

		Vadon::Render::RHI::StreamerHandle m_streamer;

		Vadon::Render::RHI::TextureHandle m_fallback_texture;

		Vadon::Render::RHI::SamplerHandle m_default_sampler;

		// TODO: depth buffer & sorting via Z order?
		Vadon::Render::RHI::GraphicsShaderHandle m_default_shader;
		Vadon::Render::RHI::GraphicsShaderHandle m_default_with_transparency_shader;

		friend Vadon::Private::Render::RenderSystem;
	};
}
#endif