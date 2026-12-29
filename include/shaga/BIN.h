/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#pragma once

#include "common.h"

namespace shaga::BIN
{
	template <typename T>
	HEDLEY_WARN_UNUSED_RESULT constexpr size_t _count_trailing_zeros_helper (const T x, const size_t pos, const size_t sze) noexcept {
		return (pos >= sze || (x & (static_cast<T>(1) << pos)) != 0) ? pos : _count_trailing_zeros_helper (x, pos + 1, sze);
	}

	template <typename T>
	HEDLEY_WARN_UNUSED_RESULT constexpr size_t count_trailing_zeros (const T x) noexcept {
		#ifdef SHAGA_HAS_BITOPS
			if constexpr ((true == std::is_integral_v<T>) && (false == std::is_same_v<std::remove_cv_t<T>, bool>)) {
				return std::countr_zero (static_cast<std::make_unsigned_t<T>> (x));
			}
		#endif
		return _count_trailing_zeros_helper (x, 0, sizeof (x) * CHAR_BIT);
	}

	template <typename T>
	HEDLEY_WARN_UNUSED_RESULT constexpr size_t _count_zeros_helper (const T x, const size_t pos, const size_t sze) noexcept {
		return (pos >= sze) ? 0 : (_count_zeros_helper (x, pos + 1, sze) + (((x & (static_cast<T>(1) << pos)) == 0) ? 1 : 0));
	}

	template <typename T>
	HEDLEY_WARN_UNUSED_RESULT constexpr size_t count_zeros (const T x) noexcept {
		#ifdef SHAGA_HAS_BITOPS
			if constexpr ((true == std::is_integral_v<T>) && (false == std::is_same_v<std::remove_cv_t<T>, bool>)) {
				return (sizeof (x) * CHAR_BIT) - std::popcount (static_cast<std::make_unsigned_t<T>> (x));
			}
		#endif
		return _count_zeros_helper (x, 0, sizeof (x) * CHAR_BIT);
	}

	template <typename T>
	HEDLEY_WARN_UNUSED_RESULT constexpr size_t _count_trailing_ones_helper (const T x, const size_t pos, const size_t sze) noexcept {
		return (pos >= sze || (x & (static_cast<T>(1) << pos)) == 0) ? pos : _count_trailing_ones_helper (x, pos + 1, sze);
	}

	template <typename T>
	HEDLEY_WARN_UNUSED_RESULT constexpr size_t count_trailing_ones (const T x) noexcept {
		#ifdef SHAGA_HAS_BITOPS
			if constexpr ((true == std::is_integral_v<T>) && (false == std::is_same_v<std::remove_cv_t<T>, bool>)) {
				return std::countr_one (static_cast<std::make_unsigned_t<T>> (x));
			}
		#endif
		return _count_trailing_ones_helper (x, 0, sizeof (x) * CHAR_BIT);
	}

	template <typename T>
	HEDLEY_WARN_UNUSED_RESULT constexpr size_t _count_ones_helper (const T x, const size_t pos, const size_t sze) noexcept {
		return (pos >= sze) ? 0 : (_count_ones_helper (x, pos + 1, sze) + (((x & (static_cast<T>(1) << pos)) != 0) ? 1 : 0));
	}

	template <typename T>
	HEDLEY_WARN_UNUSED_RESULT constexpr size_t count_ones (const T x) noexcept {
		#ifdef SHAGA_HAS_BITOPS
			if constexpr ((true == std::is_integral_v<T>) && (false == std::is_same_v<std::remove_cv_t<T>, bool>)) {
				return std::popcount (static_cast<std::make_unsigned_t<T>> (x));
			}
		#endif
		return _count_ones_helper (x, 0, sizeof (x) * CHAR_BIT);
	}

	template <typename T>
	HEDLEY_WARN_UNUSED_RESULT constexpr bool check_bit_coverage (const T x) noexcept {
		return (x == 0);
	}

	template <typename T, typename S, typename ... Types>
	HEDLEY_WARN_UNUSED_RESULT constexpr bool check_bit_coverage (const T x, const S y, Types&& ... rest) noexcept {
		return ((x | y) == x) && check_bit_coverage ((x & (~y)), rest...);
	}

	bool is_little_endian (void) noexcept;
	bool is_big_endian (void) noexcept;
	SHAGA_STRV std::string_view endian_to_string (void) noexcept;
	std::string machine_type_to_string (void);

	void OR (std::string &lhs, const std::string_view rhs);
	void XOR (std::string &lhs, const std::string_view rhs);
	void AND (std::string &lhs, const std::string_view rhs);

	/* hex */
	uint8_t byte_from_hex (const uint8_t b_high, const uint8_t b_low);
	uint8_t hex_from_byte (const uint8_t b, const bool high);
	size_t to_hex (const std::string_view from, std::string &append_to);
	std::string to_hex (const std::string_view from);
	size_t from_hex (const std::string_view from, std::string &append_to);
	std::string from_hex (const std::string_view from);

	/* base64 */
	uint8_t byte_from_b64 (const uint8_t c, const bool use_alt = false);
	uint8_t b64_from_byte (const uint8_t b, const bool use_alt = false);
	size_t to_base64 (const std::string_view from, std::string &append_to, const bool use_alt = false);
	std::string to_base64 (const std::string_view from, const bool use_alt = false);
	size_t from_base64 (const std::string_view from, std::string &append_to, const bool use_alt = false);
	std::string from_base64 (const std::string_view from, const bool use_alt = false);

	/* big endian */
	void be_from_uint8 (const uint8_t v, std::string &s);
	void be_from_uint16 (const uint16_t v, std::string &s);
	void be_from_uint24 (const uint32_t v, std::string &s);
	void be_from_uint32 (const uint32_t v, std::string &s);
	void be_from_uint64 (const uint64_t v, std::string &s);

	std::string be_from_uint8 (const uint8_t v);
	std::string be_from_uint16 (const uint16_t v);
	std::string be_from_uint24 (const uint32_t v);
	std::string be_from_uint32 (const uint32_t v);
	std::string be_from_uint64 (const uint64_t v);

	void be_from_int8 (const int8_t v, std::string &s);
	void be_from_int16 (const int16_t v, std::string &s);
	void be_from_int32 (const int32_t v, std::string &s);
	void be_from_int64 (const int64_t v, std::string &s);

	std::string be_from_int8 (const int8_t v);
	std::string be_from_int16 (const int16_t v);
	std::string be_from_int32 (const int32_t v);
	std::string be_from_int64 (const int64_t v);

	uint8_t be_to_uint8 (const std::string_view s, size_t &offset);
	uint16_t be_to_uint16 (const std::string_view s, size_t &offset);
	uint32_t be_to_uint24 (const std::string_view s, size_t &offset);
	uint32_t be_to_uint32 (const std::string_view s, size_t &offset);
	uint64_t be_to_uint64 (const std::string_view s, size_t &offset);

	uint8_t be_to_uint8 (const std::string_view s);
	uint16_t be_to_uint16 (const std::string_view s);
	uint32_t be_to_uint24 (const std::string_view s);
	uint32_t be_to_uint32 (const std::string_view s);
	uint64_t be_to_uint64 (const std::string_view s);

	int8_t be_to_int8 (const std::string_view s, size_t &offset);
	int16_t be_to_int16 (const std::string_view s, size_t &offset);
	int32_t be_to_int32 (const std::string_view s, size_t &offset);
	int64_t be_to_int64 (const std::string_view s, size_t &offset);

	int8_t be_to_int8 (const std::string_view s);
	int16_t be_to_int16 (const std::string_view s);
	int32_t be_to_int32 (const std::string_view s);
	int64_t be_to_int64 (const std::string_view s);

	/* little endian */
	void from_uint8 (const uint8_t v, std::string &s);
	void from_uint16 (const uint16_t v, std::string &s);
	void from_uint24 (const uint32_t v, std::string &s);
	void from_uint32 (const uint32_t v, std::string &s);
	void from_uint64 (const uint64_t v, std::string &s);
	std::string from_uint8 (const uint8_t v);
	std::string from_uint16 (const uint16_t v);
	std::string from_uint24 (const uint32_t v);
	std::string from_uint32 (const uint32_t v);
	std::string from_uint64 (const uint64_t v);

	void from_int8 (const int8_t v, std::string &s);
	void from_int16 (const int16_t v, std::string &s);
	void from_int32 (const int32_t v, std::string &s);
	void from_int64 (const int64_t v, std::string &s);
	std::string from_int8 (const int8_t v);
	std::string from_int16 (const int16_t v);
	std::string from_int32 (const int32_t v);
	std::string from_int64 (const int64_t v);

	uint8_t to_uint8 (const std::string_view s, size_t &offset);
	uint16_t to_uint16 (const std::string_view s, size_t &offset);
	uint32_t to_uint24 (const std::string_view s, size_t &offset);
	uint32_t to_uint32 (const std::string_view s, size_t &offset);
	uint64_t to_uint64 (const std::string_view s, size_t &offset);

	uint8_t to_uint8 (const std::string_view s);
	uint16_t to_uint16 (const std::string_view s);
	uint32_t to_uint24 (const std::string_view s);
	uint32_t to_uint32 (const std::string_view s);
	uint64_t to_uint64 (const std::string_view s);

	int8_t to_int8 (const std::string_view s, size_t &offset);
	int16_t to_int16 (const std::string_view s, size_t &offset);
	int32_t to_int32 (const std::string_view s, size_t &offset);
	int64_t to_int64 (const std::string_view s, size_t &offset);

	int8_t to_int8 (const std::string_view s);
	int16_t to_int16 (const std::string_view s);
	int32_t to_int32 (const std::string_view s);
	int64_t to_int64 (const std::string_view s);

	/* size */
	size_t to_size (const std::string_view s, size_t &offset);
	size_t to_size (const std::string_view s);

	void from_size (const size_t sze, std::string &s);
	std::string from_size (const size_t sze);

	/* size utf8 */
	size_t to_size_utf8 (const std::string_view s, size_t &offset);
	size_t to_size_utf8 (const std::string_view s);

	void from_size_utf8 (const size_t sze, std::string &s);
	std::string from_size_utf8 (const size_t sze);
}
