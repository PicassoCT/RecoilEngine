/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#ifndef SPRING_LUA_GC_PACING_H
#define SPRING_LUA_GC_PACING_H

#include <algorithm>
#include <cstdint>

// Only pause between complete cycles. A large, stable heap otherwise spends
// most of its GC budget marking the same live objects again.
class LuaGCPacing {
public:
	static constexpr uint64_t MIN_HEAP = 32u << 20;
	static constexpr uint64_t MAX_GROWTH = 8u << 20;
	static constexpr unsigned int MAX_DELAY = 90;

	void FinishCycle(uint64_t bytes) {
		remaining = (bytes >= MIN_HEAP) ? MAX_DELAY : 0;
		restartAt = bytes + std::min(bytes / 32, MAX_GROWTH);
	}

	bool IsWaiting() const { return (remaining != 0); }

	bool Defer(uint64_t bytes, uint64_t totalBytes, uint64_t limit) {
		if (!IsWaiting())
			return false;

		if (bytes >= restartAt || totalBytes >= limit / 2) {
			remaining = 0;
			return false;
		}

		--remaining;
		return true;
	}

private:
	uint64_t restartAt = 0;
	unsigned int remaining = 0;
};

#endif
