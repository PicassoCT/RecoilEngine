/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include "Lua/LuaGCPacing.h"

#include <catch_amalgamated.hpp>

namespace {
	constexpr uint64_t MiB = 1024u * 1024u;
	constexpr uint64_t limit = 1536 * MiB;
}

TEST_CASE("Lua GC never defers initial, active or small heap cycles")
{
	LuaGCPacing pacing;
	CHECK_FALSE(pacing.Defer(300 * MiB, 400 * MiB, limit));

	pacing.FinishCycle(LuaGCPacing::MIN_HEAP - 1);
	CHECK_FALSE(pacing.IsWaiting());

	pacing.FinishCycle(64 * MiB);
	CHECK(pacing.Defer(66 * MiB - 1, 100 * MiB, limit));
	CHECK_FALSE(pacing.Defer(66 * MiB, 100 * MiB, limit));
	CHECK_FALSE(pacing.Defer(60 * MiB, 100 * MiB, limit));
}

TEST_CASE("Lua GC caps growth and resumes under global memory pressure")
{
	LuaGCPacing pacing;
	pacing.FinishCycle(400 * MiB);
	CHECK(pacing.Defer(408 * MiB - 1, 500 * MiB, limit));
	CHECK_FALSE(pacing.Defer(408 * MiB, 500 * MiB, limit));

	pacing.FinishCycle(40 * MiB);
	CHECK(pacing.Defer(40 * MiB, limit / 2 - 1, limit));
	CHECK_FALSE(pacing.Defer(40 * MiB, limit / 2, limit));
	CHECK_FALSE(pacing.IsWaiting());
}

TEST_CASE("Lua GC bounds delay independently for each handle even on a shrinking heap")
{
	LuaGCPacing a;
	LuaGCPacing b;
	a.FinishCycle(100 * MiB);
	b.FinishCycle(100 * MiB);

	for (unsigned int i = 0; i < LuaGCPacing::MAX_DELAY; ++i)
		REQUIRE(a.Defer(99 * MiB, 200 * MiB, limit));

	CHECK_FALSE(a.Defer(99 * MiB, 200 * MiB, limit));
	CHECK(b.IsWaiting());
	b = {};
	CHECK_FALSE(b.IsWaiting());
}
