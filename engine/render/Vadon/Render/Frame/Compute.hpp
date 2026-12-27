#ifndef VADON_RENDER_FRAME_COMPUTE_HPP
#define VADON_RENDER_FRAME_COMPUTE_HPP
#include <Vadon/Render/RHI/Resource/Shader.hpp>
namespace Vadon::Render
{
	struct ComputeCommand
	{
		uint8_t root_constant_data_size;
		uint32_t work_group_x;
		uint32_t work_group_y;
		uint32_t work_group_z;
		RHI::ComputeShaderHandle shader;
	};
}
#endif