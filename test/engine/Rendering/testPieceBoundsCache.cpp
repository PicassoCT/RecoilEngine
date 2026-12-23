/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include "Rendering/Models/PieceBoundsCache.hpp"
#include "Rendering/Models/PieceTransformHistory.hpp"

#include <catch_amalgamated.hpp>

TEST_CASE("Piece bounds reuse clean groups and shrink after an extremal piece moves")
{
	PieceBoundsCache cache;
	PieceTransformHistory history;
	constexpr size_t count = 67;
	cache.Reset(count, true);
	history.Reset(count);

	std::vector<size_t> visited;
	float extent = 100.0f;
	const auto measure = [&](size_t begin, size_t end) {
		PieceBoundsCache::Box box;
		for (size_t i = begin; i < end; ++i) {
			visited.push_back(i);
			const float x = i == 16 ? extent : float(i);
			box.mins = float3::min(box.mins, float3(-x, 0, 0));
			box.maxs = float3::max(box.maxs, float3( x, 0, 0));
		}
		return box;
	};

	CHECK(cache.Update(count, measure).maxs.x == 100.0f);
	CHECK(visited.size() == count);
	visited.clear();
	CHECK(cache.Update(count, measure).mins.x == -100.0f);
	CHECK(visited.empty());

	extent = 10.0f;
	for (uint32_t piece: {66, 16, 16, 30}) {
		history.Mark(piece);
		cache.Mark(piece);
	}
	history.Consume([](uint32_t) {});
	const auto result = cache.Update(count, measure);
	CHECK(result.maxs.x == 66.0f);
	CHECK(result.mins.x == -66.0f);
	CHECK(visited == std::vector<size_t>{16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 64, 65, 66});

	visited.clear();
	cache.Reset(count, true);
	cache.Update(count, measure);
	CHECK(visited.size() == count);
}

TEST_CASE("Piece bounds retain full indices and use a single scan for small or disabled models")
{
	PieceBoundsCache cache;
	std::vector<size_t> ranges;
	const auto record = [&](size_t begin, size_t end) {
		ranges.push_back(begin);
		ranges.push_back(end);
		return PieceBoundsCache::Box{};
	};

	cache.Reset(65538, true);
	cache.Update(65538, record);
	ranges.clear();
	cache.Mark(65537);
	cache.Mark(0);
	cache.Update(65538, record);
	CHECK(ranges == std::vector<size_t>{0, 16, 65536, 65538});

	for (size_t count: {0, 32, 500}) {
		ranges.clear();
		cache.Reset(count, count < 500);
		cache.Update(count, record);
		cache.Update(count, record);
		CHECK(ranges == std::vector<size_t>{0, count, 0, count});
	}
}
