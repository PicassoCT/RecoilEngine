/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "3DModelDefs.hpp"

// Keep the dirty state until the slow update. Neither a transform query nor
// the per-tick interpolation snapshot can retire a pending bounds change.
class PieceBoundsCache {
public:
	struct Box {
		float3 mins = DEF_MIN_SIZE;
		float3 maxs = DEF_MAX_SIZE;
	};

	void Reset(size_t count, bool enabled)
	{
		// Small models and ordinary definitions retain the single linear scan.
		const size_t groups = (count + GROUP_SIZE - 1) / GROUP_SIZE;
		blocks.assign((enabled && groups >= 4) ? groups : 0, Block{});
	}

	void Mark(uint32_t index)
	{
		if (blocks.empty())
			return;

		assert(index / GROUP_SIZE < blocks.size());
		blocks[index / GROUP_SIZE].dirty = true;
	}

	template<typename Measure>
	Box Update(size_t count, Measure measure)
	{
		if (blocks.empty())
			return measure(0, count);

		Box result;
		size_t begin = 0;
		for (auto& block: blocks) {
			if (block.dirty) {
				block.box = measure(begin, std::min(begin + GROUP_SIZE, count));
				block.dirty = false;
			}

			// Start at the neutral extrema every time so the box can shrink.
			result.mins = float3::min(result.mins, block.box.mins);
			result.maxs = float3::max(result.maxs, block.box.maxs);
			begin += GROUP_SIZE;
		}
		return result;
	}

private:
	static constexpr size_t GROUP_SIZE = 16;

	struct Block {
		Box box;
		bool dirty = true;
	};

	std::vector<Block> blocks;
};
