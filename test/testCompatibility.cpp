/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#include <gtest/gtest.h>

using namespace shaga;

static_assert (8 == BIN::count_trailing_zeros (uint8_t {0}));
static_assert (16 == BIN::count_trailing_ones (int16_t {-1}));
static_assert (1 == BIN::count_ones (int8_t {-128}));
static_assert (63 == BIN::count_zeros (uint64_t {1} << 63));
static_assert (1 == BIN::count_ones (true));
static_assert (0 == BIN::count_ones (false));

TEST (compatibility, byte_counts)
{
	for (unsigned int i {0}; 256 > i; ++i) {
		const uint8_t byte {static_cast<uint8_t> (i)};
		size_t ones {0};
		size_t trailing {0};
		for (unsigned int bit {0}; 8 > bit; ++bit) {
			ones += (i >> bit) & 1U;
			if ((bit == trailing) && ((i & 1U) == ((i >> bit) & 1U))) {
				++trailing;
			}
		}
		EXPECT_EQ (ones, BIN::count_ones (byte));
		EXPECT_EQ (8 - ones, BIN::count_zeros (static_cast<int8_t> (byte)));
		EXPECT_EQ ((0 == (i & 1U)) ? trailing : 0, BIN::count_trailing_zeros (byte));
		EXPECT_EQ ((1 == (i & 1U)) ? trailing : 0, BIN::count_trailing_ones (static_cast<int8_t> (byte)));
	}
}

TEST (compatibility, runtime_format)
{
	const std::string pattern {"{:04x}"};
	std::string out {"prefix"};
	STR::sprint (out, std::string_view {pattern}, 42);
	EXPECT_EQ ("prefix002a", out);
	INI config;
	config.set_format ("section", "key", pattern, 42);
	EXPECT_EQ ("002a", config.get_string ("section", "key"));
	EXPECT_THROW (STR::sprint ("{"sv, 42), fmt::format_error);
}

#ifdef SHAGA_HAS_SPAN
TEST (compatibility, checked_binary_cursor)
{
	uint8_t bytes[5] {0xAA};
	size_t pos {1};
	ASSERT_TRUE (BIN::_from_uint32 (0x12345678, std::span {bytes}, pos));
	EXPECT_EQ (5U, pos);
	EXPECT_EQ ("aa78563412", BIN::to_hex (std::string_view {reinterpret_cast<const char *> (bytes), sizeof (bytes)}));

	uint32_t value {0};
	const std::span<const uint8_t> input {bytes};
	for (const size_t offset : {size_t {2}, size_t {5}, SIZE_MAX}) {
		pos = offset;
		EXPECT_FALSE (BIN::_from_uint32 (0, std::span {bytes}, pos));
		EXPECT_FALSE (BIN::_to_uint32 (value, input, pos));
		EXPECT_EQ (offset, pos);
		EXPECT_EQ (0U, value);
	}
	pos = 1;
	ASSERT_TRUE (BIN::_to_uint32 (value, input, pos));
	EXPECT_EQ (0x12345678U, value);
	EXPECT_EQ (5U, pos);
}
#endif
