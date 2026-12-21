/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */
#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace PieceInstancing {
	// SInstanceData::info[0]. The upper half of instData.z remains the piece count.
	constexpr uint16_t PALETTE_MASK = 0x07ff;
	constexpr uint16_t MAX_FADE = 31;

	constexpr uint16_t Pack(uint16_t palette, uint16_t fade) {
		return (palette & PALETTE_MASK) | (fade << 11);
	}

	// Zero is the default for ordinary instances. Fully faded pieces are skipped on the CPU.
	constexpr uint16_t Fade(float span, float threshold, float width) {
		if (threshold == 0.0f || span >= threshold + width)
			return 0;
		if (span <= threshold)
			return MAX_FADE;

		const float t = (span - threshold) / width;
		return static_cast<uint16_t>(MAX_FADE * (1.0f - t * t * (3.0f - 2.0f * t)) + 0.5f);
	}

	// The first transform pair belongs to the unit. Each subsequent pair stores
	// previous and current piece transforms. Hidden pieces have two zero transforms.
	class VisiblePieces {
	public:
		void CheckVisibility(bool wasVisible, bool visible) {
			dirty |= (wasVisible != visible);
		}

		template<typename Transforms>
		const std::vector<uint32_t>& Get(const Transforms& transforms, size_t count) {
			if (!dirty)
				return indices;

			indices.clear();
			for (size_t i = 0; i < count; ++i) {
				if (transforms[2 * i + 3].s != 0.0f)
					indices.push_back(static_cast<uint32_t>(i));
			}
			dirty = false;
			return indices;
		}

	private:
		bool dirty = true;
		std::vector<uint32_t> indices;
	};

	// One piece range can itself exceed the VBO's batched region.
	template<typename Append, typename Flush>
	void AppendGroup(size_t used, size_t count, size_t capacity, Append append, Flush flush) {
		assert(used <= capacity && capacity != 0);
		for (size_t i = 0; i < count;) {
			if (used == capacity) {
				flush();
				used = 0;
			}
			const size_t n = std::min(count - i, capacity - used);
			append(i, n);
			used += n;
			i += n;
		}
	}
}
