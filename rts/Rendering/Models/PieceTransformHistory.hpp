/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#pragma once

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

// One pending bit per model piece. Resolution of a dirty transform (including
// a query from the renderer) must not cancel the next simulation snapshot.
class PieceTransformHistory {
public:
	void Reset(size_t numPieces)
	{
		words.assign((numPieces + 63) / 64, 0);
		pending = false;
	}

	void Mark(uint32_t piece)
	{
		assert(piece / 64 < words.size());
		words[piece / 64] |= uint64_t{1} << (piece % 64);
		pending = true;
	}

	// Updating current transforms must leave the next tick's snapshots pending.
	template<typename Visit>
	void VisitPending(Visit visit) const
	{
		if (!pending)
			return;

		// Visit pieces in model order, including descendants whose parent moved.
		for (size_t i = 0; i < words.size(); ++i) {
			uint64_t bits = words[i];
			if (bits == 0)
				continue;

			do {
				visit(static_cast<uint32_t>(i * 64 + std::countr_zero(bits)));
				bits &= bits - 1;
			} while (bits != 0);
		}
	}

	template<typename Save>
	void Consume(Save save)
	{
		if (!pending)
			return;

		VisitPending(save);
		std::fill(words.begin(), words.end(), 0);
		pending = false;
	}

private:
	std::vector<uint64_t> words;
	bool pending = false;
};
