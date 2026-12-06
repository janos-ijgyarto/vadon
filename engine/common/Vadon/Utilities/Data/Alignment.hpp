#ifndef VADON_UTILITIES_DATA_ALIGNMENT_HPP
#define VADON_UTILITIES_DATA_ALIGNMENT_HPP
#include <Vadon/Utilities/Debugging/Assert.hpp>
namespace Vadon::Utilities
{
	inline constexpr bool is_power_of_two(size_t value)
	{
		return (value > 0) && !(value & (value - 1));
	}

	inline constexpr size_t align_up(size_t value, size_t alignment)
	{
		VADON_ASSERT(is_power_of_two(alignment), "Invalid alignment, must be power of 2!");
		return (value + (alignment - 1)) & ~(alignment - 1);
	}
}
#endif