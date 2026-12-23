/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include "Rendering/Models/PieceTransformHistory.hpp"

#include <catch_amalgamated.hpp>

TEST_CASE("Piece history visits each changed index once in model order")
{
	PieceTransformHistory history;
	std::vector<uint32_t> visited;
	const auto record = [&](uint32_t piece) { visited.push_back(piece); };

	history.Consume(record);
	history.Reset(65538);
	history.Consume(record);
	CHECK(visited.empty());

	for (uint32_t piece: {65537, 64, 256, 63, 0, 64, 65, 255, 65536, 65537})
		history.Mark(piece);

	history.Consume(record);
	CHECK(visited == std::vector<uint32_t>{0, 63, 64, 65, 255, 256, 65536, 65537});

	visited.clear();
	history.Consume(record);
	CHECK(visited.empty());
	history.Mark(65537);
	history.Reset(1);
	history.Mark(0);
	history.Consume(record);
	CHECK(visited == std::vector<uint32_t>{0});
}

TEST_CASE("Piece snapshots settle the last movement without depending on draw frequency")
{
	constexpr uint32_t count = 129;
	PieceTransformHistory history;
	history.Reset(count);
	std::vector<int> previous(count);
	std::vector<int> current(count);

	for (int tick = 0; tick < 100; ++tick) {
		uint32_t visits = 0;
		history.Consume([&](uint32_t piece) {
			previous[piece] = current[piece];
			++visits;
		});
		REQUIRE(previous == current);
		if (tick == 0 || tick > 90)
			CHECK(visits == 0);

		if (tick >= 90)
			continue;

		for (uint32_t piece = tick % 3; piece < count; piece += 3) {
			history.Mark(piece);
			++current[piece];
			history.Mark(piece);
			++current[piece];
		}
	}
}

TEST_CASE("Resolving pending poses keeps snapshots and later edits in model order")
{
	PieceTransformHistory history;
	history.Reset(65538);
	std::vector<uint32_t> visited;
	const auto record = [&](uint32_t piece) { visited.push_back(piece); };

	history.Mark(65537);
	history.Mark(64);
	history.Mark(63);
	history.VisitPending(record);
	CHECK(visited == std::vector<uint32_t>{63, 64, 65537});

	visited.clear();
	history.Mark(64);
	history.Mark(0);
	history.Consume(record);
	CHECK(visited == std::vector<uint32_t>{0, 63, 64, 65537});

	visited.clear();
	history.VisitPending(record);
	CHECK(visited.empty());
}
