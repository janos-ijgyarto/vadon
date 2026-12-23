#ifndef VADON_PRIVATE_RENDER_RHI_RHISYSTEM_HPP
#define VADON_PRIVATE_RENDER_RHI_RHISYSTEM_HPP
#include <Vadon/Utilities/Debugging/Assert.hpp>
#include <vector>
namespace Vadon::Private::Render::RHI
{
	struct ObjectPoolFreeList
	{
		static constexpr uint32_t c_invalid_index = uint32_t(-1);

		std::vector<uint32_t> free_list;
		uint32_t slot_count = 0;

		uint32_t get_new_slot()
		{
			uint32_t slot_index = 0;
			if (free_list.empty() == false)
			{
				slot_index = free_list.back();
				free_list.pop_back();
			}
			else
			{
				slot_index = slot_count;
			}

			++slot_count;
			return slot_index;
		}

		void return_slot(uint32_t slot_index)
		{
			VADON_ASSERT(slot_index != c_invalid_index, "Invalid index!");
			VADON_ASSERT(std::find(free_list.begin(), free_list.end(), slot_index) == free_list.end(), "Slot already in free list!");

			free_list.push_back(slot_index);
			--slot_count;
		}
	};
}
#endif