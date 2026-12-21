/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include "Rendering/Models/PieceInstancing.hpp"

#include <catch_amalgamated.hpp>

TEST_CASE("Piece fade preserves the palette and keeps structural pieces visible")
{
	using namespace PieceInstancing;
	CHECK(Fade(0.0f, 0.0f, 1.0f) == 0);
	CHECK(Fade(0.5f, 1.0f, 1.0f) == MAX_FADE);
	CHECK(Fade(1.0f, 1.0f, 1.0f) == MAX_FADE);
	CHECK(Fade(1.5f, 1.0f, 1.0f) == 16);
	CHECK(Fade(2.0f, 1.0f, 1.0f) == 0);
	CHECK(Fade(3.0f, 1.0f, 1.0f) == 0);

	for (const uint16_t palette: {0, 254, 256, 2047}) {
		for (uint16_t fade = 0; fade <= MAX_FADE; ++fade) {
			const auto info = Pack(palette, fade);
			CHECK((info & 0x7ff) == palette);
			CHECK((info >> 11) == fade);
		}
	}
}

TEST_CASE("Only current piece transforms determine membership, including large piece indices")
{
	struct Transform { float s = 0.0f; };
	constexpr size_t count = 65534;
	std::vector<Transform> transforms(2 * (1 + count));
	PieceInstancing::VisiblePieces cache;
	transforms[1].s = 1.0f; // unit
	transforms[2].s = 1.0f; // previous transform of a hidden piece
	transforms[2 * 255 + 3].s = 1.0f;
	transforms[2 * 256 + 3].s = 1.0f;
	transforms.back().s = 1.0f;
	const std::vector<uint32_t> visible = {255, 256, 65533};
	CHECK(cache.Get(transforms, count) == visible);

	cache.CheckVisibility(true, true);
	transforms[2 * 255 + 3].s = 0.0f;
	CHECK(cache.Get(transforms, count) == visible); // still cached
	cache.CheckVisibility(true, false);
	CHECK(cache.Get(transforms, count) == std::vector<uint32_t>{256, 65533});
	cache.CheckVisibility(false, true);
	transforms[3].s = 1.0f;
	CHECK(cache.Get(transforms, count) == std::vector<uint32_t>{0, 256, 65533});
}

TEST_CASE("Piece groups can fill the batched region exactly or span several uploads")
{
	constexpr size_t capacity = 65536;
	size_t used = 0;
	size_t flushes = 0;
	for (const size_t count: {0, 1, 65535, 65536, 185001}) {
		size_t next = 0;
		PieceInstancing::AppendGroup(used, count, capacity, [&](size_t offset, size_t n) {
			REQUIRE(offset == next);
			REQUIRE(n > 0);
			used += n;
			REQUIRE(used <= capacity);
			next += n;
		}, [&]() {
			REQUIRE(used == capacity);
			used = 0;
			++flushes;
		});
		CHECK(next == count);
	}
	CHECK(flushes == 4);
	CHECK(used == 185001 % capacity);
}
